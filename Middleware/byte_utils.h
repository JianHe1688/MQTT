/**
 * @file    byte_utils.h
 * @brief   网络报文与字节流构建工具 API
 */

#ifndef _BYTE_UTILS__H
#define _BYTE_UTILS__H

#include <stdint.h>
#include <string.h>

/* ============================================================================
 * 网络字节流/报文构建工具 API
 * ============================================================================
 */

// 写入单字节数据
void Write_Uint8(uint8_t **p, uint8_t value);

// 写入双字节数据（自动转换为网络字节序 / 大端序）
void Write_Uint16(uint8_t **p, uint16_t value);

// 写入指定长度的连续字节数据（内存裸拷贝）
void Write_Byte(uint8_t **p, const uint8_t *data, uint16_t len);

// 写入字符串（格式：2字节大端长度 MSB/LSB + 字符串实际数据）
// 注意：此函数内部会调用 strlen 计算长度，适用于偶尔发送且长度未知的字符串。
void Write_String(uint8_t **p, const char *str);

// 【算力优化版】写入字符串（格式：2字节大端长度 MSB/LSB + 字符串实际数据）
// 适用于：大老板已经提前算好了字符串长度，直接传进来，彻底避免重复调用 strlen。
void Write_StringWithLen(uint8_t **p, const char *str, uint16_t len);

// 写入 MQTT 协议特有的变长剩余长度 (Base-128 编码)
void Encode_Remaining_Length(uint8_t **p, uint16_t len);

#endif /* _BYTE_UTILS__H */
