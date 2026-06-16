#include "stm32f10x.h"   // 如果换 F4，只需要换 CMSIS 头文件

static uint32_t tick_us = 0;
static uint32_t tick_ms = 0;

/**
 * @brief SysTick 延时初始化（增强可移植版本）
 * @note 自动根据系统时钟配置 SysTick
 */
void Delay_Init(void)
{
    // === 1. SysTick 时钟源统一用 HCLK（更通用）===
    SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK);

    // === 2. 重新计算 tick ===
    // SystemCoreClock = CPU 主频（CMSIS 标准变量）
    tick_us = SystemCoreClock / 1000000UL;
    tick_ms = SystemCoreClock / 1000UL;

    // 防止溢出保护（非常重要）
    if (tick_us == 0) tick_us = 1;
    if (tick_ms == 0) tick_ms = 1;
}

/**
 * @brief 微秒延时（通用版）
 */
void Delay_us(uint32_t us)
{
    uint32_t ticks = us * tick_us;

    SysTick->LOAD = ticks - 1;
    SysTick->VAL  = 0;

    //  修复关键：必须把时钟源选择位（CLKSOURCE）加上，否则会被打回 8 分频！
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    while (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk));

    SysTick->CTRL = 0;
}
	
/**
 * @brief 毫秒延时（通用版）
 */
void Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        Delay_us(1000);
    }
}
