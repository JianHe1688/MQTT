/**
 * @file    ringbuffer.h
 * @brief   中间件层 - 工业级无锁环形缓冲区 (RingBuffer)
 *
 * 【架构定位】
 * 纯粹的内存管理数据结构，不包含任何业务逻辑，不依赖任何具体硬件。
 * * 【性能预警】
 * 为了启用极速位运算，传入的缓冲区容量 (capacity) 必须是 2 的 N 次方！
 * 例如：16, 32, 64, 128, 256, 512, 1024...
 */

#ifndef __RINGBUFFER_H
#define __RINGBUFFER_H

#include <stdint.h>
#include <stdbool.h>

/* ================= 1. 数据模型 ================= */
typedef struct {
    uint8_t* buffer;           // 指向外部物理内存池的指针
    uint16_t capacity;         // 内存池容量 (必须为 2 的 N 次方)
    uint16_t mask;             // 掩码，用于极致加速的位运算 (等于 capacity - 1)
    
    // 【架构巨坑防护】必须加 volatile，因为中断和主循环会并发修改它们！
    volatile uint16_t head;    // 写指针
    volatile uint16_t tail;    // 读指针
} RingBuffer_t;

/* ================= 2. 标准化 API ================= */

/**
 * @brief 初始化环形缓冲区
 * @param rb       缓冲区对象指针
 * @param mem_pool 真正存放数据的外部物理数组
 * @param size     数组的大小 (必须是 2 的 N 次方)
 */
void RingBuffer_Init(RingBuffer_t* rb, uint8_t* mem_pool, uint16_t size);

/**
 * @brief [生产者] 压入单个字节 (极速函数，供底层中断调用)
 * @return true: 写入成功; false: 缓冲区已满，丢弃数据
 */
bool RingBuffer_Push(RingBuffer_t* rb, uint8_t data);

/**
 * @brief [消费者] 弹出单个字节 (供业务层调用)
 * @param pData 接收数据的指针
 * @return true: 弹出成功; false: 缓冲区为空
 */
bool RingBuffer_Pop(RingBuffer_t* rb, uint8_t* pData);

/**
 * @brief 批量弹出数据 (提高业务层读取效率)
 * @param pData 接收数据的数组
 * @param len   期望读取的长度
 * @return 实际成功读取的字节数
 */
uint16_t RingBuffer_PopArray(RingBuffer_t* rb, uint8_t* pData, uint16_t len);

/**
 * @brief 获取当前有效数据量
 */
uint16_t RingBuffer_GetCount(const RingBuffer_t* rb);

/**
 * @brief 清空缓冲区
 */
void RingBuffer_Clear(RingBuffer_t* rb);

#endif /* __RINGBUFFER_H */
