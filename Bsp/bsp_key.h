#ifndef	__BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* ================== 1. 状态地图 (The State Map) ================== */
/**
 * @brief BSP 只管物理，不管逻辑--规范上层的输入指令，拒绝魔法数字
 */
typedef enum
{
	BSP_KEY_PRESSED=0,
	BSP_KEY_RELEASED=1
}BSP_KEY_State_e;

/* ================== 2. 物理分身图纸 (The Digital Twin Blueprint) ================== */
/**
 * @brief 描述该外设所需的物理电气属性
 */

typedef struct
{
	GPIO_TypeDef*	port;
	uint16_t 		pin;
	uint32_t		clock;
	uint8_t			active_level;
}BSP_KEY_Device_t;


/* ================== 3. 暴露实体对象 (The Objects) ================== */
/**
 * @brief 声明外部可用的实体。必须加 const 锁死属性！
 */
extern const BSP_KEY_Device_t BSP_KEY_LedToggle;


/* ================== 4. API 动作 (The Methods) ================== */
/**
 * @brief 一键初始化所有该类外设
 */
void BSP_KEY_InitAll(void);
BSP_KEY_State_e	BSP_KEY_GetState(const BSP_KEY_Device_t* dev);

#endif
