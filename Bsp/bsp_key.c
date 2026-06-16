#include "bsp_key.h"
#include "stddef.h"//NULL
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
#define KEY_LEDTOGGLE_PORT				GPIOA
#define KEY_LEDTOGGLE_PIN				GPIO_Pin_13
#define KEY_LEDTOGGLE_CLK				RCC_APB2Periph_GPIOA
#define	KEY_LEDTOGGLE_ACTIVE_LVL		0		//有效电平--0是按下

/* ================= 2. 实体实例化 (实例化采购) ================= */
/**
 * @brief 角色：真实物理分身装配
 * @note  使用宏定义来装配我们的物理分身，并在内存中真实分配空间。
 */
const	BSP_KEY_Device_t BSP_KEY_LedToggle={
	KEY_LEDTOGGLE_PORT,
	KEY_LEDTOGGLE_PIN,
	KEY_LEDTOGGLE_CLK,
	KEY_LEDTOGGLE_ACTIVE_LVL
};

 /* ================= 3. 内部私有函数 (static 软禁) ================= */
/**
 * @brief 单个设备的底层初始化 (对大老板隐藏)
 */

static void BSP_KEY_LedToggle_InitDevice(const BSP_KEY_Device_t*dev)
{
	BSP_ASSERT(dev!=NILL);
	
	//配置部分
	/*开启时钟*/
	RCC_APB2PeriphClockCmd(dev->clock, ENABLE);		//开启GPIOB的时钟
	
	/*GPIO初始化*/
	GPIO_InitTypeDef GPIO_InitStructure;
	if (dev->active_level == 0) {
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // 低电平有效就上拉
    } else {
        GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD; // 高电平有效就下拉
    }
	GPIO_InitStructure.GPIO_Pin = dev->pin ;
	GPIO_Init(dev->port, &GPIO_InitStructure);	

}

/* ================= 4. 对外暴露的 API ================= */
/**
 * @brief 大老板的一键初始化接口
 */

void BSP_KEY_InitAll(void)
{
	// 1. 逐个初始化硬件
    BSP_KEY_LedToggle_InitDevice(&BSP_KEY_LedToggle);
    
    // 2. 赋予安全初始状态 (利用枚举，拒绝魔法数字)

}

/**
 * @brief 绝对物理状态读取 (侦察兵)
 * @return BSP_KEY_State_e: 返回 BSP_KEY_PRESSED (按下) 或 BSP_KEY_RELEASED (松开)
 */
BSP_KEY_State_e	BSP_KEY_GetState(const BSP_KEY_Device_t* dev)
{
	// 门卫防线：如果图纸是空的，为了安全起见，默认报告“没按下”
	BSP_ASSERT(dev!=NULL);
	if(dev==NULL)	return	BSP_KEY_RELEASED;
	
	//获取当前的状态
	uint8_t	current_physical_level=GPIO_ReadInputDataBit(dev->port,dev->pin);
	
	// 第二步：逻辑提纯 (极其优雅的极性抹平)
    // 如果当前读到的电平，刚好等于这颗按键图纸上定义的“有效触发电平”...
	if(current_physical_level==dev->active_level)	return BSP_KEY_PRESSED;
	else	return BSP_KEY_RELEASED;
}

