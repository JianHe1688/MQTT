/**
 * @file    bsp_basic_timer.h
 * @brief   底层基建 - 纯硬件定时中断 (如 TIM6/TIM7)
 */
#ifndef __BSP_BASIC_TIMER_H
#define __BSP_BASIC_TIMER_H

#include "stm32f10x.h"

typedef void (*BSP_BasicTimer_Cb_t)(void);

// 物理分身
typedef struct {
    TIM_TypeDef* timer_periph;
    uint32_t     timer_clk;
    IRQn_Type    irq_n;
} BSP_BasicTimer_Device_t;

extern const BSP_BasicTimer_Device_t BSP_Timer_PID_Loop; // 专门用于 PID 算法的定时器

// 初始化并设定触发频率 (如传入 100 代表 100Hz，即 10ms 中断一次)
void BSP_BasicTimer_Init(const BSP_BasicTimer_Device_t* dev, uint32_t freq_hz);
void BSP_BasicTimer_SetCallback(const BSP_BasicTimer_Device_t* dev, BSP_BasicTimer_Cb_t cb);
void BSP_BasicTimer_Start(const BSP_BasicTimer_Device_t* dev);
void BSP_BasicTimer_Stop(const BSP_BasicTimer_Device_t* dev);

#endif
