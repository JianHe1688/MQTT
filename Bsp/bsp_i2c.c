/**
 * @file    bsp_i2c.c
 * @brief   板级支持包 - 软件 I2C 驱动实现
 */
#include "bsp_i2c.h"
#include <stddef.h>

/* ================= 0. 底层断言防线 ================= */
#ifdef DEBUG 
    #define BSP_ASSERT(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__,__LINE__))    
    extern void assert_failed(uint8_t* file ,uint32_t line);
#else 
    #define BSP_ASSERT(expr) ((void)0)
#endif

/* ================= 1. 魔法数字杀手 (Hardware Macros) ================= */
// [I2C 总线 1 - OLED 显示屏专用] (对应硬件 I2C1 的默认引脚)
#define I2C_OLED_SCL_PORT           GPIOB
#define I2C_OLED_SCL_PIN            GPIO_Pin_6
#define I2C_OLED_SDA_PORT           GPIOB
#define I2C_OLED_SDA_PIN            GPIO_Pin_7
#define I2C_OLED_GPIO_CLK           RCC_APB2Periph_GPIOB

// [I2C 总线 2 - 传感器专用] (对应硬件 I2C2 的默认引脚)
#define I2C_SENSOR_SCL_PORT         GPIOB
#define I2C_SENSOR_SCL_PIN          GPIO_Pin_10
#define I2C_SENSOR_SDA_PORT         GPIOB
#define I2C_SENSOR_SDA_PIN          GPIO_Pin_11
#define I2C_SENSOR_GPIO_CLK         RCC_APB2Periph_GPIOB

/* ================= 2. 实体实例化 ================= */
const BSP_I2C_Device_t BSP_I2C_OLED = {
    I2C_OLED_SCL_PORT,
    I2C_OLED_SCL_PIN,
    I2C_OLED_SDA_PORT,
    I2C_OLED_SDA_PIN,
    I2C_OLED_GPIO_CLK
};

const BSP_I2C_Device_t BSP_I2C_Sensor = {
    I2C_SENSOR_SCL_PORT,
    I2C_SENSOR_SCL_PIN,
    I2C_SENSOR_SDA_PORT,
    I2C_SENSOR_SDA_PIN,
    I2C_SENSOR_GPIO_CLK
};

/* ================= 3. 内部私有变量与工具函数 ================= */

/**
 * @brief 微秒级死区延时 (I2C 时序灵魂)
 * I2C 是一种对时序要求极其严格的协议，每次翻转引脚后必须等一会儿，芯片才能反应过来。
 */
static void I2C_Delay(void)
{
    // 这里的循环次数决定了 I2C 的波特率。72MHz 主频下，循环 10 次大约对应 400kHz (高速模式)
    uint8_t i = 10; 
    while(i--);
}

/* 内部引脚操作宏封装 (让后面的代码更像人类语言，而不是一堆 GPIO_SetBits) */
#define SCL_H(dev)      GPIO_SetBits((dev)->scl_port, (dev)->scl_pin)
#define SCL_L(dev)      GPIO_ResetBits((dev)->scl_port, (dev)->scl_pin)
#define SDA_H(dev)      GPIO_SetBits((dev)->sda_port, (dev)->sda_pin)
#define SDA_L(dev)      GPIO_ResetBits((dev)->sda_port, (dev)->sda_pin)
#define READ_SDA(dev)   GPIO_ReadInputDataBit((dev)->sda_port, (dev)->sda_pin)

/* ================= 4. 对外 API 动作实现 ================= */

/**
 * @brief I2C 引脚初始化
 * @note  【极其重要】SCL 和 SDA 必须配置为 开漏输出 (Open-Drain)！
 * 在开漏模式下，单片机只能拉低电平；想输出高电平时，必须靠外部上拉电阻拉高。
 * 这是为了防止多主机同时通信时发生电源短路烧毁芯片。
 */
void BSP_I2C_Init(const BSP_I2C_Device_t* dev)
{
    BSP_ASSERT(dev != NULL);
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(dev->gpio_clk, ENABLE);

    GPIO_InitStructure.GPIO_Pin = dev->scl_pin;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD; // 开漏输出！
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(dev->scl_port, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = dev->sda_pin;
    GPIO_Init(dev->sda_port, &GPIO_InitStructure);

    // I2C 空闲状态下，SCL 和 SDA 都必须是高电平
    SCL_H(dev);
    SDA_H(dev);
}

/**
 * @brief 产生起始信号 (START)
 * @note  时序规定：当 SCL 为高电平时，SDA 从高电平跳变到低电平，代表开始通信。
 */
void BSP_I2C_Start(const BSP_I2C_Device_t* dev)
{
    SDA_H(dev);
    SCL_H(dev);
    I2C_Delay();
    SDA_L(dev);     // SCL 稳稳处于高电平时，SDA 突然拉低，震慑全场，开始听我讲话
    I2C_Delay();
    SCL_L(dev);     // 钳住 I2C 总线，准备发送或接收数据
}

/**
 * @brief 产生停止信号 (STOP)
 * @note  时序规定：当 SCL 为高电平时，SDA 从低电平跳变到高电平，代表结束通信。
 */
void BSP_I2C_Stop(const BSP_I2C_Device_t* dev)
{
    SDA_L(dev);
    I2C_Delay();
    SCL_H(dev);     // SCL 先拉高
    I2C_Delay();
    SDA_H(dev);     // SCL 稳稳处于高电平时，SDA 释放回高电平，大家散会
    I2C_Delay();
}

/**
 * @brief 发送单字节并接收应答
 * @return bool: true 收到 ACK, false 收到 NACK (没收到)
 */
bool BSP_I2C_SendByte(const BSP_I2C_Device_t* dev, uint8_t data)
{
    uint8_t i;
    
    // 1. 逐个发出 8 位数据 (高位先发)
    for (i = 0; i < 8; i++)
    {
        // 准备数据：如果是 1 就拉高 SDA，0 就拉低 SDA
        if ((data & 0x80) != 0) SDA_H(dev);
        else SDA_L(dev);
        
        data <<= 1; // 数据左移，为发下一位做准备
        I2C_Delay();
        
        // 告诉从机：数据我摆好了，你可以读了
        SCL_H(dev); 
        I2C_Delay();
        // 收回时钟，准备摆下一个数据
        SCL_L(dev); 
    }

    // 2. 第 9 个时钟周期：交出 SDA 控制权，听从机有没有回复 ACK
    SDA_H(dev); // 主机释放数据线 (开漏模式下输出 1 等于断开引脚)
    I2C_Delay();
    SCL_H(dev); // 主机拉高时钟，准备听讲
    I2C_Delay();
    
    // 如果 SDA 是低电平，说明从机成功拉低了总线，也就是回复了 ACK
    bool ack_status = (READ_SDA(dev) == 0) ? true : false;
    
    SCL_L(dev); // 第 9 个时钟脉冲结束
    return ack_status;
}

/**
 * @brief 读取单字节
 */
uint8_t BSP_I2C_ReadByte(const BSP_I2C_Device_t* dev, bool ack)
{
    uint8_t i, receive_data = 0;

    SDA_H(dev); // 主机释放数据线，让从机来控制
    
    // 1. 逐个接收 8 位数据
    for (i = 0; i < 8; i++)
    {
        SCL_H(dev); // 主机拉高时钟，告诉从机：把数据放上来吧
        I2C_Delay();
        
        receive_data <<= 1; // 腾出最低位
        if (READ_SDA(dev))  // 读取总线上的高低电平
        {
            receive_data |= 0x01; // 如果是 1，就把最低位置 1
        }
        
        SCL_L(dev); // 收回时钟，让从机去准备下一个数据
        I2C_Delay();
    }

    // 2. 第 9 个时钟周期：主机决定是否还要继续读
    if (ack) SDA_L(dev); // 发送 ACK：我还要继续读，从机别挂断
    else     SDA_H(dev); // 发送 NACK：我读够了，从机你可以闭嘴了
    
    I2C_Delay();
    SCL_H(dev); // 敲响第 9 个时钟，把 ACK/NACK 发给从机
    I2C_Delay();
    SCL_L(dev); // 结束
    
    return receive_data;
}
