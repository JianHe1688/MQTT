/**
 * @file    dev_jdy31.c
 * @brief   设备驱动层 - JDY-31 业务实现
 */

#include "dev_jdy31.h"
#include <string.h>
#include <stdio.h>

#define JDY_RX_BUF_SIZE  256
static char              s_rx_buffer[JDY_RX_BUF_SIZE]; 
static uint16_t          s_rx_index = 0;
static bool              s_rx_completed = false;
static DEV_JDY31_State_e s_jdy_state = JDY_STATE_OFFLINE; 

/* ================= 1. 实体装配 ================= */
const DEV_JDY31_Device_t DEV_Bluetooth = {
    &BSP_UART_Wifi // 假设你拔掉了 ESP8266，把 JDY-31 插在了同一个串口上
};

/* ================= 2. 内部指令引擎 ================= */
static void JDY31_ClearBuffer(void) {
    memset(s_rx_buffer, 0, JDY_RX_BUF_SIZE);
    s_rx_index = 0;
    s_rx_completed = false;
}

static bool JDY31_SendCmdAndWait(const DEV_JDY31_Device_t* dev, const char* cmd, const char* expect, uint32_t timeout_ms)
{
    JDY31_ClearBuffer();
    BSP_UART_SendString(dev->uart_channel, cmd);
    
    uint32_t timer = 0;
    while (timer < timeout_ms) {
        if (s_rx_completed) {
            if (strstr(s_rx_buffer, expect) != NULL) return true;
            JDY31_ClearBuffer();
        }
        // delay_ms(1);
        timer++; 
    }
    return false;
}

/* ================= 3. 高级 API 实现 ================= */

bool DEV_JDY31_HardwareReset(const DEV_JDY31_Device_t* dev)
{
    if (dev == NULL) return false;
    s_jdy_state = JDY_STATE_OFFLINE;

    // JDY-31 只要没连手机，发 AT 就会回 OK
    if (!JDY31_SendCmdAndWait(dev, "AT\r\n", "OK", 1000)) {
        s_jdy_state = JDY_STATE_ERROR;
        return false; 
    }
    
    s_jdy_state = JDY_STATE_CMD_MODE; 
    return true;
}

/**
 * @brief 连接网络 (对蓝牙来说，是修改参数并等待手机来连)
 */
bool DEV_JDY31_ConnectNetwork(const DEV_JDY31_Device_t* dev, const char* name, const char* pin)
{
    if (s_jdy_state != JDY_STATE_CMD_MODE) return false;

    char at_cmd[64];
    
    // 设置蓝牙广播名称 (JDY-31 特性：指令与参数之间没有等号)
    sprintf(at_cmd, "AT+NAME%s\r\n", name);
    JDY31_SendCmdAndWait(dev, at_cmd, "OK", 1000);
    
    // 设置配对码
    sprintf(at_cmd, "AT+PIN%s\r\n", pin);
    JDY31_SendCmdAndWait(dev, at_cmd, "OK", 1000);
    
    // 重启使参数生效
    JDY31_SendCmdAndWait(dev, "AT+RESET\r\n", "READY", 2000);

    // 蓝牙复位后，进入被动等待连接状态！
    s_jdy_state = JDY_STATE_WAITING; 
    return true;
}

/**
 * @brief 开启 Socket (对蓝牙透传模块来说是个“空壳函数”)
 */
bool DEV_JDY31_OpenSocket(const DEV_JDY31_Device_t* dev, const char* ip, uint16_t port)
{
    // 因为 JDY-31 一旦被手机连接，立刻就变成透传通道，不需要建 TCP
    // 所以大老板调用这个接口时，我们只需要判断它是不是已经连上手机了
    if (s_jdy_state == JDY_STATE_DATA_MODE) {
        return true; 
    }
    return false;
}

/**
 * @brief 发送纯业务载荷
 */
bool DEV_JDY31_SendData(const DEV_JDY31_Device_t* dev, const uint8_t* payload, uint16_t len)
{
    // 如果手机还没连上，直接弹回拦截，防止底层向空气发数据！
    if (s_jdy_state != JDY_STATE_DATA_MODE) return false;
    
    // 蓝牙极其爽快，处于透传状态时，不需要发什么 AT+CIPSEND，也不用等 '>'
    // 直接往串口里灌数据就完事了！
    for (uint16_t i = 0; i < len; i++) {
        BSP_UART_SendByte(dev->uart_channel, payload[i]);
    }
    return true;
}

/* ================= 4. 底层交互锦囊 (纯软件捕捉连接状态！) ================= */

void DEV_JDY31_RxCallback(uint8_t rx_data)
{
    // 1. 如果当前处于透传状态 (手机已连接)
    if (s_jdy_state == JDY_STATE_DATA_MODE) 
    {
        // 监控手机是否主动断开连接。JDY-31 断开时会吐出一个 "DISCONNECT"
        // 这一步在工业级代码里，推荐使用单独的硬件 STATE 引脚触发中断来检测，效率更高。
        // 这里为了软件纯享版，做了简单的字符滑动窗口匹配：
        static char disc_check[11] = {0};
        memmove(disc_check, disc_check + 1, 9); 
        disc_check[9] = (char)rx_data;
        
        if (strstr(disc_check, "DISCONNECT") != NULL) {
            s_jdy_state = JDY_STATE_WAITING; // 降级为等待状态
            memset(disc_check, 0, 11);
            return;
        }

        // 把手机发来的正常数据抛给上层 (此处调用 RingBuffer_Push)
        // RingBuffer_Push(&bt_rx_fifo, rx_data);
        return;
    }

    // 2. 如果当前处于指令模式或等待模式
    if (!s_rx_completed && (s_rx_index < JDY_RX_BUF_SIZE - 1)) {
        s_rx_buffer[s_rx_index++] = rx_data;
        
        if (rx_data == '\n') {
            s_rx_buffer[s_rx_index] = '\0'; 
            s_rx_completed = true;          

            // 【灵魂捕捉】：一旦发现 "CONNECTED" 字眼，说明手机连上来了！
            // 状态机自动晋升为透传模式！
            if (strstr(s_rx_buffer, "CONNECTED") != NULL) {
                s_jdy_state = JDY_STATE_DATA_MODE;
                JDY31_ClearBuffer();
            }
        }
    }
}
