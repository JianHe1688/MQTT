/**
 * @file    ringbuffer.c
 * @brief   中间件层 - 工业级无锁环形缓冲区核心算法实现
 */

#include "ringbuffer.h"
#include <stddef.h> // 提供 NULL 宏的定义

/* ================= 内部工具函数 ================= */

/**
 * @brief 检查一个数是否为 2 的 N 次方 (极其精妙的位运算)
 * * 【原理解析】：
 * 任何 2 的 N 次方，在二进制下都只有一个 '1'，其余全为 '0'。
 * 例如：8  = 0000 1000
 * 那么 8-1 = 7  = 0000 0111
 * 将它们按位与(&)：0000 1000 & 0000 0111 = 0000 0000 (等于0)
 * 只有 2 的 N 次方才能满足 (n & (n-1)) == 0 这个数学定律！
 */
static bool is_power_of_two(uint16_t n)
{
    return (n > 0) && ((n & (n - 1)) == 0);
}

/* ================= API 实现 ================= */

void RingBuffer_Init(RingBuffer_t* rb, uint8_t* mem_pool, uint16_t size)
{
    // 门卫防线：防止上层大老板传进来空指针
    if (rb == NULL || mem_pool == NULL) return;
    
    // 【架构级拦截】：
    // 强制阻断：如果传入的 size 不是 2 的 N 次方（比如传了 500），立刻死机拦截！
    // 因为这套极限性能的代码依赖掩码(mask)位运算，如果不是 2^N，后续的绕圈寻址会发生恐怖的内存越界。
    if (!is_power_of_two(size)) {
        while(1); 
    }

    rb->buffer   = mem_pool; // 将中间件的指针指向大老板在外部开辟的物理内存
    rb->capacity = size;     // 记录总容量
    
    // 【掩码魔法】：生成一个全为 1 的低位掩码
    // 举例：size = 512 (二进制 0000 0010 0000 0000)
    // mask = 512 - 1 = 511 (二进制 0000 0001 1111 1111)
    // 这个 mask 将在后面替代除法取余(%)运算，性能暴增！
    rb->mask     = size - 1; 
    
    rb->head     = 0;        // 写指针归零
    rb->tail     = 0;        // 读指针归零
}

bool RingBuffer_Push(RingBuffer_t* rb, uint8_t data)
{
    if (rb == NULL) return false;

    // 【极速折返计算】：用按位与(&)代替取模(%)
    // 假设 capacity = 512, mask = 511 (0x01FF)
    // 正常情况：head = 5，5+1 = 6，6 & 511 = 6。正常推进。
    // 临界折返：head = 511，511+1 = 512 (0x0200)。
    // 512 & 511 (0x0200 & 0x01FF) = 0x0000。
    // 瞬间完美归零！完全不需要 if(head >= capacity) head = 0; 这种打断 CPU 流水线的判断语句。
    uint16_t next_head = (rb->head + 1) & rb->mask;

    // 判满逻辑：如果写指针往前走一步，正好踩到了读指针的脚后跟，说明水池满了
    // 此时强制丢弃新来的数据，保护旧数据不被覆盖
    if (next_head == rb->tail) {
        return false; 
    }

    rb->buffer[rb->head] = data; // 把数据稳稳存入当前头指针所在的物理内存
    rb->head = next_head;        // 头指针向前迈进
    
    return true; // 写入成功
}

bool RingBuffer_Pop(RingBuffer_t* rb, uint8_t* pData)
{
    if (rb == NULL || pData == NULL) return false;

    // 判空逻辑：当读指针追上了写指针，说明水池里一滴水都没了
    if (rb->head == rb->tail) {
        return false; 
    }

    *pData = rb->buffer[rb->tail];             // 取出读指针当前指向的数据
    rb->tail = (rb->tail + 1) & rb->mask;      // 读指针向前迈进 (同样使用位运算瞬间完成环形绕圈)
    
    return true; // 读取成功
}

uint16_t RingBuffer_PopArray(RingBuffer_t* rb, uint8_t* pData, uint16_t len)
{
    if (rb == NULL || pData == NULL || len == 0) return 0;

    uint16_t read_count = 0;
    
    // 批量捞水：
    // 条件1：还没捞够大老板要的长度 (read_count < len)
    // 条件2：水池里还有水 (rb->head != rb->tail)
    // 只要同时满足，就一直捞
    while ((read_count < len) && (rb->head != rb->tail)) 
    {
        pData[read_count] = rb->buffer[rb->tail]; // 取水
        rb->tail = (rb->tail + 1) & rb->mask;     // 读指针绕圈
        read_count++;                             // 战利品加一
    }
    
    return read_count; // 返回实际捞到的字节数 (可能小于期望的 len)
}

uint16_t RingBuffer_GetCount(const RingBuffer_t* rb)
{
    if (rb == NULL) return 0;

    // 【终极数学魔法：无符号整数溢出与掩码的完美结合】
    // 为什么不需要写 if (head >= tail) 和 else 分段计算了？
    // 
    // 案例1 (正常情况): head = 10, tail = 2, mask = 511. 
    // (10 - 2) & 511 = 8 & 511 = 8。没问题。
    //510 511 0 1 2(无) 
    // 案例2 (绕圈折返): head = 2 (跑到前面去了), tail = 510, 容量 512, mask = 511 (0x01FF).
    // 直觉上 2 - 510 是负数。
    // 但在 C 语言中，这两个变量都是 uint16_t (无符号 16 位整数)！
    // 计算 2 - 510 时，底层会发生向下溢出：
    // 2 - 510 = -508。在 uint16_t 中，-508 实际上是 65536 - 508 = 65028 (十六进制 0xFE04)。
    // 接着我们对它应用掩码： 65028 & 511 (即 0xFE04 & 0x01FF)。
    // 0xFE04 = 1111 1110 0000 0100
    // 0x01FF = 0000 0001 1111 1111
    // 按位与后得到：0000 0000 0000 0100 = 4 ！！！
    // 完美算出了真实的数据量 (下标 510, 511, 0, 1，正好是 4 个数据)！
    return (rb->head - rb->tail) & rb->mask;
}

void RingBuffer_Clear(RingBuffer_t* rb)
{
    if (rb == NULL) return;
    
    // 清空操作不需要真的去用 memset 擦除物理内存。
    // 只需要把读写指针拉回到同一起跑线，水池在逻辑上就瞬间干涸了。
    // 里面的旧数据（脏数据）会被后面 Push 进来的新数据自然覆盖。
    rb->head = 0;
    rb->tail = 0;
}
