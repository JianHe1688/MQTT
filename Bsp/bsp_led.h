/**
 * @file    bsp_led.h
 * @brief   板级支持包 - LED 驱动器 (终极规范版)
 *
 * 【架构定位与向上层提供的服务】
 * 本文件属于单片机四层架构中的最底层：BSP (Board Support Package) 层。
 * 它扮演着“硬件部门经理”的角色，是物理电气与纯软件逻辑之间的“翻译官”。
 * * 为其他层提供的具体服务如下：
 * 1. 对 Application 层 (调度者 / main函数)：
 * - 【隐藏恶心细节】：大老板不需要知道 STM32F10x 的 ODR 寄存器、RCC 时钟或引脚号。
 * - 【提供物理语义】：提供人类易读的绝对物理动作（如 BSP_LED_ON 开灯），而非高低电平。
 * - 【提供现成实体】：直接暴露实例化好的“物理分身”供调度者指挥，指哪打哪。
 * * 2. 对 Middleware 层 (中间件，如 MQTT、OS)：
 * - 纯 C 语言的中间件可以通过传入此处的对象指针或回调函数，间接操控物理状态指示，实现零耦合对接。
 *
 * 【红线原则】
 * 本文件绝对禁止 `#include` 任何业务层的头文件（如 app_mqtt.h），保证 100% 的跨项目可复用性。
 */

#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h" // 仅引入基础底层库，不碰任何业务逻辑
#include <stdbool.h>

/* ================== 1. 状态地图 (The State Map) ================== */
/**
 * @brief 角色：状态地图
 * @note  规范输入输出。消灭魔法数字 0 和 1，让大老板用明确的“意图”下达指令。
 */
typedef enum {
    BSP_LED_OFF = 1,
    BSP_LED_ON  = 0,
    BSP_LED_TOGGLE // 状态翻转
} BSP_LED_State_e;

/* ================== 2. 物理分身图纸 (The Digital Twin Blueprint) ================== */
/**
 * @brief 角色：档案袋 / 物理分身图纸
 * @note  面向对象思想的载体。将灯的物理属性(端口、引脚、极性)打包，方便批量生产。
 */
typedef struct {
    GPIO_TypeDef* port;         // 端口
    uint16_t      pin;          // 引脚
    uint32_t      clock;        // 时钟
    uint8_t       active_level; // 点亮电平：1为高电平亮，0为低电平亮
} BSP_LED_Device_t;

/* ================== 3. 暴露实体对象 (The Objects) ================== */
/**
 * @brief 角色：真实物理分身 (数字孪生实体)
 * @note  【注意】加上 const 后，这成为了一张“只读图纸”。
 * 应用层只能拿着它去调用干活的方法，绝对无法在业务逻辑里篡改它的引脚配置！
 */
extern const BSP_LED_Device_t BSP_LED_System; 
// extern const BSP_LED_Device_t BSP_LED_Alarm; 

/* ================== 4. API 动作 (The Methods) ================== */
/**
 * @brief 角色：拓荒者 (Initializer) 
 * @note  系统上电时的基建工程，由大老板统一调用。
 */
void BSP_LED_InitAll(void);

/**
 * @brief 角色：执行者 (The Actuator)
 * @note  接收大老板手中的“遥控器 (const 指针)”和“状态地图 (Enum)”，执行物理动作。
 */
void BSP_LED_SetState(const BSP_LED_Device_t* dev, BSP_LED_State_e state);

#endif /* __BSP_LED_H */
