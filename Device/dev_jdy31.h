/**
 * @file    dev_jdy31.h
 * @brief   设备驱动层 - JDY-31 蓝牙透传模组 (带标准移植层)
 *
 * 【架构定位】
 * 向上层：屏蔽蓝牙 AT 指令，提供统一的设备名、配对码设置与透传接口。
 * 向下层：通过【移植层】与硬件解耦，实现零修改跨平台移植。
 */

#ifndef __DEV_JDY31_H
#define __DEV_JDY31_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================== *
 * 【移植层 (Porting Layer)】                                                     *
 * 移植说明：当你要把此驱动移植到其他单片机或库时，**只需要修改这一个区域**！      *
 * ============================================================================== */

// 1. 引入当前平台的底层驱动头文件
#include "bsp_uart.h" 
// #include "bsp_gpio.h" // 如果你用到了 STATE 状态指示引脚，在这里包含底层 GPIO 库

// 2. 映射底层的硬件对象类型 (解耦物理管道)
typedef BSP_UART_Device_t   JDY_UART_HANDLE; 
// typedef BSP_GPIO_Device_t   JDY_GPIO_HANDLE; // 如果需要操作引脚，在这里映射

// 3. 映射底层动作接口 (利用宏定义进行动作“重定向”)
#define JDY_PORT_SEND_BYTE(dev, byte)      BSP_UART_SendByte(dev, byte)
#define JDY_PORT_SEND_STRING(dev, str)     BSP_UART_SendString(dev, str)

// 4. 映射系统延时接口 (蓝牙复位和等待指令需要用到)
extern void delay_ms(uint32_t ms); 
#define JDY_PORT_DELAY_MS(ms)              delay_ms(ms)


/* ============================================================================== *
 * 【内部数据模型 (Model)】                                                       *
 * ============================================================================== */

/* 模组状态地图 */
typedef enum {
    JDY_STATE_OFFLINE = 0,    // 掉线/硬件未就绪
    JDY_STATE_CMD_MODE,       // 指令模式 (未连接手机，可发 AT 配置)
    JDY_STATE_WAITING,        // 广播中 (被动等待手机连接)
    JDY_STATE_DATA_MODE,      // 透传模式 (已连接手机，发什么就透传什么)
    JDY_STATE_ERROR           // 模块异常
} DEV_JDY31_State_e;

/* 物理分身图纸 */
typedef struct {
    const JDY_UART_HANDLE* uart_channel; // 使用上面重定义的抽象句柄
    
    // 【硬件特性预留】：如果有接 STATE 针脚，解开下面的注释
    // const JDY_GPIO_HANDLE* state_pin; 
} DEV_JDY31_Device_t;

/* 暴露实体对象 */
extern const DEV_JDY31_Device_t DEV_Bluetooth;


/* ============================================================================== *
 * 【导出接口 (Exported API)】                                                    *
 * 服务对象：应用层 (如 main.c)                                                   *
 * ============================================================================== */

/**
 * @brief 唤醒蓝牙模块并自检
 */
bool DEV_JDY31_HardwareReset(const DEV_JDY31_Device_t* dev);

/**
 * @brief 配置蓝牙参数并进入广播等待状态
 * @param name 蓝牙名称 (如 "MyJDY_Car")
 * @param pin  配对码 (如 "1234")
 */
bool DEV_JDY31_ConnectNetwork(const DEV_JDY31_Device_t* dev, const char* name, const char* pin);

/**
 * @brief 开启 Socket (蓝牙无 TCP 概念，此接口用于检查是否已连上手机)
 */
bool DEV_JDY31_OpenSocket(const DEV_JDY31_Device_t* dev, const char* ip, uint16_t port);

/**
 * @brief 发送纯业务载荷 (透传发给手机)
 */
bool DEV_JDY31_SendData(const DEV_JDY31_Device_t* dev, const uint8_t* payload, uint16_t len);

/**
 * @brief 供上层查询当前蓝牙状态
 */
DEV_JDY31_State_e DEV_JDY31_GetState(void);


/* ============================================================================== *
 * 【系统挂载接口 (Hooks)】                                                       *
 * 服务对象：中断服务函数 (ISR)                                                   *
 * ============================================================================== */

/**
 * @brief 接收回调函数 (必须挂载到底层串口的 RX 中断中)
 */
void DEV_JDY31_RxCallback(uint8_t rx_data);

#endif /* __DEV_JDY31_H */
