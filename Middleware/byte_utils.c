/**
 * @file    byte_utils.c
 * @brief   网络报文与字节流构建工具 (Byte Utilities)
 *
 * ============================================================================
 * 1. 核心原理
 * ============================================================================
 * - 【游标机制】：利用二级指针（如 `uint8_t **p`）作为“动态游标”。在向缓冲区写入
 * 数据的同时，自动将指针向后推移对应的字节数。这种设计彻底避免了手动维护偏移量
 * （offset）的繁琐，极大降低了内存覆盖或越界写入的风险。
 * - 【大小端转换】：网络协议（如 MQTT、TCP/IP）强制要求使用大端序（Big-Endian，
 * 高字节在前）。而大多数单片机（MCU）是小端序（Little-Endian）。本工具箱在处理 
 * 16 位等多字节整数时，会自动进行移位和掩码操作，将其转换为标准的网络字节序。
 * - 【Base-128 变长编码】：专门应对 MQTT 等协议的变长字段。通过征用每个字节的
 * 最高位（第7位，0x80）作为“是否还有后续字节”的标志位，实现空间的高效利用。
 *
 * ============================================================================
 * 2. 使用方法（标准 3 步走）
 * ============================================================================
 * 步骤 1：准备一个物理发送缓冲区，并定义一个指向它的“游标指针”。
 * uint8_t tx_buff[256];
 * uint8_t *cursor = tx_buff;  // cursor 就是负责移动的游标
 *
 * 步骤 2：连续调用本文件的写入函数拼装报文（注意必须传入游标的地址 `&cursor`）。
 * Write_Uint8(&cursor, 0x10);             // 写入 1 个字节
 * Write_Uint16(&cursor, 1024);            // 写入 2 个字节（自动转为大端）
 * Write_String(&cursor, "hello");         // 写入字符串（自动附带 2 字节长度）
 *
 * 步骤 3：数据拼装完毕后，通过指针相减计算出实际报文总长度。
 * uint16_t total_len = cursor - tx_buff; 
 * // 调用底层发送接口将 tx_buff 发送出去，长度为 total_len
 * ============================================================================
 */

#include "byte_utils.h"

/**
 * @brief  写入单个字节，并使游标前进 1 步
 * @param  p:     游标的地址（二级指针）
 * @param  value: 要写入的 8位 值
 */
void Write_Uint8(uint8_t **p, uint8_t value)
{
    **p = value; // 将数据存入游标当前指向的内存
    (*p)++;      // 游标向后移动 1 个字节
}

/**
 * @brief  写入双字节数据（处理为大端序 Big-Endian），并使游标前进 2 步
 * @note   网络传输通常采用大端序：高字节在前，低字节在后
 * @param  p:     游标的地址（二级指针）
 * @param  value: 要写入的 16位 值
 */
void Write_Uint16(uint8_t **p, uint16_t value)
{
    // 右移 8 位并与 0xFF 掩码，取高 8 位写入，游标自增
    *(*p)++ = (value >> 8) & 0xff; 
    
    // 取低 8 位写入，游标自增
    *(*p)++ = value & 0xff;
}

/**
 * @brief  写入多字节的字节流数据，并使游标前进 len 步
 * @param  p:     游标的地址（二级指针）
 * @param  data:  要拷贝的数据源指针
 * @param  len:   要拷贝的数据长度
 */
void Write_Byte(uint8_t **p, const uint8_t *data, uint16_t len)
{
    if (len > 0 && data != NULL) {
        memcpy(*p, data, len); // 将数据块拷贝到游标当前位置
        *p += len;             // 游标向后移动 len 个字节
    }
}

/**
 * @brief  [常规版] 写入字符串（按照 MQTT 标准格式：2字节长度 + 字符串实际内容）
 * @note   此函数内部会调用 strlen，若追求极致性能，请使用 Write_StringWithLen
 * @param  p:   游标的地址（二级指针）
 * @param  str: 以 '\0' 结尾的标准 C 字符串
 */
void Write_String(uint8_t **p, const char *str)
{
    if (str != NULL) {
        uint16_t len = strlen(str);
        
        // 1. 先写入 2 字节的大端格式字符串长度 (MSB, LSB)
        Write_Uint16(p, len);
        
        // 2. 紧接着写入实际的字符串数据流 (不包含结尾的 '\0')
        Write_Byte(p, (const uint8_t *)str, len);
    }
}

/**
 * @brief  [算力优化版] 写入字符串（已知长度版本）
 * @note   避免了在外部算过长度后，内部再次调用 strlen 的算力浪费。
 * @param  p:   游标的地址（二级指针）
 * @param  str: 字符串指针
 * @param  len: 外部已计算好的字符串实际长度
 */
void Write_StringWithLen(uint8_t **p, const char *str, uint16_t len)
{
    if (str != NULL && len > 0) {
        // 1. 写入 2 字节的大端格式字符串长度
        Write_Uint16(p, len);
        
        // 2. 直接按传入的长度裸拷数据
        Write_Byte(p, (const uint8_t *)str, len);
    }
}

/**
 * @brief  处理 MQTT 极其变态的“变长剩余长度 (Base-128)”编码
 * @logic  如果长度大于 127，单字节存不下，就把最高位 (0x80) 置为 1 作为进位标志，
 * 剩下的 7 位存实际数据，直到算完为止。最多可以编码 4 个字节。
 * @param  p:   游标的地址（二级指针）
 * @param  len: 实际需要编码的剩余报文总长度
 */
void Encode_Remaining_Length(uint8_t **p, uint16_t len)
{
    do {
        uint8_t Byte = len % 128; // 获取当前最低的 7 位有效数据
        len /= 128;               // 除以 128，去掉已经处理过的低 7 位，为下一个字节准备
        
        // 如果后面还有数据要处理，说明当前字节不是最后一个，需将最高位置 1 作为“延续标志”
        if (len > 0) {
            Byte |= 0x80; 
        }
        
        // 将算好的这个字节写入内存
        Write_Uint8(p, Byte);
    } while (len > 0);
}
