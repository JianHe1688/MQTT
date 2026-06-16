/**
 * @file    dev_esp8266.h
 * @brief   设备层 - 工业级 ESP8266-01S 驱动 (基于 RingBuffer 防丢包架构)
 *
 * 【架构定位】
 * 向上：对业务层 (main/MQTT) 屏蔽烦人的 AT 指令，提供连网、透传接口。
 * 向下：通过宏定义移植层与 BSP 层解耦，随时可以零修改移植到其他单片机或 HAL 库。
 */

#ifndef __DEV_ESP8266_H
#define __DEV_ESP8266_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================== *
 * 【移植层 (Porting Layer)】 - 跨平台的核心开关 --就是在封装了一层接口,通过宏以及类型重新映射工作目录接口                                *
 * ============================================================================== */

// 1. 包含底层的硬件驱动头文件
#include "bsp_uart.h" 
#include "delay.h" // 根据你的工程引入精确延时头文件

// 2. 映射底层的硬件对象类型--typede是定义就是把BSP_UART_Device_t接入ESP_UART_HANDLE中
typedef BSP_UART_Device_t ESP_UART_HANDLE; 

// 3. 映射底层动作接口 (如果换平台，只改这里)--BSP_UART_SendByte,BSP_UART_SendString这两个对接ESP的接口实现解耦
#define ESP_PORT_SEND_BYTE(dev, byte)      BSP_UART_SendByte(dev, byte)
#define ESP_PORT_SEND_STRING(dev, str)     BSP_UART_SendString(dev, str)

// 4. 映射系统延时接口 (用于超时死等防死锁)
//获取外部的延时接口void Delay_ms(uint16_t nms);

extern void Delay_ms(uint16_t ms);
//提供给该模块
#define ESP_PORT_DELAY_MS(ms)              Delay_ms(ms)


/* ============================================================================== *
 * 【内部数据模型与状态机 (Model)】                                               *
 * ============================================================================== */

// 模组的有限状态机 (FSM)
typedef enum {
    ESP_STATE_OFFLINE = 0,    // 断网/未初始化
    ESP_STATE_CMD_MODE,       // 指令模式 (准备发送 AT)
    ESP_STATE_CONNECTING,     // 正在连接 WiFi
    ESP_STATE_DATA_MODE,      // 透传模式/TCP连通 (可以发送 MQTT 业务数据)
    ESP_STATE_ERROR           // 模块死机锁定
} DEV_ESP8266_State_e;

// 物理分身图纸
typedef struct {
    const ESP_UART_HANDLE* uart_channel; // 绑定的物理串口对象
} DEV_ESP8266_Device_t;

// 暴露实体对象，供主程序调用
extern const DEV_ESP8266_Device_t DEV_WifiModule;


/* ============================================================================== *
 * 【对外高级 API (Exported API)】 - 供主程序调用                                 *
 * ============================================================================== */

/**
 * @brief 初始化设备 (分配水池并挂载底层中断锦囊)
 */
void DEV_ESP8266_Init(void);

/**
 * @brief 硬件复位与自检 (必须第一步调用)
 * @return true 唤醒成功 / false 模块无响应
 */
bool DEV_ESP8266_HardwareReset(const DEV_ESP8266_Device_t* dev);

/**
 * @brief 连接 WiFi 路由器
 * @param ssid 路由器名称
 * @param pwd  密码
 */
bool DEV_ESP8266_ConnectNetwork(const DEV_ESP8266_Device_t* dev, const char* ssid, const char* pwd);

/**
 * @brief 建立 TCP Socket 连接
 * @param ip   目标服务器 IP
 * @param port 端口号
 */
bool DEV_ESP8266_OpenSocket(const DEV_ESP8266_Device_t* dev, const char* ip, uint16_t port);

/**
 * @brief 发送纯业务二进制载荷 (如 MQTT 报文)
 * @param payload 数据数组指针
 * @param len     数据长度
 */
bool DEV_ESP8266_SendData(const DEV_ESP8266_Device_t* dev, const uint8_t* payload, uint16_t len);

/**
 * @brief 获取当前模组网络状态
 */
DEV_ESP8266_State_e DEV_ESP8266_GetState(void);


/* ============================================================================== *
 * 【底层钩子 (Hooks)】 - 供 BSP 层中断调用                                       *
 * ============================================================================== */
void DEV_ESP8266_RxCallback(uint8_t rx_data);

#endif /* __DEV_ESP8266_H */
