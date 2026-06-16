/**
 * @file    bsp_pwm.c
 * @brief   底层基建 - PWM 发生器核心实现
 */

#include "bsp_pwm.h"
#include <stddef.h>

/* ================= 实体实例化 ================= */

// 实例：左轮电机使用 TIM2 通道 2 (PA1)
const BSP_PWM_Device_t BSP_PWM_MotorLeft = {
    TIM2, RCC_APB1Periph_TIM2, 2, 
    GPIOA, GPIO_Pin_1, RCC_APB2Periph_GPIOA, 
    1000 // ARR 设为 1000，完美对应千分比占空比
};

/* ================= API 实现 ================= */

void BSP_PWM_Init(const BSP_PWM_Device_t* dev, uint32_t freq_hz)
{
    if (dev == NULL || freq_hz == 0) {
        while(1); // Fail-Fast：参数非法当场拦截
    }

    GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_OCInitTypeDef TIM_OCInitStructure;

    // 1. 开启时钟 (注意 TIM2~TIM7 通常在 APB1，高级定时器 TIM1/TIM8 在 APB2)
    RCC_APB2PeriphClockCmd(dev->gpio_clk | RCC_APB2Periph_AFIO, ENABLE);
    if (dev->timer_periph == TIM1 || dev->timer_periph == TIM8) {
        RCC_APB2PeriphClockCmd(dev->timer_clk, ENABLE);
    } else {
        RCC_APB1PeriphClockCmd(dev->timer_clk, ENABLE);
    }

    // 2. 引脚配置：必须是复用推挽输出 (AF_PP)，交出控制权给定时器硬件
    GPIO_InitStructure.GPIO_Pin = dev->pin;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(dev->port, &GPIO_InitStructure);

    // 3. 核心时基计算：根据目标频率计算预分频值 (PSC)
    // 假设 SystemCoreClock = 72MHz
    uint32_t timer_base_clock = SystemCoreClock; 
    uint16_t psc = (timer_base_clock / (freq_hz * dev->arr_value)) - 1;

    TIM_TimeBaseStructure.TIM_Period = dev->arr_value - 1; // 自动重装载值
    TIM_TimeBaseStructure.TIM_Prescaler = psc;
    TIM_TimeBaseStructure.TIM_ClockDivision = 0;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(dev->timer_periph, &TIM_TimeBaseStructure);

    // 4. 配置输出比较 (PWM 模式)
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0; // 默认占空比为 0 (电机停转)
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;

    // 5. 根据通道号智能路由配置
    switch(dev->timer_channel) {
        case 1: 
            TIM_OC1Init(dev->timer_periph, &TIM_OCInitStructure); 
            TIM_OC1PreloadConfig(dev->timer_periph, TIM_OCPreload_Enable); 
            break;
        case 2: 
            TIM_OC2Init(dev->timer_periph, &TIM_OCInitStructure); 
            TIM_OC2PreloadConfig(dev->timer_periph, TIM_OCPreload_Enable); 
            break;
        case 3: 
            TIM_OC3Init(dev->timer_periph, &TIM_OCInitStructure); 
            TIM_OC3PreloadConfig(dev->timer_periph, TIM_OCPreload_Enable); 
            break;
        case 4: 
            TIM_OC4Init(dev->timer_periph, &TIM_OCInitStructure); 
            TIM_OC4PreloadConfig(dev->timer_periph, TIM_OCPreload_Enable); 
            break;
        default:
            while(1); // 不存在的通道，拦截死机
    }

    // 使能自动重装载，并开启定时器
    TIM_ARRPreloadConfig(dev->timer_periph, ENABLE);
    
    // 【架构巨坑防护】：如果是高级定时器 (TIM1, TIM8)，必须额外开启 MOE 主输出使能！
    if (dev->timer_periph == TIM1 || dev->timer_periph == TIM8) {
        TIM_CtrlPWMOutputs(dev->timer_periph, ENABLE);
    }
    
    TIM_Cmd(dev->timer_periph, ENABLE);
}

void BSP_PWM_SetDuty(const BSP_PWM_Device_t* dev, uint16_t duty_per_mille)
{
    if (dev == NULL) return;
    
    // 安全防线：超限截断
    if (duty_per_mille > 1000) duty_per_mille = 1000;
    
    // 数学换算：将千分比映射到具体的 CCR 寄存器数值
    uint32_t ccr_val = ((uint32_t)duty_per_mille * dev->arr_value) / 1000;
    
    // 高速写入通道比较寄存器
    switch(dev->timer_channel) {
        case 1: dev->timer_periph->CCR1 = ccr_val; break;
        case 2: dev->timer_periph->CCR2 = ccr_val; break;
        case 3: dev->timer_periph->CCR3 = ccr_val; break;
        case 4: dev->timer_periph->CCR4 = ccr_val; break;
    }
}
