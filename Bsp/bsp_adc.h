/**
 * @file    bsp_adc.h
 * @brief   底层基建 - 高速模数转换 (极致解耦版)
 */
#ifndef __BSP_ADC_H
#define __BSP_ADC_H

#include "stm32f10x.h"
#include "bsp_dma.h"         // 引入我们自己的 DMA 外设模块
#include "bsp_basic_timer.h" // 引入我们自己的基础定时器模块

typedef struct {
    ADC_TypeDef* adc_periph;
    uint32_t     adc_clk;
    GPIO_TypeDef* port;
    uint16_t     pin;
    uint32_t     gpio_clk;
    uint8_t      adc_channel;
    
    // 【依赖注入】：我不管 DMA 和 Timer 怎么配，我只持有它们的句柄！
    const BSP_DMA_Device_t* dma_channel_dev; 
    const BSP_BasicTimer_Device_t* trigger_timer_dev; 
} BSP_ADC_Device_t;

extern const BSP_ADC_Device_t BSP_ADC_MainVoltage;

void BSP_ADC_InitAutoStream(const BSP_ADC_Device_t* dev, uint16_t* buffer_ptr, uint32_t sample_freq_hz);

#endif
