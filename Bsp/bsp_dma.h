/**
 * @file    bsp_dma.h
 * @brief   底层支持包 - DMA 全自动搬运工 (可移植版)
 */

#ifndef __BSP_DMA_H
#define __BSP_DMA_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================== *
 * 【移植层 (Porting Layer)】                        
 * 屏蔽寄存器细节。以 STM32F1 (Channel模式) 为例。若是 F4，则改为 Stream。
 * ============================================================================== */
#include "stm32f10x.h"

// 1. 硬件类型映射 (抽象通道句柄)
typedef DMA_Channel_TypeDef* DMA_HW_HANDLE; 

// 2. 硬件行为宏 (消除标准库函数名的强耦合)
#define DMA_HW_ENABLE_CLK(clk)            RCC_AHBPeriphClockCmd(clk, ENABLE)
#define DMA_HW_CLEAR_TC_FLAG(flag)        DMA_ClearITPendingBit(flag)
#define DMA_HW_GET_TC_FLAG(flag)          (DMA_GetITStatus(flag) != RESET)
#define DMA_HW_ENABLE_CHANNEL(h)          ((h)->CCR |= DMA_CCR1_EN)
#define DMA_HW_DISABLE_CHANNEL(h)         ((h)->CCR &= (uint16_t)(~DMA_CCR1_EN))
#define DMA_HW_SET_MEM_ADDR(h, addr)      ((h)->CMAR = (uint32_t)(addr))
#define DMA_HW_SET_DATA_LEN(h, len)       ((h)->CNDTR = (uint16_t)(len))

/* ================== 1. 数据模型 ================== */

// 搬运方向枚举 (屏蔽硬件定义的魔法数字)
typedef enum {
    BSP_DMA_DIR_MEM_TO_PERIPH = 0, // 内存 -> 外设 (如发送数据)
    BSP_DMA_DIR_PERIPH_TO_MEM,     // 外设 -> 内存 (如接收数据)
    BSP_DMA_DIR_MEM_TO_MEM         // 内存 -> 内存 (纯数据拷贝)
} BSP_DMA_Dir_e;

// 搬运完成锦囊
typedef void (*BSP_DMA_TcCallback_t)(void); 

/* ================== 2. 物理分身图纸 ================== */
/**
 * @brief DMA 配置蓝图
 * @note  由于 DMA 通道和具体外设(如 SPI1_TX)在硅片内部是焊死的，
 * 所以这里的图纸必须精准对应硬件手册。
 */
typedef struct {
    DMA_HW_HANDLE   channel;       // DMA 搬运通道 (如 DMA1_Channel3)
    uint32_t        dma_clk;       // DMA 时钟
    uint32_t        periph_addr;   // 绑定的外设数据寄存器绝对地址 (如 &SPI1->DR)
    BSP_DMA_Dir_e   direction;     // 搬运方向
    IRQn_Type       irq_n;         // 中断号
    uint32_t        tc_flag;       // 传输完成(TC)标志位宏
} BSP_DMA_Device_t;

/* ================== 3. 暴露专属实体 ================== */
// 【命名规范】：明确指出这个搬运工是服务于谁的
extern const BSP_DMA_Device_t BSP_DMA_SPI1_TX; 
extern const BSP_DMA_Device_t BSP_DMA_UART2_RX;

/* ================== 4. 通用 API ================== */

/**
 * @brief 雇佣搬运工：初始化 DMA 静态管线 (修好通道，但不发车)
 */
void BSP_DMA_Init(const BSP_DMA_Device_t* dev);

/**
 * @brief 挂载锦囊：搬运完成后的异步通知
 */
void BSP_DMA_SetTcCallback(const BSP_DMA_Device_t* dev, BSP_DMA_TcCallback_t cb);

/**
 * @brief 终极动作：下达搬运指令，瞬间发车！
 * @param mem_addr 内存数组的首地址
 * @param length   要搬运的数据个数
 */
void BSP_DMA_Start(const BSP_DMA_Device_t* dev, const uint8_t* mem_addr, uint16_t length);

#endif /* __BSP_DMA_H */
