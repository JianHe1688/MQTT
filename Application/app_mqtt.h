/**
 * @file    app_mqtt.h
 * @brief   应用层 - MQTT 业务逻辑封装 (彻底解放 main.c)
 */

#ifndef __APP_MQTT_H
#define __APP_MQTT_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief  应用层 MQTT 业务初始化
 * @note   在单片机硬件初始化完成后调用一次
 */
void APP_MQTT_Init(void);

/**
 * @brief  应用层 MQTT 业务大循环任务
 * @note   放入 main.c 的 while(1) 中高频调用
 */
void APP_MQTT_Task(void);

#endif /* __APP_MQTT_H */
