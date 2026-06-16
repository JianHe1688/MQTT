/**
 * @file    dev_dht11.h
 * @brief   设备层 - DHT11 温湿度传感器驱动 (单总线外设)
 * * 【架构说明】
 * 本文件属于 DEV (Device) 层，专门负责外挂设备的驱动。
 * 它向下调用 BSP 层的 GPIO 和 Delay 能力，向上给 APP 层提供纯净的物理数据。
 */

#ifndef __DEV_DHT11_H
#define __DEV_DHT11_H

#include "stm32f10x.h"
#include <stdbool.h>

// 【硬件接口宏定义】如果在开发板上换了引脚，只需要改这里！
#define DHT11_PORT       GPIOB
#define DHT11_PIN        GPIO_Pin_12
#define DHT11_CLK        RCC_APB2Periph_GPIOB

// 【数据档案袋】用于向上层汇报解析好的物理数据
typedef struct {
    uint8_t temp_int;  // 温度整数部分
    uint8_t temp_dec;  // 温度小数部分
    uint8_t humi_int;  // 湿度整数部分
    uint8_t humi_dec;  // 湿度小数部分
} DEV_DHT11_Data_t;

// 【对外暴露的接口】
void DEV_DHT11_Init(void);
bool DEV_DHT11_Read(DEV_DHT11_Data_t* out_data);

#endif /* __DEV_DHT11_H */
