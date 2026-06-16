/**
 * @file    bsp_i2c.h
 * @brief   板级支持包 - [软件 I2C] 底层驱动模板
 *
 * 【架构定位】
 * 本文件是纯粹的 I2C 时序信号发生器。
 * 绝对不包含任何具体设备（如 MPU6050、OLED）的寄存器地址和业务逻辑。
 * 它只负责产生标准的起始位、停止位、发送字节、读取应答。
 */

#ifndef __BSP_I2C_H
#define __BSP_I2C_H

#include "stm32f10x.h"
#include <stdbool.h>

// 【图纸设计】定义 I2C 硬件所需的“绝对物理属性”
typedef struct 
{
    GPIO_TypeDef* scl_port;   // 时钟线(SCL)所在的端口 (例如 GPIOB)
    uint16_t            scl_pin;    // 时钟线(SCL)的引脚编号 (例如 GPIO_Pin_6)
    GPIO_TypeDef* sda_port;   // 数据线(SDA)所在的端口 (例如 GPIOB)
    uint16_t            sda_pin;    // 数据线(SDA)的引脚编号 (例如 GPIO_Pin_7)
    uint32_t            gpio_clk;   // 这两个引脚所在端口的时钟 (例如 RCC_APB2Periph_GPIOB)
} BSP_I2C_Device_t; 

// 【暴露实体】向外部声明：底层车间已经组装好了这两条总线！
extern const BSP_I2C_Device_t BSP_I2C_OLED;   // 声明：专供 OLED 屏幕使用的 I2C 总线
extern const BSP_I2C_Device_t BSP_I2C_Sensor; // 声明：专供温湿度/姿态传感器使用的 I2C 总线

// 【API 声明】向外部暴露的动作接口（遥控器上的按钮）
// 1. 初始化总线引脚
void BSP_I2C_Init(const BSP_I2C_Device_t* dev);

// 2. 产生 I2C 起始信号
void BSP_I2C_Start(const BSP_I2C_Device_t* dev);

// 3. 产生 I2C 停止信号
void BSP_I2C_Stop(const BSP_I2C_Device_t* dev);

// 4. 发送一个字节，并等待从机的应答(ACK)
// 返回值: true=收到应答(通讯成功), false=未收到应答(设备掉线或地址错)
bool BSP_I2C_SendByte(const BSP_I2C_Device_t* dev, uint8_t data);

// 5. 读取一个字节
// 参数 ack: 读完之后，是否向从机发送继续读的应答 (true=继续读, false=读完了不要再发了)
uint8_t BSP_I2C_ReadByte(const BSP_I2C_Device_t* dev, bool ack);

#endif // __BSP_I2C_H
