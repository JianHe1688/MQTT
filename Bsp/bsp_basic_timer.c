#include "bsp_basic_timer.h"
#include <stddef.h>

/* ================= 1. 实体实例化 ================= */
// TIM1 是高级定时器，时钟线在 APB2 上！
const BSP_BasicTimer_Device_t BSP_Timer_PID_Loop = {
    TIM1, RCC_APB2Periph_TIM1, TIM1_UP_IRQn  // 注意：中断号是 TIM1_UP_IRQn
};

/* ================= 2. 内部锦囊 ================= */
static BSP_BasicTimer_Cb_t g_timer1_cb = NULL;

/* ================= 3. API 实现 ================= */

void BSP_BasicTimer_Init(const BSP_BasicTimer_Device_t* dev, uint32_t freq_hz)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    // 【修复点 1】：智能判断总线！TIM1 和 TIM8 在 APB2，其余通常在 APB1
    if (dev->timer_periph == TIM1 || dev->timer_periph == TIM8) {
        RCC_APB2PeriphClockCmd(dev->timer_clk, ENABLE);
    } else {
        RCC_APB1PeriphClockCmd(dev->timer_clk, ENABLE);
    }

    // 核心算法：配置预分频和重装载值，使其产生目标频率的中断
    uint16_t psc = 72 - 1; // 假设系统主频 72MHz，分频后为 1MHz 计数频率 (1us)
    uint16_t arr = (1000000 / freq_hz) - 1; 

    TIM_TimeBaseStructure.TIM_Period = arr;
    TIM_TimeBaseStructure.TIM_Prescaler = psc;
    TIM_TimeBaseStructure.TIM_ClockDivision = 0;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    // 重复计数器：高级定时器独有，必须写 0，否则中断频率不对
    TIM_TimeBaseStructure.TIM_RepetitionCounter = 0; 
    TIM_TimeBaseInit(dev->timer_periph, &TIM_TimeBaseStructure);

    // 清除上电时可能存在的更新标志，防止一开中断就误触发
    TIM_ClearITPendingBit(dev->timer_periph, TIM_IT_Update);
    TIM_ITConfig(dev->timer_periph, TIM_IT_Update, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel = dev->irq_n;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

void BSP_BasicTimer_SetCallback(const BSP_BasicTimer_Device_t* dev, BSP_BasicTimer_Cb_t cb) 
{
    // 【修复点 2】：正确核对实例与锦囊
    if (dev->timer_periph == TIM1) {
        g_timer1_cb = cb;
    }
}

void BSP_BasicTimer_Start(const BSP_BasicTimer_Device_t* dev) 
{
    TIM_Cmd(dev->timer_periph, ENABLE);
}

/* ================= 4. 底层消防员 ================= */

// 【修复点 3】：高级定时器的 Update(更新) 中断入口名带有 "_UP_"
void TIM1_UP_IRQHandler(void) 
{
    // 检查是否为更新中断
    if (TIM_GetITStatus(TIM1, TIM_IT_Update) != RESET) {
        TIM_ClearITPendingBit(TIM1, TIM_IT_Update); // 擦屁股
        
        if (g_timer1_cb != NULL) {
            g_timer1_cb(); // 呼叫上层 PID 算法
        }
    }
}
