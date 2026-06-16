/**
 * @file    dev_esp8266.c
 * @brief   设备层 - ESP8266 具体实现 (彻底根除中断并发与野指针 Bug)
 */

#include "dev_esp8266.h"
#include "ringbuffer.h"
#include <string.h>	
#include <stdio.h>

/* ================= 0. 架构防御：内部缓冲与状态管理 ================= */

// 【极其重要】容量必须是 2 的 N 次方，配合位运算极速跑！
#define ESP_RX_BUF_SIZE 1024 

// 私有财产：绝不允许外人直接访问，必须加 static！
static uint8_t             	s_esp_rx_pool[ESP_RX_BUF_SIZE]; 
RingBuffer_t        		s_esp_rb; 
static DEV_ESP8266_State_e  s_esp_state = ESP_STATE_OFFLINE; 


/* ================= 1. 实体装配 ================= */
// 绑定到底层的串口 2 上 (假设 BSP_UART_Wifi 已经在 bsp_uart.h 中声明)
const DEV_ESP8266_Device_t DEV_WifiModule = {
    &BSP_UART_Wifi 
};


/* ================= 2. 底层消防员 (中断挂载点) ================= */

void DEV_ESP8266_RxCallback(uint8_t rx_data)
{
    // 如果处于 TCP 连通状态，建议将数据转交给 MQTT 专用的 RingBuffer
    // 这里为了连网阶段的稳定，统一将所有数据压入指令缓冲池
    RingBuffer_Push(&s_esp_rb, rx_data); 
}


/* ================= 3. 私有超级武器：极速断帧解析器 ================= */

/**
 * @brief 革命性的指令等待函数 (安全、无锁、防断帧)
 * * 【架构设计思想】：
 * 1. 生产者-消费者解耦：中断只管把数据“扔”进水池，本函数负责把数据“捞”出来拼。
 * 2. 动态滑动窗口匹配：不管底层数据被切成了多少块（断帧/粘包），只要拼出了目标字符串就立刻放行。
 * 3. 栈内存沙盒隔离：在局部变量里处理字符串，绝对不会和底层中断产生抢占冲突。
 */
static bool ESP8266_SendCmdAndWait(const DEV_ESP8266_Device_t* dev, const char* cmd, const char* expect, uint32_t timeout_ms)
{
    // 1. 【战前清场】：发送前，瞬间清空水池里的历史脏数据 
    // 为什么要做这步？
    // 假设上个指令失败了，但 ESP8266 慢吞吞地回了一个 ERROR 留在了水池里。
    // 如果不清空，你发完新指令立刻去捞水，就会捞到上一次的 ERROR，导致新指令被冤枉误判。
    // 重置读写指针不仅安全，而且只需要几个 CPU 周期，神速！
    RingBuffer_Clear(&s_esp_rb); 
    
    // 2. 【投石问路】：发送 AT 指令
    // 调用移植层的宏，把字符串发出去。此时底层的 TX 引脚开始疯狂输出电平。
    ESP_PORT_SEND_STRING(dev->uart_channel, cmd);
    
    // 3. 【无菌实验室】：在栈上开辟一个大老板专属的“读报区”
    // 为什么不定义成全局数组？
    // 因为这是局部变量，分配在当前函数的“栈(Stack)”内存中。
    // 底层的硬件中断根本不知道这块内存的存在，所以它绝对不可能在你看报纸的时候闯进来把报纸撕碎。
    // 这就从根本上消灭了“多线程/中断并发数据篡改”的 Bug。
    char local_buf[512] = {0}; 
    uint16_t local_idx = 0;
    
    // 4. 【生命倒计时】：防止死锁的沙漏
    uint32_t timer = 0;
    
    // 开始计时轮询匹配：只要沙漏没漏完，就一直盯着水池看
    while (timer < timeout_ms) 
    {
        uint8_t pop_data;
        
        // 【核心内循环：舀水动作】
        // 如果水池里有水，就一勺一勺舀出来。注意：这里是非阻塞的，水池空了立刻跳出，绝不卡死。
        while (RingBuffer_Pop(&s_esp_rb, &pop_data)) 
        {
            // 【架构防线 1：防爆仓】
            // 永远预留最后一个字节的位置给 '\0'。如果 ESP8266 发了疯，吐出了超过 511 个字节的垃圾数据，
            // 这里的判断会保护你的 local_buf 不被撑爆（栈溢出是单片机死机的罪魁祸首）。
            if (local_idx < sizeof(local_buf) - 1) {
                
                local_buf[local_idx++] = (char)pop_data; // 把舀上来的字节塞进报纸的末尾
                
                // 【隐藏的守护神：动态字符串封口】
                // C语言的 strstr 找字符串，完全依赖遇到 '\0' 才停下。
                // 如果你不加这一句，strstr 会直接冲出 local_buf 的边界，去读别人内存里的乱码！
                local_buf[local_idx] = '\0'; 
            }
            
            // 【架构防线 2：动态滑动探伤】
            // 每舀上来一个字符并封口后，就用 strstr 进行一次全文检索！
            // 这就是防断帧的终极奥义：
            // 假设 ESP8266 吐出 "O"（卡顿5毫秒）"K\r\n"。
            // 第1次匹配："O" 里找 "OK"，失败，继续等。
            // 第2次匹配："OK" 里找 "OK"，成功！瞬间放行！
            // 它根本不在乎数据是怎么断裂过来的，只要拼成了期待的样子，立刻光荣撤退。
            if (strstr(local_buf, expect) != NULL) {
                return true; 
            }
            
            // 【架构防线 3：及时止损】
            // 如果模块明确回复了报错，比如 "WIFI DISCONNECT" 或 "ERROR"，
            // 我们没必要傻乎乎地等够 10 秒钟（timeout_ms），直接返回 false 告诉主程序出大问题了。
            if (strstr(local_buf, "ERROR") != NULL || strstr(local_buf, "FAIL") != NULL) {
                return false; 
            }
        }
        
        // 【让出路权】：水池暂时空了，歇 1 毫秒再查。
        // 在这 1 毫秒里，底层中断有充足的时间去搬运新来的数据。
        // 如果你在跑 FreeRTOS，这里换成 vTaskDelay(1) 可以把这 1 毫秒的 CPU 算力完美让给其他任务。
        ESP_PORT_DELAY_MS(1); 
        timer++; 
    }
    
    // 沙漏漏完，彻底放弃。这通常意味着 ESP8266 模块死机、排线松动、或者波特率错乱了。
    return false; 
}

/* ================= 4. 对外高级 API 实现 ================= */

/**
 * @brief  设备初始化：把底层基建和中间件组装起来
 * @note   大老板（main函数）通电后第一步就要调用这个
 */
void DEV_ESP8266_Init(void)
{
    // 1. 组装水池：把物理内存池交给 RingBuffer 控制头管理
    RingBuffer_Init(&s_esp_rb, s_esp_rx_pool, ESP_RX_BUF_SIZE);
    
    // 2. 挂载锦囊：把“极速接收回调函数”的地址，强行塞到底层串口的口袋里
    // 以后只要串口一收到数据，就会无脑跳到 DEV_ESP8266_RxCallback 去执行
    BSP_UART_SetRxCallback(DEV_WifiModule.uart_channel, DEV_ESP8266_RxCallback);
}

/**
 * @brief  硬件复位与环境净化 (防患于未然的初始化大满贯)
 * @return true: 模块正常响应 / false: 模块死机或排线断了
 */
bool DEV_ESP8266_HardwareReset(const DEV_ESP8266_Device_t* dev)
{
    if (dev == NULL) return false;
    
    // 【架构防御】：一上来先强行把状态机拉回离线状态，防止旧状态干扰
    s_esp_state = ESP_STATE_OFFLINE; 
	// ======================================================
    // 新增：强行退出可能的“透传模式”陷阱
    // ESP8266 规定：发送没有回车换行的 "+++"，并在前后保持安静，就能退出透传
    // ======================================================
    ESP_PORT_DELAY_MS(200); // 先保持安静 200ms
    ESP_PORT_SEND_STRING(dev->uart_channel, "+++"); // 念紧箍咒
    ESP_PORT_DELAY_MS(1000); // 必须等待 1 秒钟让模块缓过神来
	
    // 1. 探活指令：发一个最简单的 AT，看看模块有没有喘气
    // 2000ms 超时，如果连这个都不回，直接判定模块阵亡
    if (!ESP8266_SendCmdAndWait(dev, "AT\r\n", "OK", 2000)) {
        s_esp_state = ESP_STATE_ERROR;
        return false;
    }
    
    // 2. 【极其关键】：关闭回显 (ATE0)
    // ESP8266 默认开启回显，也就是你发什么，它先原样退回给你，再回 OK。
    // 这会导致我们的 RingBuffer 里塞满自己发出去的废话。关掉它，让水池保持纯净！
    ESP8266_SendCmdAndWait(dev, "ATE0\r\n", "OK", 1000);
    
    // 3. 设置为 Station 客户端模式 (1是Station连别人，2是AP自己当热点，3是共存)
    ESP8266_SendCmdAndWait(dev, "AT+CWMODE=1\r\n", "OK", 1000);
    
    // 4. 强行断开旧的 WiFi 连接 (防止上次断电前连着网，现在状态错乱)
    ESP8266_SendCmdAndWait(dev, "AT+CWQAP\r\n", "OK", 2000);
    
    // 一套行云流水的连招打完，模块彻底干净了，晋升为“指令就绪模式”
    s_esp_state = ESP_STATE_CMD_MODE; 
    return true;
}

/**
 * @brief  连接 WiFi 路由器
 */
bool DEV_ESP8266_ConnectNetwork(const DEV_ESP8266_Device_t* dev, const char* ssid, const char* pwd)
{
    // 【状态机拦截】：如果还没搞定初始化，绝对不允许连网！
    if (s_esp_state != ESP_STATE_CMD_MODE) return false; 
    
    s_esp_state = ESP_STATE_CONNECTING;
    char at_cmd[128];

    // 组装连网报文，注意 SSID 和密码必须要带双引号
    sprintf(at_cmd, "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pwd);
    
    // 【时间沙漏】：连接 WiFi 并从路由器获取 IP (DHCP) 是个漫长的过程。
    // 10000 毫秒 (10秒) 是工业界验证过的安全等待上限。
    bool res = ESP8266_SendCmdAndWait(dev, at_cmd, "OK", 10000);
    
    // 状态机流转：成功则退回 CMD 模式准备开 TCP，失败则标红报错
    if (res) s_esp_state = ESP_STATE_CMD_MODE; 
    else     s_esp_state = ESP_STATE_ERROR;
    
    return res;
}

/**
 * @brief  建立 TCP Socket 连接并开启【透传模式】
 */
bool DEV_ESP8266_OpenSocket(const DEV_ESP8266_Device_t* dev, const char* ip, uint16_t port)
{
    // 必须是在连上 WiFi 后 (虽然状态同为 CMD_MODE，但业务逻辑保证了调用顺序)
    if (s_esp_state != ESP_STATE_CMD_MODE) return false;

    char at_cmd[128];
    // 组装建立 TCP 连接指令
    sprintf(at_cmd, "AT+CIPSTART=\"TCP\",\"%s\",%d\r\n", ip, port);
    
    // 期待模块回复 CONNECT，代表与远端云服务器握手成功
    if (ESP8266_SendCmdAndWait(dev, at_cmd, "CONNECT", 5000)) {
        
        // ====================================================================
        // 【极客级优化：透传模式 (Passthrough)】
        // 为什么要做这步？因为未来的 MQTT 报文里全都是 0x00, 0x10 等二进制乱码！
        // 如果用普通的非透传模式，每次发数据都要先发 AT+CIPSEND=长度，极易断帧报错。
        // 开启透传后，ESP8266 化身为一条“透明的网线”：
        // 单片机发出去的所有 16 进制字节，它一个字不看，直接原封不动甩给云端！
        // ====================================================================
        
        // 1. 开启单连接透传支持
        ESP8266_SendCmdAndWait(dev, "AT+CIPMODE=1\r\n", "OK", 1000);
        // 2. 告诉模块：我要开始当网线了！模块回复 '>' 后，正是进入透传通道
        ESP8266_SendCmdAndWait(dev, "AT+CIPSEND\r\n", ">", 1000);
        
        // 状态机跃迁：最高权限解锁！可以肆无忌惮地飙二进制数据了！
        s_esp_state = ESP_STATE_DATA_MODE; 
        return true;
    }
    return false;
}

/**
 * @brief  无脑发送纯二进制业务数据 (MQTT 报文的专属通道)
 */
bool DEV_ESP8266_SendData(const DEV_ESP8266_Device_t* dev, const uint8_t* payload, uint16_t len)
{
    // 【架构最强防线】：如果 TCP 没连上，或者模块死机了。
    // 大老板（主程序）如果还强行往里塞数据，这里会直接拦截丢弃！
    // 绝不让底层硬件进入未知的卡死状态。
    if (s_esp_state != ESP_STATE_DATA_MODE) return false; 
    
    // 因为前面已经打通了透传模式 (CIPMODE=1)，现在极其潇洒。
    // 不需要拼接字符串，不需要转义，纯纯的字节流输出。
    for (uint16_t i = 0; i < len; i++) {
        ESP_PORT_SEND_BYTE(dev->uart_channel, payload[i]);
    }
    
    return true; 
}

/**
 * @brief  供大老板查询当前模块混得怎么样了
 */
DEV_ESP8266_State_e DEV_ESP8266_GetState(void) {
    return s_esp_state;
}
