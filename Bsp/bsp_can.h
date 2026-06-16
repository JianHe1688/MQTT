/**
 * @file    bsp_can.h
 * @brief   底层总线驱动 - CAN 现场总线 (可移植版)
 */

#ifndef __BSP_CAN_H
#define __BSP_CAN_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================== *
 * 【移植层 (Porting Layer)】                        
 * 屏蔽寄存器细节。以 STM32F1 (bxCAN) 为例。
 * ============================================================================== */
#include "stm32f10x.h"

typedef CAN_TypeDef* CAN_HW_HANDLE; 

#define CAN_HW_ENABLE_CLK(clk)         RCC_APB1PeriphClockCmd(clk, ENABLE)
#define CAN_HW_ENABLE_GPIO_CLK(clk)    RCC_APB2PeriphClockCmd(clk | RCC_APB2Periph_AFIO, ENABLE)

/* ================== 1. 标准化数据模型 (The CAN Frame) ================== */
/**
 * @brief CAN 报文标准结构体 (高度抽象，屏蔽单片机内部的奇葩寄存器格式)
 */
typedef struct {
    uint32_t id;          // 报文 ID (标准帧 11 位，扩展帧 29 位)
    bool     is_ext_id;   // true: 扩展帧, false: 标准帧
    bool     is_rtr;      // true: 远程帧, false: 数据帧 (绝大多数情况是数据帧)
    uint8_t  dlc;         // 数据长度 (Data Length Code，取值 0~8)
    uint8_t  data[8];     // 数据载荷 (最多 8 字节)
} BSP_CAN_Msg_t;

// 接收回调锦囊
typedef void (*BSP_CAN_RxCallback_t)(const BSP_CAN_Msg_t* msg); 

/* ================== 2. 物理分身图纸 ================== */
typedef struct {
    CAN_HW_HANDLE   periph;      // CAN 外设基地址 (如 CAN1)
    uint32_t        periph_clk;  // CAN 时钟
    GPIO_TypeDef* port;        // 引脚所在端口
    uint16_t        pin_tx;      // TX 引脚
    uint16_t        pin_rx;      // RX 引脚
    uint32_t        gpio_clk;    // GPIO 时钟
    IRQn_Type       irq_rx_n;    // 接收中断号 (STM32 通常有 RX0 和 RX1 两个 FIFO)
} BSP_CAN_Device_t;

/* ================== 3. 暴露专属实体 ================== */
extern const BSP_CAN_Device_t BSP_CAN_Main; // 主 CAN 总线

/* ================== 4. 通用 API ================== */
/**
 * @brief 初始化 CAN 总线 (波特率配置在工业上通常固定，这里简化为内部配置)
 */
void BSP_CAN_Init(const BSP_CAN_Device_t* dev);

/**
 * @brief 挂载锦囊
 */
void BSP_CAN_SetRxCallback(const BSP_CAN_Device_t* dev, BSP_CAN_RxCallback_t cb);

/**
 * @brief 将组装好的报文丢入发送邮箱
 */
bool BSP_CAN_SendMsg(const BSP_CAN_Device_t* dev, const BSP_CAN_Msg_t* msg);

#endif /* __BSP_CAN_H */
