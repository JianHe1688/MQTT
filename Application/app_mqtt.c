/**
 * @file    app_mqtt.c
 * @brief   应用层 - MQTT 业务逻辑封装 (对接底层硬件与上层业务)
 */

#include "app_mqtt.h"
#include "mqtt.h"           // 引入 MQTT 协议栈
#include "dev_esp8266.h"    // 引入底层网卡驱动
#include "ringbuffer.h"     // 引入环形水池
#include <string.h>
#include <stdio.h>
#include "bsp_led.h" 
#include "dev_dht11.h"


extern const BSP_LED_Device_t BSP_LED_System;

/* ================= 1. 静态内存分配 (绝对安全) ================= */
#define MQTT_TX_BUFF_SIZE 1024
#define MQTT_RX_BUFF_SIZE 1024

static uint8_t s_mqtt_tx_pool[MQTT_TX_BUFF_SIZE];
static uint8_t s_mqtt_rx_pool[MQTT_RX_BUFF_SIZE];

static MQTT_Client_t s_my_client; // MQTT 客户端实体

// 声明外部的底层水池 (在 dev_esp8266.c 中定义的那个真正存数据的物理水池)
// 注意：如果你在 dev_esp8266.c 里给它加了 static，你需要去掉 static 才能在这里 extern！
// 或者在 dev_esp8266.c 里提供一个类似 DEV_ESP8266_ReadByte() 的接口。
extern RingBuffer_t s_esp_rb; 


/* ================= 2. 底层接口桥接 (Adapter) ================= */

/**
 * @brief  【转接头】：将纯粹的 MQTT 发送动作，桥接到 ESP8266 的透传发送函数上
 */
static bool App_HW_Send_Data(const uint8_t* payload, uint16_t len)
{
    // 调用 dev_esp8266 暴露的 API 发送数据
    return DEV_ESP8266_SendData(&DEV_WifiModule, payload, len);
}


/* ================= 3. 业务回调处理 (业务大老板) ================= */

/**
 * @brief  【业务路由】：处理云端下发的具体数据 (PUBLISH)
 */
static void App_On_MQTT_Message(MQTT_Client_t* client, const MQTT_ParsedPacket_t* packet)
{
    printf("\r\n--- 收到云端 MQTT 消息 ---\r\n");
    // 注意：网络报文里的字符串没有 '\0' 结尾，必须用 %.*s 配合长度来打印
    printf("Topic  : %.*s\r\n", packet->topic_len, packet->topic);
    printf("Payload: %.*s\r\n", packet->payload_len, packet->payload);
    
    // ---------------------------------------------------------
    // 业务逻辑判断区：根据收到的指令控制硬件
    // ---------------------------------------------------------
    
    // 假设订阅的主题长度为 22: "/device/bsp_led/System"
    if (packet->topic_len == 22 && strncmp(packet->topic, "/device/bsp_led/System", 22) == 0)
    {
        if (packet->payload_len == 2 && strncmp((const char*)packet->payload, "ON", 2) == 0) {
            BSP_LED_SetState(&BSP_LED_System,BSP_LED_ON);
			printf(">> 动作: 执行物理开灯\r\n");
			
        }
        else if (packet->payload_len == 3 && strncmp((const char*)packet->payload, "OFF", 3) == 0) {
            BSP_LED_SetState(&BSP_LED_System,BSP_LED_OFF);
			printf(">> 动作: 执行物理关灯\r\n");
        }
        else {
            printf(">> 警告: 无法识别的 Payload 指令\r\n");
        }
    }
    printf("--------------------------\r\n");
}

/**
 * @brief  【状态管家】：处理 MQTT 状态机的切换事件
 */
static void App_On_MQTT_Event(MQTT_Client_t* client, MQTT_State_e new_state)
{
    switch (new_state)
    {
        case MQTT_STATE_READY:
            printf("\r\n[MQTT Event] 连接云平台成功 (CONNACK = 0)!\r\n");
            
            // 一旦连接成功，立刻举手向服务器订阅业务主题！
            MQTT_Subscribe(client, "/device/bsp_led/System", QoS0);
            printf(">> 核心动作：已发起主题订阅 -> /device/bsp_led/System\r\n");
            break;
            
        case MQTT_STATE_ERROR:
            printf("\r\n[MQTT Event] 发生严重错误或被云端踢下线！\r\n");
            // 可以在这里触发重连机制
            break;
            
        default:
            break;
    }
}


/* ================= 4. 对外暴露的应用层 API ================= */

void APP_MQTT_Init(void)
{
    // 1. 初始化协议栈 (绑定内存)
    MQTT_Init(&s_my_client, s_mqtt_tx_pool, MQTT_TX_BUFF_SIZE, s_mqtt_rx_pool, MQTT_RX_BUFF_SIZE);
    
    // 2. 挂载转接头与业务锦囊
    s_my_client.hw_send_data  = App_HW_Send_Data;
    s_my_client.on_message_cb = App_On_MQTT_Message;
    s_my_client.on_event_cb   = App_On_MQTT_Event;
    
    // 3. 配置三元组与参数 (利用优化后的常量指针赋值，不占 RAM 数组空间)
    s_my_client.ClientID  = "QJC_Board_778899";
    s_my_client.UserName  = "admin";
    s_my_client.PassWord  = "123456";
    s_my_client.KeepAlive = 60;
    
    printf("\r\n[App_MQTT] 业务层初始化完成。\r\n");
}

void APP_MQTT_Task(void)
{
    static uint32_t s_business_timer = 0;
    uint8_t rx_byte;
	
	// ===================================================
    // 加上这 4 行！给单片机装上“心电图监视器”
    static uint32_t debug_timer = 0;
    if (debug_timer++ % 1000 == 0) { // 配合主循环的 5ms 延时，每隔约 5 秒打印一次
        printf(">> [X光透视] 当前 MQTT 状态: %d, 业务进度: %d\r\n", s_my_client.current_state, s_business_timer);
    }
    // ===================================================
	
	
// ---------------------------------------------------------
    // 阶段 1：网卡状态机推进 (连 WiFi -> 开 TCP -> 进透传)
    // ---------------------------------------------------------
    switch (DEV_ESP8266_GetState()) 
    {
        case ESP_STATE_CMD_MODE:
            printf("[App_MQTT] 1. 正在连接 WiFi...\r\n");
            // 注意：这里换成你真实的 WiFi 账号和密码
            if (DEV_ESP8266_ConnectNetwork(&DEV_WifiModule, "I2C", "SCL-SCL,SDA-SDA")) 
            {
                printf("[App_MQTT] 2. WiFi连接成功！正在打通 TCP 透传通道...\r\n");
                
                // 【关键修复】：连上 WiFi 后，立刻去连 MQTT 服务器的 TCP 端口！
                // 注意：把 "broker.emqx.io" 和 1883 换成你要连的真实服务器 IP 和端口！
                if (DEV_ESP8266_OpenSocket(&DEV_WifiModule, "broker.emqx.io", 1883)) {
                    printf("[App_MQTT] 3. TCP 透传通道打通！\r\n");
                } else {
                    printf("[App_MQTT] ? TCP 连接失败！\r\n");
                }
            }
            else 
            {
                printf("[App_MQTT] ? WiFi连接失败！\r\n");
            }
            break;
            
        case ESP_STATE_DATA_MODE:
            // 只要网卡进入了透传模式，且 MQTT 还是断开的，就立刻发起登录！
            if (s_my_client.current_state == MQTT_STATE_DISCONNECTED) {
                printf("[App_MQTT] 4. 网络链路完全通畅，发送 MQTT CONNECT 报文...\r\n");
                s_my_client.current_state = MQTT_STATE_LINKED; 
                MQTT_Connect(&s_my_client, 1);
            }
            break;
            
        case ESP_STATE_ERROR:
        case ESP_STATE_OFFLINE:
            // 【架构防线】：如果出错了或者掉线了，别干等，直接重启硬件从头再来！
            printf("[App_MQTT] ?? 检测到网络异常，正在硬重启网卡...\r\n");
            DEV_ESP8266_HardwareReset(&DEV_WifiModule);
            break;
            
        default:
            break;
    }

    // ---------------------------------------------------------
    // 阶段 2：非阻塞数据抽水机 (榨干底层接收到的每一个字节)
    // ---------------------------------------------------------
    // 前提：只有在透传模式下，收到的才是纯净的 MQTT 报文
    if (DEV_ESP8266_GetState() == ESP_STATE_DATA_MODE) 
    {
        // 只要水池里有数据，就一口气全抽出来喂给解析器
        while (RingBuffer_Pop(&s_esp_rb, &rx_byte)) 
        {
			// 加上这行窃听代码！把收到的所有网络字节赤裸裸地打印出来！
            printf("%02X ", rx_byte);
            MQTT_Parse_Byte(&s_my_client, rx_byte);

			//交给mqtt层解析--将环形缓冲区的数据处理后存储在自己的缓存区中,
			//并且使用指针指向rx_数据缓冲区的有效数据
			//之后在mqtt协议中,根据实例对象个人的工作目录中报文中的数据分包到事件还是数据类型的报文回调函数
			
        }
    }

    // ---------------------------------------------------------
    // 阶段 3：定时业务逻辑 (发布心跳与传感器数据)
    // ---------------------------------------------------------
    if (s_my_client.current_state == MQTT_STATE_READY) 
    {
        s_business_timer++;
        
        // 假设外部大循环调用频率约 1ms
        // 每隔约 10 秒发送一次 PINGREQ 心跳保活
        if (s_business_timer % 10000 == 0) {
            MQTT_PingReq(&s_my_client);
        }
        
// 每隔约 15 秒上报一次真实温湿度数据 (300 * 5ms)
        if (s_business_timer % 1000 == 0) {
            
            DEV_DHT11_Data_t dht_data; // 准备好档案袋
            
            // 呼叫设备层驱动干活
            if (DEV_DHT11_Read(&dht_data) == true) {
                char json_payload[128];
                
                // 把物理数据打包成 JSON 格式
                sprintf(json_payload, "{\"temperature\": %d.%d, \"humidity\": %d.%d}", 
                        dht_data.temp_int, dht_data.temp_dec, 
                        dht_data.humi_int, dht_data.humi_dec);
                
                // 专属通道：发送给你在 MQTTX 里订阅的专线主题
                MQTT_Publish(&s_my_client, "/qjc/sensor/data", (uint8_t*)json_payload, strlen(json_payload), QoS0, 0);
                
                printf("[App_MQTT] 真实业务数据上报完成: %s\r\n", json_payload);
            } else {
                printf("[App_MQTT] DHT11 传感器读取失败，请检查数据线是否接在 PB12！\r\n");
            }
        }
		
    }
}
