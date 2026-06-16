/**
 * @file    bsp_uart.c
 * @brief   板级支持包 - UART 驱动实现
 */
#include "bsp_uart.h"  // 引入自己的头文件，核对契约
#include "stddef.h"
#include "stdio.h"
//4.debug用
/* ================= 0. 底层断言防线 ================= */
#ifdef DEBUG // 如果现在是处于代码调试阶段
    // 定义自爆按钮：如果 expr 表达式为假，就立刻跳转去执行 assert_failed 报错，并记录文件名和行号
    #define BSP_ASSERT(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__,__LINE__))    
    // 声明外部的死机报错函数，等主程序去实现它
    extern void assert_failed(uint8_t* file ,uint32_t line);
#else // 如果现在是代码量产交付阶段
    // 拆除自爆按钮：把断言等价于“什么都不做”，不占用一丁点 CPU 和 Flash 空间
    #define BSP_ASSERT(expr) ((void)0)
#endif
	
//5.实例化前宏定义硬件方便移植和替换
	/* ================= 1. 魔法数字杀手 (Hardware Macros) ================= */
// 把所有干巴巴的硬件参数，变成有意义的内部机密名字。未来换引脚，只改这里！
// [串口 1 - 调试终端 - 纯硬件参数]
#define UART_DEB_USART              USART1                  // 串口一的基地址
#define UART_DEB_UART_CLK           RCC_APB2Periph_USART1   // 串口一的时钟线 (在 APB2 高速总线上)
#define UART_DEB_TX_PORT            GPIOA                   // TX 引脚在 A 端口
#define UART_DEB_TX_PIN             GPIO_Pin_9              // TX 是第 9 号脚
#define UART_DEB_RX_PORT            GPIOA                   // RX 引脚在 A 端口
#define UART_DEB_RX_PIN             GPIO_Pin_10             // RX 是第 10 号脚
#define UART_DEB_GPIO_CLK           RCC_APB2Periph_GPIOA    // A 端口的时钟
#define UART_DEB_IRQ                USART1_IRQn             // 串口一对应的中断通道编号

// [串口 2 - WiFi/业务终端 - 纯硬件参数]
#define UART_WIFI_USART             USART2                  // 串口二的基地址
#define UART_WIFI_UART_CLK          RCC_APB1Periph_USART2   // 串口二的时钟线 (注意！它在 APB1 低速总线上)
#define UART_WIFI_TX_PORT           GPIOA                   // TX 端口
#define UART_WIFI_RX_PORT           GPIOA                   // RX 端口
#define UART_WIFI_TX_PIN            GPIO_Pin_2              // TX 引脚
#define UART_WIFI_RX_PIN            GPIO_Pin_3              // RX 引脚
#define UART_WIFI_GPIO_CLK          RCC_APB2Periph_GPIOA    // A 端口时钟
#define UART_WIFI_IRQ               USART2_IRQn             // 串口二中断编号

//6.使用const实例化参数--防止误改
/* ================= 2. 实体实例化 ================= */
// 照着设计图纸，把上面的宏填进去，造出真实的物理分身！(加上 const 锁死到只读区，防止运行中被意外篡改)
const BSP_UART_Device_t BSP_UART_Debug={
    UART_DEB_USART,     // 填入基地址
    UART_DEB_UART_CLK,  // 填入串口时钟
    UART_DEB_TX_PORT,   // 填入 TX 端口
    UART_DEB_TX_PIN,    // 填入 TX 引脚
    UART_DEB_RX_PORT,   // 填入 RX 端口
    UART_DEB_RX_PIN,    // 填入 RX 引脚
    UART_DEB_GPIO_CLK,  // 填入 GPIO 时钟
    UART_DEB_IRQ        // 填入中断号
};

const BSP_UART_Device_t BSP_UART_Wifi={
    UART_WIFI_USART,    // 同理，装配 WiFi 串口分身
    UART_WIFI_UART_CLK,
    UART_WIFI_TX_PORT,
    UART_WIFI_TX_PIN,
    UART_WIFI_RX_PORT,
    UART_WIFI_RX_PIN,
    UART_WIFI_GPIO_CLK,
    UART_WIFI_IRQ
};

//9.实现函数--根据实例的参数和需要动态改变的参数配置硬件的寄存器

/* ================= 4. 对外 API 动作实现 ================= */

/**
 * @brief 核心装配车间：扩展版初始化
 * 机器手臂（这段代码）根据传入的图纸(dev)和参数，一丝不苟地配置硬件寄存器
 */
void BSP_UART_InitEx(const BSP_UART_Device_t* dev, uint32_t baudrate, uint16_t word_length, uint16_t parity, uint16_t stop_bits)
{
    BSP_ASSERT(dev != NULL); // 门卫防线：如果大老板传了个空对象进来，立刻拦截报错
    
    // 声明标准库需要的三个临时结构体：用于配引脚、配串口、配中断
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    
    // 1. 开启时钟。先开 GPIO 的时钟和复用功能(AFIO)时钟
    RCC_APB2PeriphClockCmd(dev->gpio_clk | RCC_APB2Periph_AFIO, ENABLE);
    // 判断图纸：如果是串口 1，要去开启 APB2 上的时钟
    if(dev->uart == USART1) RCC_APB2PeriphClockCmd(dev->uart_clk, ENABLE);
    // 如果不是串口 1，说明是挂载在 APB1 上的其他串口，开启 APB1 上的时钟
    else RCC_APB1PeriphClockCmd(dev->uart_clk, ENABLE);
    
    // 2. 配置 TX 发送引脚
    GPIO_InitStructure.GPIO_Pin = dev->tx_pin;             // 从图纸读取 TX 引脚号
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;        // 串口发送脚必须配置为：复用推挽输出
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;      // 引脚翻转速度设为最快 50M
    GPIO_Init(dev->tx_port, &GPIO_InitStructure);          // 正式写入 GPIO 硬件寄存器
    
    // 3. 配置 RX 接收引脚
    GPIO_InitStructure.GPIO_Pin = dev->rx_pin;             // 从图纸读取 RX 引脚号
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;  // 串口接收脚通常配置为：浮空输入
    GPIO_Init(dev->rx_port, &GPIO_InitStructure);          // 正式写入 GPIO 硬件寄存器
    
    // 4. 配置 UART 串口核心参数
    USART_InitStructure.USART_BaudRate = baudrate;         // 装入大老板传来的波特率
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx; // 同时开启接收和发送功能
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; // 不使用 RTS/CTS 硬件流控
    USART_InitStructure.USART_Parity = parity;             // 装入大老板传来的奇偶校验位设定
    USART_InitStructure.USART_WordLength = word_length;    // 装入大老板传来的数据位长度设定
    USART_InitStructure.USART_StopBits = stop_bits;        // 装入大老板传来的停止位设定
    USART_Init(dev->uart, &USART_InitStructure);           // 正式写入 USART 硬件寄存器
    
    // 5. 配置 NVIC 嵌套向量中断控制器 (让 CPU 知道有数据来时要打断主程序)
    NVIC_InitStructure.NVIC_IRQChannel = dev->irq_n;       // 从图纸读取这根总线对应的中断通道
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1; // 抢占优先级设为 1 (越小越优先)
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;        // 响应优先级设为 0
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;           // 开启该中断通道
    NVIC_Init(&NVIC_InitStructure);                        // 写入 NVIC 寄存器
    
    // 6. 使能中断和总线
    USART_ITConfig(dev->uart, USART_IT_RXNE, ENABLE);      // 告诉串口：只要收到一字节数据(RXNE)，就立刻触发上面配置的中断
    USART_Cmd(dev->uart, ENABLE);                          // 合上这台串口机器的总闸，开始运转！
}

/**
 * @brief 极简版初始化：本质上是个“二传手”
 * 为了让大老板调用起来轻松，它帮大老板填好了绝大多数日常模块都用的 8-N-1 死参数
 */
void BSP_UART_Init(const BSP_UART_Device_t* dev, uint32_t baudrate)
{
    // 什么都不配，直接去调用上面的“车间核心”，强行塞入 8位数据、无校验、1位停止位
    BSP_UART_InitEx(dev, baudrate, USART_WordLength_8b, USART_Parity_No, USART_StopBits_1);
}

//10.实现函数--提供该外设的常见接口--发送单字节

/**
 * @brief 发送单字节：把数据塞给硬件
 */
bool BSP_UART_SendByte(const BSP_UART_Device_t* dev, uint8_t data)
{
    BSP_ASSERT(dev != NULL);      // 门卫防线
    uint32_t timeout = 0xFFFF;    // 给一个倒计时寿命（大概几万次循环的时间）
    
    dev->uart->DR = data;         // 将这 1 个字节直接扔进硬件的数据寄存器 (DR)
    
    // CPU 陷入死循环，不断查询状态寄存器(SR)的 TXE 位(发送为空标志)
    // 只要还是 RESET (为0，代表还没发完)，就一直在这里绕圈圈
    while((dev->uart->SR & USART_FLAG_TXE) == RESET)
    {
        timeout--;                // 每绕一圈，寿命减一
        if(timeout == 0)          // 如果寿命扣光了还没发完
        {
            return false;         // 报告大老板：等太久了，硬件死锁了，我不干了！
        }
    }
    return true;                  // 循环正常结束，发送成功
}

//12.实现函数--提供该外设的常见接口--发送字符串

/**
 * @brief 发送字符串：像连珠炮一样发送
 */
bool BSP_UART_SendString(const BSP_UART_Device_t* dev, const char* str)
{
    BSP_ASSERT(dev != NULL);
    // 只要当前指向的字符不是字符串结尾的 '\0' (空字符)
    while(*str != '\0')
    {
        // 借助上面的 SendByte 函数发一个字节。如果 SendByte 汇报失败了...
        if(BSP_UART_SendByte(dev, (uint8_t)*str) == false)
        {
            return false; // ...就立刻触发连锁反应，连带汇报整个字符串发送失败！
        }
        str++; // 指针往后挪一格，准备发下一个字符
    }
    return true; // 循环结束，全部字符安全送达
}


//13.根据函数指针图纸静态实例化锦囊--因为这个锦囊只在该文件使用,用来接收上层提供的函数指针作为锦囊,只要把数据放入到锦囊中就行
/* ================= 3. 内部私有变量 (持有的锦囊) ================= */
// static 代表这两个变量被“软禁”在这个 .c 文件里，别的外人绝对不能直接访问它们,初始化为空，等待大老板把调试串口的锦囊传进来

static BSP_UART_RXCallback_t g_rx_cb_debug  = NULL; // 初始化为空，等待大老板把调试串口的锦囊传进来
static BSP_UART_RXCallback_t g_rx_cb_wifi   = NULL; // 初始化为空，等待大老板把 WiFi 串口的锦囊传进来
//14.实现函数--将上层的提供的锦囊内容放到锦囊中
/**
 * @brief 挂载锦囊：把大老板的意图存到底层内部
 */
void BSP_UART_SetRxCallback(const BSP_UART_Device_t* dev, BSP_UART_RXCallback_t cb)
{
    BSP_ASSERT(dev != NULL);
    // 看一下大老板想把锦囊挂在哪台机器上。是串口 1 的对象，就存进 1 的抽屉；是 2 就存进 2 的抽屉。
    if(dev->uart == USART1)      g_rx_cb_debug = cb;
    else if(dev->uart == USART2) g_rx_cb_wifi = cb;
}

//15.实现函数--拆开锦囊获得数据存放的地址,将接收到的数据放入到锦囊中的地址中

/**
 * @brief 串口 1 中断响应函数：(这个名字在汇编启动文件里焊死了，发生中断 CPU 强制跳转到这里)
 */
void USART1_IRQHandler(void)
{
    // 如果真的是因为“接收到了数据(RXNE)”才触发的这个中断
    if(USART_GetITStatus(USART1, USART_IT_RXNE) != RESET) {
        uint8_t rx_data = USART1->DR; // 第一时间从数据寄存器抢救出这个字节
        
        // 如果刚才大老板给串口 1 留过锦囊 (指针不是空的)
        if (g_rx_cb_debug != NULL) {
            g_rx_cb_debug(rx_data);   // 拆开锦囊！把抢救出来的数据通过函数指针扔回给大老板！
        }
        USART_ClearITPendingBit(USART1, USART_IT_RXNE); // 擦屁股：清除接收中断标志位，准备迎接下一个数据
    }
}

/**
 * @brief 串口 2 中断响应函数：同上，纯粹的数据搬运工
 */
void USART2_IRQHandler(void)
{
    if(USART_GetITStatus(USART2, USART_IT_RXNE) != RESET) {
        uint8_t rx_data = USART2->DR;
        
        // 看到这里的妙处了吗？底层不知道上层在跑 MQTT，它只管无脑把数据通过这个指针砸上去
        if (g_rx_cb_wifi != NULL) {
            g_rx_cb_wifi(rx_data); 
        }
        USART_ClearITPendingBit(USART2, USART_IT_RXNE);
    }
}


/**
 * @brief C 语言魔法重定向：重写这个系统级函数后，所有 printf 都会通过底层串口 1 发出去
 */
int fputc(int ch, FILE *f)
{
    BSP_UART_SendByte(&BSP_UART_Debug, (uint8_t)ch); // 调用我们的防死机底层发字节
    return ch;
}
