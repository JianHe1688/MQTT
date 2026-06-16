/**
 * @file    mqtt.h
 * @brief   工业级 MQTT 3.1.1 客户端协议栈核心头文件 
 * (零拷贝、无硬件耦合、多实例安全版)
 *
 * 【架构亮点】
 * 1. 极致解耦：不包含任何底层硬件头文件，纯粹的 C 语言实现。
 * 2. 零拷贝 (Zero-copy)：接收数据时直接传递指针偏移量，绝不滥用 malloc 或死磕数组拷贝。
 * 3. 极低 RAM 占用：淘汰庞大的字符数组，全面采用 const char* 常量指针管理三元组参数。
 * 4. 多实例安全 (Multi-Instance Safe)：状态机完全对象化，支持在同一个单片机上跑多个 MQTT 客户端互不干扰。
 */

#ifndef _MQTT__H
#define _MQTT__H

#include <stdint.h>
#include <stdbool.h>

/* ================== 1. 状态机定义 (The State Map) ================== */
/**
 * @brief MQTT 客户端的生命周期状态地图
 */
typedef enum {
    MQTT_STATE_DISCONNECTED = 0,  // 物理层断开
    MQTT_STATE_LINKED,            // 网卡已连上 TCP，具备发送 CONNECT 的资格
    MQTT_STATE_WAIT_CONNACK,      // 已发 CONNECT 报文，死等云端的 CONNACK
    MQTT_STATE_CONNECTED,         // 收到 CONNACK 且返回码为 0
    MQTT_STATE_READY,             // 完全就绪，可以 Publish/Subscribe
    MQTT_STATE_ERROR              // 致命错误，需要重连
} MQTT_State_e;

/* ================== 2. 协议查表字典 (Packet Types) ================== */
/**
 * @brief MQTT 3.1.1 规定的控制报文类型 (位于报文第 1 字节的高 4 位)
 */
typedef enum {
    MQTT_PKT_CONNECT     = 0x10,
    MQTT_PKT_CONNACK     = 0x20,
    MQTT_PKT_PUBLISH     = 0x30,
    MQTT_PKT_PUBACK      = 0x40,
    MQTT_PKT_SUBSCRIBE   = 0x82,
    MQTT_PKT_SUBACK      = 0x90,
    MQTT_PKT_PINGREQ     = 0xC0,
    MQTT_PKT_PINGRESP    = 0xD0,
    MQTT_PKT_DISCONNECT  = 0xE0
} MQTT_PacketType_e;

typedef enum { QoS0 = 0x00, QoS1 = 0x01, QoS2 = 0x02 } MQTT_Qos_e;

/* ================== 3. 接收端状态机字典 (RX State) ================== */
/**
 * @brief 接收端底层解析引擎的微观状态地图
 * @note  必须暴露在 .h 文件中，因为它们要被装进 MQTT_Client_t 结构体里作为私有财产。
 */
typedef enum {
    RX_STATE_FIXED_HEADER = 0, // 等待抓取第 1 个字节 (控制报文类型)
    RX_STATE_REM_LENGTH,       // 正在疯狂解码变长长度 (1~4字节)
    RX_STATE_READ_PAYLOAD,     // 长度已知，正在吸水(接收载荷)阶段
    RX_STATE_PROCESS           // 接收完毕，执行业务分发
} MQTT_RxState_e;


/* ================== 4. 接收档案袋 (Zero-Copy Payload) ================== */
/**
 * @brief  解析后的完整 MQTT 数据包 (临时抛给大老板去看的公文包)
 * @note   【神级优化】：这里面的 topic 和 payload 只是两个“放大镜(指针)”，
 * 直接指向底层大水池里对应的位置，实现了零拷贝。
 */
typedef struct {
    MQTT_PacketType_e 	packet_type;  // 报文类型
    uint8_t           	qos;          // 报文的 QoS 等级
    uint16_t         	msg_id;       // 报文 ID (QoS>0 时有用)
    
    const char* topic;        // 【警告】直接指向物理内存，没有 '\0' 结尾！
    uint16_t          	topic_len;    // 主题的实际长度
 
    const uint8_t* 		payload;      // 业务数据的起始指针 (直接指向底层水池)
    uint16_t          	payload_len;  // 业务数据的实际长度
} MQTT_ParsedPacket_t;


/* 提前声明客户端实体结构体 */
typedef struct MQTT_Client_t MQTT_Client_t;

/* ================== 5. 大老板业务锦囊 (Callbacks) ================== */
typedef void (*MQTT_Message_Handler)(MQTT_Client_t* client, const MQTT_ParsedPacket_t* packet); 
typedef void (*MQTT_Event_Handler)(MQTT_Client_t* client, MQTT_State_e new_state);              


/* ================== 6. 客户端实体对象 (The Digital Twin) ================== */
/**
 * @brief MQTT 核心大脑与上下文环境 (真正的对象实例)
 * @note  只要实例化它，你就拥有了一个完全独立的 MQTT 客户端。
 */
struct MQTT_Client_t
{
    /* --- 1. 核心状态与时钟 --- */
    MQTT_State_e  current_state;  
    uint32_t      last_tick;      

    /* --- 2. 发送水池与解耦发射器 --- */
    uint8_t* tx_buff;        // 指向外部实体数组的指针
    uint16_t      tx_buff_size;   // 防爆仓安全线
    uint16_t      tx_len;         // 当前需要发送的数据长度
    
    // 【终极解耦转接头】：大老板必须把真实的网卡发送函数塞进这个指针里。
    bool (*hw_send_data)(const uint8_t* payload, uint16_t len); 

    /* --- 3. 接收水池 --- */
    uint8_t* rx_buff;        
    uint16_t      rx_buff_size;   
    uint16_t      rx_len;         
    
    /* --- 4. 业务回调指针 --- */
    MQTT_Message_Handler on_message_cb; // 绑定的“来信处理”函数
    MQTT_Event_Handler   on_event_cb;   // 绑定的“状态管家”函数
    
    /* --- 5. 身份认证三元组 (极致 RAM 优化) --- */
    const char* ClientID;  
    const char* UserName;  
    const char* PassWord;  
    
    /* --- 6. 协议参数 --- */
    uint16_t      KeepAlive;      
    uint16_t      MessageID;      

    /* --- 7. RX 接收端引擎私有记忆 (完美多实例安全的核心) --- */
    // 【架构防线】：彻底消灭了 static 全局变量！
    // 即使两个客户端同时接收数据，也会各自在自己的私有内存里运算，绝不串线！
    MQTT_RxState_e rx_state;           // 当前这个对象解析到了哪一步
    uint8_t        rx_pkt_type_flag;   // 暂存的报文类型与标志位
    uint32_t       rx_rem_len;         // 正在计算的剩余长度
    uint32_t       rx_multiplier;      // Base-128 乘数
    uint32_t       rx_payload_idx;     // 往水池灌水的游标
};


/* ================== 7. 对外 API 声明 (Exported Functions) ================== */
void MQTT_Init(MQTT_Client_t* client, uint8_t* tx_buff, uint16_t tx_buff_size, uint8_t *rx_buff, uint16_t rx_buff_size);
bool MQTT_Connect(MQTT_Client_t* client, uint8_t clean_session);
bool MQTT_Publish(MQTT_Client_t* client, const char *topic, uint8_t* data, uint16_t data_len, MQTT_Qos_e qos, uint8_t retain);
bool MQTT_Subscribe(MQTT_Client_t* client, const char* topic, uint8_t qos);
bool MQTT_PingReq(MQTT_Client_t* client);

/* 接收端引擎核心驱动力 */
void MQTT_Parse_Byte(MQTT_Client_t* client, uint8_t byte);

#endif /* _MQTT__H */
