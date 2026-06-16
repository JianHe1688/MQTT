#include "esp8266.h"
#include "bsp_uart.h" // 依赖底层硬件接口发数据
#include <stdio.h>

extern void Delay_ms(uint16_t nms);

/**
 * @brief 让 ESP8266 进入 TCP 透传模式
 */
void ESP8266_Enter_Passthrough(void)
{
    printf("\r\n>> 开始配置 ESP8266 硬件模块...\r\n");

    // 注意这里全部变成了调用 BSP_UART2_SendString
    BSP_UART2_SendString("+++");
    Delay_ms(1000); 

    printf(">> 发送: AT (探测模块是否存活)\r\n");
    BSP_UART2_SendString("AT\r\n");
    Delay_ms(1000);

    printf(">> 发送: AT+CWMODE=1\r\n");
    BSP_UART2_SendString("AT+CWMODE=1\r\n");
    Delay_ms(1000); 

    printf(">> 发送: 正在连接 WiFi...\r\n");
    BSP_UART2_SendString("AT+CWJAP=\"I2C\",\"SCL-SCL,SDA-SDA\"\r\n");
    Delay_ms(1000); Delay_ms(1000); Delay_ms(1000); Delay_ms(1000); 
    Delay_ms(1000); Delay_ms(1000); Delay_ms(1000); Delay_ms(1000); 

    printf(">> 发送: AT+CIPMUX=0\r\n");
    BSP_UART2_SendString("AT+CIPMUX=0\r\n");
    Delay_ms(1000);

    printf(">> 发送: AT+CIPMODE=1\r\n");
    BSP_UART2_SendString("AT+CIPMODE=1\r\n");
    Delay_ms(1000);

    printf(">> 发送: 建立 TCP 连接 (broker.emqx.io)...\r\n");
    BSP_UART2_SendString("AT+CIPSTART=\"TCP\",\"broker.emqx.io\",1883\r\n");
    Delay_ms(1000); 

    printf(">> 发送: AT+CIPSEND (开启数据直通车)\r\n");
    BSP_UART2_SendString("AT+CIPSEND\r\n");
    Delay_ms(1000);
    
    printf(">> 恭喜！ESP8266 已进入透传模式，可以启动 MQTT 协议了！\r\n");
}
