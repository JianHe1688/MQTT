/**
 * @file    bsp_pwm.h
 * @brief   底层基建 - 硬件 PWM 发生器 (专职调速、调光)
 */

#ifndef __BSP_PWM_H
#define __BSP_PWM_H

#include <stdint.h>
#include "stm32f10x.h"

/* ================= 物理分身图纸 ================= */
typedef struct {
    TIM_TypeDef* timer_periph;  // 定时器基地址 (如 TIM2)
    uint32_t        timer_clk;     // 定时器时钟
    uint8_t         timer_channel; // 使用的通道 (1, 2, 3, 4)
    GPIO_TypeDef* port;          // 输出引脚所在端口
    uint16_t        pin;           // 输出引脚
    uint32_t        gpio_clk;      // GPIO 时钟
    uint16_t        arr_value;     // 分辨率上限 (极其重要：如设为 1000，则精度为千分之一)
} BSP_PWM_Device_t;

/* ================= 暴露的实体对象 ================= */
// 命名规范：明确指出这个 PWM 通道是干什么用的
extern const BSP_PWM_Device_t BSP_PWM_MotorLeft;  // 左轮电机驱动
extern const BSP_PWM_Device_t BSP_PWM_MotorRight; // 右轮电机驱动

/* ================= 标准化 API ================= */

/**
 * @brief 初始化 PWM 物理通道
 * @param freq_hz PWM 的震荡频率 (例如电机常用 10000Hz~20000Hz 以消除人耳啸叫)
 * @note  失败即死机，无返回值
 */
void BSP_PWM_Init(const BSP_PWM_Device_t* dev, uint32_t freq_hz);

/**
 * @brief 设置目标占空比 (人类语义接口)
 * @param duty_per_mille 千分比占空比 (输入范围：0 ~ 1000 代表 0.0% ~ 100.0%)
 */
void BSP_PWM_SetDuty(const BSP_PWM_Device_t* dev, uint16_t duty_per_mille);

#endif /* __BSP_PWM_H */
