/**
 * @file    bsp_led.c
 * @brief   板级支持包 - LED 驱动实现
 */

#include "bsp_led.h"
#include <stddef.h> 

/* ================= 0. 底层断言防线 (The Guard) ================= */
/**
 * @brief 角色：极端的门卫 / 巡逻兵
 * @note  实际项目中，这几行通常放在公用的 bsp_core.h 中。
 * 它的任务是在开发期，把传入空指针的恶劣行为直接“炸”出来卡死，逼迫修改。
 */
#ifdef DEBUG
    #define BSP_ASSERT(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__, __LINE__))
    void assert_failed(uint8_t* file, uint32_t line); // 需要在主程序中实现死循环打印
#else
    #define BSP_ASSERT(expr) ((void)0)
#endif

/* ================= 1. 魔法数字杀手 (Hardware Macros) ================= */
/**
 * @brief 角色：魔法数字杀手
 * @note  车间内部机密！将所有硬件参数宏定义化。
 * 未来硬件改版，底层工人只需要修改这 4 行，上方所有代码和主程序一行都不用改！
 */
#define LED_SYS_PORT          GPIOC
#define LED_SYS_PIN           GPIO_Pin_13
#define LED_SYS_CLK           RCC_APB2Periph_GPIOC
#define LED_SYS_ACTIVE_LVL    0   // 低电平点亮

/* ================= 2. 实体实例化 (实例化采购) ================= */
/**
 * @brief 角色：真实物理分身装配
 * @note  使用宏定义来装配我们的物理分身，并在内存中真实分配空间。
 */
const BSP_LED_Device_t BSP_LED_System = {
    LED_SYS_PORT, 
    LED_SYS_PIN, 
    LED_SYS_CLK, 
    LED_SYS_ACTIVE_LVL
};

/* ================= 3. 内部私有函数 (static 封装) ================= */
/**
 * @brief 角色：拓荒者 (底层干活的基建队)
 * @note  加上 static 关键字，彻底将其软禁在车间内部。大老板看不见，也不会发生同名冲突。
 */
static void BSP_LED_InitDevice(const BSP_LED_Device_t* dev) 
{
    BSP_ASSERT(dev != NULL); // 门卫：开发期炸出空指针 Bug

    GPIO_InitTypeDef GPIO_InitStructure;
    
    RCC_APB2PeriphClockCmd(dev->clock, ENABLE); 
    
    GPIO_InitStructure.GPIO_Pin = dev->pin;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(dev->port, &GPIO_InitStructure);
}

/* ================= 4. 对外暴露的 API ================= */
/**
 * @brief 角色：拓荒者总指挥
 */
void BSP_LED_InitAll(void) 
{
    // 挨个使唤底层的基建队去干活
    BSP_LED_InitDevice(&BSP_LED_System);
    
    // 初始状态全部熄灭，利用状态地图，彻底拒绝魔法数字 0
    BSP_LED_SetState(&BSP_LED_System, BSP_LED_OFF); 
}

/**
 * @brief 角色：核心执行者 (结合了滤网与加工者)
 */
void BSP_LED_SetState(const BSP_LED_Device_t* dev, BSP_LED_State_e state) 
{
    BSP_ASSERT(led != NULL); // 门卫防线

    // 翻转逻辑特判 (滤网角色：利用异或 ^ 操作符，只翻转目标位，不干扰同一端口的其他针脚)
    if (state == BSP_LED_TOGGLE) {
        dev->port->ODR ^= dev->pin;
        return;
    }

    // 逻辑提纯加工者：算出当前应该输出的绝对物理电平 (屏蔽硬件设计的高低电平差异)
    uint8_t target_physical_level = (state == BSP_LED_ON) ? dev->active_level : !(dev->active_level);

    if (target_physical_level == 1) {
        GPIO_SetBits(dev->port, dev->pin);
    } else {
        GPIO_ResetBits(dev->port, dev->pin);
    }
}
