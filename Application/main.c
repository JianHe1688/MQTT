#include "stm32f10x.h"
#include "delay.h"
#include "bsp_uart.h"
#include "dev_esp8266.h"
#include "app_mqtt.h"
#include "stdio.h"
#include "bsp_led.h"
#include "dev_dht11.h"
int main(void)
{
	//1.用到了中断设置一下优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	
	
	//2.初始化系统延时服务
	Delay_Init();
	
	
	//3.BSP层的初始化--在bsp_uart中已经实例了
	BSP_UART_Init(&BSP_UART_Debug,115200);
	BSP_UART_Init(&BSP_UART_Wifi,115200);
	BSP_LED_InitAll();

	
	
	//4.设备层初始化
	DEV_ESP8266_Init();
	DEV_DHT11_Init();
	// ========================================================
    //  加上这几行！唤醒 ESP8266，让状态机流转到 CMD_MODE！
    // ========================================================
    printf("\r\n[系统] 正在唤醒 ESP8266 网卡...\r\n");
    if (DEV_ESP8266_HardwareReset(&DEV_WifiModule)) {
        printf("[系统] ESP8266 硬件复位成功，指令通道已就绪！\r\n");
    } else {
        printf("[致命错误] ESP8266 毫无反应！请检查接线或波特率！\r\n");
        while(1); // 如果网卡彻底死了，系统就停在这里报错
    }
	//5.设备应用层初始化
	APP_MQTT_Init();
	while(1)
	{
		//6.调度任务
		APP_MQTT_Task();
		
		Delay_ms(5);
	
	}



}
