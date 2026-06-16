#ifndef __BSP_UART_H // 如果没有定义过这个宏（防止头文件被重复包含报错）
#define __BSP_UART_H // 那就定义它，并开始解析下面的内容

#include "stm32f10x.h" // 引入 STM32 官方的寄存器映射和库函数头文件
#include <stdbool.h>   // 引入 C 语言标准布尔库，提供 true 和 false 的支持
//0.里面没有太多的数字参数不需要使用enum
//1.需要用到回调函数--数据什么时候来,由谁处理不知道--异步
// 【锦囊设计】定义一个函数指针类型。意思是：只要你写一个“接收一个 uint8_t 参数且没有返回值”的函数，你就可以把它当作锦囊传给底层。
typedef void (*BSP_UART_RXCallback_t)(uint8_t data); 
//2.有多个串口--使用图纸可多实例化,配置不同的引脚物理属性
// 【图纸设计】定义串口硬件所需的“绝对物理属性”
typedef struct 
{
    USART_TypeDef* 		uart;       // 串口寄存器基地址 (例如 USART1)
    uint32_t            uart_clk;   // 串口外设所在总线的时钟 (例如 RCC_APB2Periph_USART1)
    GPIO_TypeDef* 		tx_port;    // 发送(TX)引脚所在的端口 (例如 GPIOA)
    uint16_t            tx_pin;     // 发送(TX)引脚的编号 (例如 GPIO_Pin_9)
    GPIO_TypeDef* 		rx_port;    // 接收(RX)引脚所在的端口 (例如 GPIOA)
    uint16_t            rx_pin;     // 接收(RX)引脚的编号 (例如 GPIO_Pin_10)
    uint32_t            gpio_clk;   // 这两个引脚所在端口的时钟 (例如 RCC_APB2Periph_GPIOA)
    IRQn_Type           irq_n;      // 这个串口对应的中断通道号 (例如 USART1_IRQn)
} BSP_UART_Device_t; // 给这个结构体起个标准名字，代表“串口设备类”
//3.状态码枚举--uart协议不复杂--直接用bool就行,没有太多的状态,只是发与接收--只有发可能是失败,没有串行的状态转化,不需要用状态机

//7.声明外部常量实例--给调度者提供实例
// 【暴露实体】向外部声明：底层车间已经组装好了这两个实体，大老板你可以直接拿去用！
extern const    BSP_UART_Device_t BSP_UART_Debug; // 声明：用于调试打印的串口对象
extern const    BSP_UART_Device_t BSP_UART_Wifi;  // 声明：用于连接 WiFi 模块的串口对象


//8.根据实例的参数和需要动态改变的参数配置硬件的寄存器
// 【API 声明】向外部暴露的动作接口（遥控器上的按钮）
// 扩展版初始化：需要大老板传入波特率、数据位、校验位等所有详细参数
void BSP_UART_InitEx(const BSP_UART_Device_t* dev, uint32_t baudrate, uint16_t word_length, uint16_t parity, uint16_t stop_bits);

// 极简版初始化：大老板只管传个波特率，其他的底层默认搞定
void BSP_UART_Init(const BSP_UART_Device_t* dev, uint32_t baudrate);


//9.提供该外设的常见接口--发送单字节
bool BSP_UART_SendByte(const BSP_UART_Device_t* dev, uint8_t data);

//11.提供该外设的常见接口--发送字符串
// 发送动作：发一串字符，返回是否全部成功
bool BSP_UART_SendString(const BSP_UART_Device_t* dev, const char* str);
void BSP_UART_SetRxCallback(const BSP_UART_Device_t* dev, BSP_UART_RXCallback_t cb);
//15.提供该外设的常见接口--将上层的提供的锦囊内容放到锦囊中

#endif // 结束头文件的防重复包含

/*个人理解
	这个提供了一个目录(结构体)--内存中有,其他都没有--函数不算
	就是配置一下硬件,提供了一下操控硬件的API
	作用就是可以实例化多个外设--有多个结构体目录
	有发送的函数--同步使用--主动调用
	有通过中断服务函数将数据放到回调函数中处理--一般放入缓冲区中
	
*/
