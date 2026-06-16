/**
 * @file    mqtt.c
 * @brief   工业级 MQTT 3.1.1 客户端协议栈 (极致算力优化 + 零拷贝解析 + 多实例安全)
 */

#include "mqtt.h"        // 引入协议栈核心大脑的头文件
#include "byte_utils.h"  // 引入十六进制底层字节拼接工具
#include <stdio.h>       // 引入标准输入输出库（如果需要 printf 调试）
#include <string.h>      // 引入字符串处理库（用于 strlen, memset, memcpy）

// 消除魔法数字：MQTT 3.1.1 的 CONNECT 报文有一个长度雷打不动的“可变报头”。
// 它由以下几部分组成：协议名长度2字节 + "MQTT"4字节 + 协议级别1字节 + 标志位1字节 + KeepAlive2字节 = 10字节。
#define MQTT_CONNECT_VAR_HEADER_LEN 10 


/* ============================================================================== *
 * 【发送端引擎 (TX Engine)】                                                     *
 * ============================================================================== */

/**
 * @brief 拓荒者：初始化物理分身与状态
 * @note  这是大老板(app)实例化一个客户端后必须调用的第一个函数。
 */
void MQTT_Init(MQTT_Client_t* client, uint8_t* tx_buff, uint16_t tx_buff_size, uint8_t *rx_buff, uint16_t rx_buff_size)
{
    // 1. 抹除前世遗留的所有脏数据，把整个结构体的内存全部填 0，防止野指针。
    memset(client, 0, sizeof(MQTT_Client_t));
    
    // 2. 绑定大老板在外面开辟的物理发送水池。
    client->tx_buff      = tx_buff;
    // 记录发送水池的极限容量，防止以后装水撑爆。
    client->tx_buff_size = tx_buff_size;
    
    // 3. 绑定大老板在外面开辟的物理接收水池。
    client->rx_buff      = rx_buff;
    // 记录接收水池的极限容量。
    client->rx_buff_size = rx_buff_size;
    
    // 4. 核心参数归位：MQTT 协议规定，QoS>0 时使用的流水号(MessageID)绝对不能是 0，必须从 1 开始。
    client->MessageID    = 1;  
    // 初始状态置为：物理网卡尚未连接。
    client->current_state = MQTT_STATE_DISCONNECTED;

    // 5. 【多实例心机】：为这个专属对象初始化它的“私有接收引擎记忆”。
    // 设定初始期待：准备接收一个报文的第 1 个字节（固定报头）。
    client->rx_state = RX_STATE_FIXED_HEADER;
    // 清空上一次的报文类型记录。
    client->rx_pkt_type_flag = 0;
    // 清空变长长度计算器。
    client->rx_rem_len = 0;
    // 重置 Base-128 解码算法的乘数权重（从 1 倍开始）。
    client->rx_multiplier = 1;
    // 重置接收水池的写入游标，准备从头开始接收新数据。
    client->rx_payload_idx = 0;
}

/**
 * @brief 登录云端：动态拼装并发送 CONNECT 请求
 */
bool MQTT_Connect(MQTT_Client_t* client, uint8_t clean_session)
{
    // 门卫检查：如果底层网卡（比如 ESP8266）还没连上 WiFi 并进入透传，绝对不允许发连接请求！
    if (client->current_state != MQTT_STATE_LINKED) return false; 

    // 【算力优化】：提前算出所有字符串长度。
    // 用三目运算符防崩：如果指针不是 NULL，才调用 strlen 算长度；否则当 0 处理。
    uint16_t id_len   = (client->ClientID != NULL) ? strlen(client->ClientID) : 0;
    uint16_t user_len = (client->UserName != NULL) ? strlen(client->UserName) : 0;
    uint16_t pwd_len  = (client->PassWord != NULL) ? strlen(client->PassWord) : 0;

    // ClientID 是云平台识别设备的唯一标识，绝对不能为空，空了就直接报错返回。
    if (id_len == 0) return false; 

    // 开始计算有效载荷(Payload)的总长度：
    // MQTT 规定，每一个字符串前面都必须带 2 个字节来表示它的长度。
    // 所以 ClientID 的实际占用空间是：2 + id_len。
    uint16_t payload_len = (2 + id_len);
    // 如果有用户名，把用户名的占用空间加进去。
    if(user_len > 0) payload_len += (2 + user_len);
    // 如果有密码，把密码的占用空间加进去。
    if(pwd_len > 0)  payload_len += (2 + pwd_len);

    // 整个报文的“剩余长度” = 可变报头固定长度(10) + 有效载荷长度(刚刚算出来的)。
    uint16_t remaining_len = MQTT_CONNECT_VAR_HEADER_LEN + payload_len;
    
    // 【防爆仓检查】：判断要发的数据会不会撑爆我们准备的水池。
    // +5 是极其严谨的安全边距：1 字节给控制报头，最多 4 字节给 Base-128 的变长长度。
    if ((remaining_len + 5) > client->tx_buff_size) return false; 

    // 申请一个游标指针，指向发送水池的最开头，准备开始刻录数据。
    uint8_t *cursor = client->tx_buff; 
    
    // 1. 写入固定报头 (0x10 代表这是一个 CONNECT 连接报文)
    Write_Uint8(&cursor, MQTT_PKT_CONNECT);      
    // 写入刚刚算好的剩余长度 (通过 Base-128 算法压缩成 1~4 个字节)
    Encode_Remaining_Length(&cursor, remaining_len); 
    
    // 2. 开始写入可变报头
    // 写入协议名 "MQTT"，长度为 4 字节。
    Write_StringWithLen(&cursor, "MQTT", 4); 
    // 写入协议级别，0x04 代表使用的是 MQTT v3.1.1 版本。
    Write_Uint8(&cursor, 0x04);    
    
    // 组装连接标志位 (Connect Flags)
    // 如果大老板要求 clean_session(清除历史会话)，就将标志位的第 1 位置为 1 (0x02)。
    uint8_t flag = (clean_session ? 0x02 : 0x00);
    // 如果有用户名，将标志位的最高位（第 7 位）置为 1 (0x80)。
    if(user_len > 0) flag |= 0x80; 
    // 如果有密码，将标志位的次高位（第 6 位）置为 1 (0x40)。
    if(pwd_len > 0)  flag |= 0x40; 
    // 将拼好的标志位字节写入内存。
    Write_Uint8(&cursor, flag); 
    
    // 写入大老板要求的心跳保活时间 (KeepAlive)，占用 2 个字节。
    Write_Uint16(&cursor, client->KeepAlive); 
    
    // 3. 开始写入有效载荷 (Payload)
    // 必须严格按照 MQTT 协议规定的顺序写入：先写 ClientID。
    Write_StringWithLen(&cursor, client->ClientID, id_len);
    // 如果有用户名，接着写 UserName。
    if(user_len > 0) Write_StringWithLen(&cursor, client->UserName, user_len);
    // 如果有密码，最后写 PassWord。
    if(pwd_len > 0)  Write_StringWithLen(&cursor, client->PassWord, pwd_len);

    // 拼装结束！游标现在所指的地址，减去水池起始地址，就是我们一共拼了多少个字节。
    client->tx_len = cursor - client->tx_buff;
    
    // 【架构解耦】：检查大老板有没有给我们分配外卖小哥(底层网卡发送函数)。
    if(client->hw_send_data != NULL) {
        // 直接调用网卡发送函数，把装满数据的水池交出去。
        if (client->hw_send_data(client->tx_buff, client->tx_len)) {
            // 如果底层确认发送成功，立刻将状态机跃迁到“死等服务器 CONNACK 确认”。
            client->current_state = MQTT_STATE_WAIT_CONNACK;
            return true; // 汇报大老板：连接请求发送成功！
        }
    }
    // 如果没绑网卡函数，或者网卡发送失败，返回 false。
    return false;
}

/**
 * @brief 发布业务数据 (PUBLISH)
 */
bool MQTT_Publish(MQTT_Client_t* client, const char *topic, uint8_t* data, uint16_t data_len, MQTT_Qos_e qos, uint8_t retain)
{
    // 门卫检查：如果在未完全连上服务器(READY状态)时试图发数据，直接驳回，防止时序错乱。
    if (client->current_state != MQTT_STATE_READY) return false; 

    // 计算主题字符串的长度。
    uint16_t topic_len = strlen(topic);
    // 计算剩余长度的基础值：主题长度前缀(2字节) + 主题内容长度 + 业务数据真实长度。
    uint16_t remain_len = 2 + topic_len + data_len;
    
    // MQTT 协议规定：只有当 QoS 大于 0 (需要对方确认)时，报文里才必须塞入一个 2 字节的流水号(MessageID)。
    if(qos > QoS0) remain_len += 2; 

    // 防爆仓检查：如果要发的这坨数据超过了发送水池容量，直接拒绝。
    if ((remain_len + 5) > client->tx_buff_size) return false; 
    
    // 游标登场，指向水池头部。
    uint8_t* cursor = client->tx_buff; 
    
    // 写入控制报头：0x30(PUBLISH) | QoS左移一位拼接 | Retain标志位拼接。
    Write_Uint8(&cursor, MQTT_PKT_PUBLISH | (qos << 1) | retain);
    // 写入算好的剩余长度。
    Encode_Remaining_Length(&cursor, remain_len); 
    
    // 将主题名称(带有 2 字节前缀)写入内存。
    Write_StringWithLen(&cursor, topic, topic_len);
    
    // 如果需要对方确认(QoS1/2)，则必须写流水号。
    if(qos > QoS0) {
        // 写入当前对象的 MessageID，写完后自身加 1。
        Write_Uint16(&cursor, client->MessageID++); 
        // 保护机制：如果流水号加到了 65535 然后溢出变成 0 了，必须强制重置为 1 (0是非法的)。
        if(client->MessageID == 0) client->MessageID = 1; 
    }
    
    // 重点！业务数据不需要 2 字节的长度前缀，直接使用 memcpy 把原始字节流“裸拷”到水池里。
    memcpy(cursor, data, data_len);
    // 游标手动向后移动 data_len 个位置。
    cursor += data_len;
    
    // 结算一共拼了多少个字节。
    client->tx_len = cursor - client->tx_buff;
    // 呼叫底层网卡把这坨数据发射出去。
    if(client->hw_send_data != NULL) {
        if(client->hw_send_data(client->tx_buff, client->tx_len)) return true;
    }
    return false;
}

/**
 * @brief 订阅云端主题 (SUBSCRIBE)
 */
bool MQTT_Subscribe(MQTT_Client_t * client, const char* topic, uint8_t qos)
{
    // 门卫：必须连接成功后才能订阅主题。
    if (client->current_state != MQTT_STATE_READY) return false;

    // 先算出主题字符串长度。
    uint16_t topic_len = strlen(topic);
    // 剩余长度 = 流水号(2字节) + 主题前缀(2字节) + 主题内容长度 + 要求的服务质量QoS(1字节)。
    uint16_t remain_len = 2 + 2 + topic_len + 1;
    // 防爆仓拦截。
    if ((remain_len + 5) > client->tx_buff_size) return false;

    // 游标登场。
    uint8_t * cursor = client->tx_buff; 
    
    // 写入固定报头，协议强制要求 SUBSCRIBE 的次低位必须是 1 (即 0x82)。
    Write_Uint8(&cursor, MQTT_PKT_SUBSCRIBE);
    // 写入剩余长度。
    Encode_Remaining_Length(&cursor, remain_len);
    
    // 协议强制要求 SUBSCRIBE 必须带流水号。
    Write_Uint16(&cursor, client->MessageID++);
    // 防止溢出变 0。
    if(client->MessageID == 0) client->MessageID = 1;
    
    // 写入要订阅的主题名。
    Write_StringWithLen(&cursor, topic, topic_len);
    // 紧接着附上该主题要求的 QoS 级别。
    Write_Uint8(&cursor, qos);
    
    // 结算总长度。
    client->tx_len = cursor - client->tx_buff;
    // 呼叫网卡发货。
    if(client->hw_send_data != NULL) {
        if(client->hw_send_data(client->tx_buff, client->tx_len)) return true;
    }
    return false;
}

/**
 * @brief 维持生命线：发送 PINGREQ 心跳保活请求
 */
bool MQTT_PingReq(MQTT_Client_t* client)
{
    // 没连上服务器发心跳也没用，直接拦截。
    if (client->current_state < MQTT_STATE_READY) return false;

    // 游标登场。
    uint8_t *cursor = client->tx_buff; 
    // 心跳报文最简单，只有两个字节。
    // 第一个字节是 0xC0 (代表 PINGREQ 请求)。
    Write_Uint8(&cursor, MQTT_PKT_PINGREQ); 
    // 第二个字节是剩余长度，心跳包没有内容，所以长度是 0x00。
    Write_Uint8(&cursor, 0x00);             
    
    // 结算长度（显然结果肯定是 2）。
    client->tx_len = cursor - client->tx_buff;
    // 呼叫网卡发送心跳包。
    if(client->hw_send_data != NULL) {
        if(client->hw_send_data(client->tx_buff, client->tx_len)) return true;
    }
    return false;
}

/* ============================================================================== *
 * 【接收端引擎 (RX Parser Engine - 面向对象的多实例安全版)】                     *
 * ============================================================================== */

/**
 * @brief 处理自己对象的私有工作目录中的数据,将有效数据放到协议的缓冲区中
 */
static void MQTT_Dispatch_Packet(MQTT_Client_t* client)
{
    // 将之前暂存的第一字节一分为二：高 4 位代表报文类型，强转为枚举。
    MQTT_PacketType_e type = (MQTT_PacketType_e)(client->rx_pkt_type_flag & 0xF0);
    // 低 4 位代表标志位。
    uint8_t flags = client->rx_pkt_type_flag & 0x0F;
    
    // 创建一个干净的临时报告单（在函数执行完毕后会被释放，不占永久内存）。
    MQTT_ParsedPacket_t parsed_pkt; 
    // 优雅地填 0 清空报告单。
    memset(&parsed_pkt, 0, sizeof(MQTT_ParsedPacket_t)); 
    // 把报文类型填在报告单的第一栏。
    parsed_pkt.packet_type = type;
    
    // 拿着报文类型，去查阅处理手册（大 Switch）。
    switch (type) 
    {
        case MQTT_PKT_CONNACK:  // 如果服务器回的是“连接确认报文”
            // 协议规定 CONNACK 剩余长度固定为 2。
            if (client->rx_rem_len == 2) {
                // rx_buff[0] 是会话是否存在的标志，不管它。
                // rx_buff[1] 才是真正决定生死的返回码。
                uint8_t ret_code = client->rx_buff[1]; 
                if (ret_code == 0x00) {  // 0x00 代表服务器接受了你的连接请求
                    // 立刻将系统状态晋升为完全就绪。
                    client->current_state = MQTT_STATE_READY; 
                    // 如果大老板留了电话（事件回调函数），赶紧打电话报喜。
                    if(client->on_event_cb) client->on_event_cb(client, MQTT_STATE_READY);
                } else { // 返回码不是 0，说明被拒绝了（比如密码错误）
                    // 状态打入冷宫。
                    client->current_state = MQTT_STATE_ERROR; 
                    // 打电话向大老板报丧。
                    if(client->on_event_cb) client->on_event_cb(client, MQTT_STATE_ERROR);
                }
            }
            break;
            
        case MQTT_PKT_PUBLISH: // 如果服务器下发的是“业务数据报文”（重点！）
        {
            // 拿一个临时指针 p，指向物理水池的头部（准备从这里开始切蛋糕）。
            uint8_t *p = client->rx_buff;
            
            // 【切第一刀：主题】
            // 报文前两个字节是主题名字的长度（大端序），把它拼成一个 16 位整数。
            parsed_pkt.topic_len = (p[0] << 8) | p[1];
            // 指针向后移 2 步，跳过长度前缀，指向真正的主题字母。
            p += 2;
            
            // 【零拷贝魔法核心】：将报告单里的 topic 指针，直接指向水池里的这个位置！
            parsed_pkt.topic = (const char*)p; 
            // 指针跳过主题名字的长度，到达下一个未知区域。
            p += parsed_pkt.topic_len;
            
            // 【切第二刀：QoS 与 流水号】
            // 从标志位里抠出这包数据的 QoS 等级（占据第1位和第2位，所以右移1位）。
            parsed_pkt.qos = (flags & 0x06) >> 1;
            // 如果要求回复（QoS>0），那报文里肯定藏着一个流水号。
            if (parsed_pkt.qos > 0) {
                // 读出 2 字节流水号记录在案。
                parsed_pkt.msg_id = (p[0] << 8) | p[1];
                // 指针跳过这 2 个字节。
                p += 2; 
            }
            
            // 【切第三刀：业务数据】
            // 切完前面的废话，剩下的内容肯定全都是实打实的业务数据了。
            // 同样使用零拷贝，将 payload 指针指向此处。
            parsed_pkt.payload = p;
            // 业务数据的长度 = 整个报文的总长度 - 我们刚才指针走过的总步数。
            parsed_pkt.payload_len = client->rx_rem_len - (p - client->rx_buff);
            
            // 洋葱剥完了，报告单也填满了。如果大老板留了看信件的电话（回调函数）。
            if (client->on_message_cb) {
                // 把这份极度清晰的报告单，呈交给大老板裁决！
                client->on_message_cb(client, &parsed_pkt);
            }
            break;
        }
            
        case MQTT_PKT_PINGRESP: // 如果是心跳回复
            // 证明刚才发的心跳包没白发，服务器还活着。预留位置给看门狗清零代码。
            break;
            
        default:
            // 其他不关心的报文（如发 QoS1 得到的 PUBACK），暂不处理。
            break;
    }
}

/**
 * @brief  主心骨：非阻塞的接收状态机推演--
对其数据缓冲区中的数据使用状态机读取完整的报文,有效载荷就放到rx_缓冲区中
其他数据就放到自己对象的私有工作目录结构体位置中
 * @note   【面向对象核心】：大老板每塞进来一个字节，都会带着 `client` 对象的指针。
 * 所有的状态计算都存在这个对象的私有记忆里，完美实现多个客户端互不干扰。
 */
void MQTT_Parse_Byte(MQTT_Client_t* client, uint8_t byte)
{
    // 调用这个专属对象的私有记忆，看看自己正处于哪个人生阶段。
    switch (client->rx_state) 
    {
        case RX_STATE_FIXED_HEADER: // 【阶段 0：期待第一个字节到来】
            // 抓到了！这个字节一定是包头（包含了报文类型和标志位），把它记下来。
            client->rx_pkt_type_flag = byte; 
            // 马上要进入解码长度阶段了，先把计算器清零。
            client->rx_rem_len = 0;          
            // 乘数权重恢复为最低档（1倍）。
            client->rx_multiplier = 1;
            // 为一会儿吸水池做准备，把写入游标拨回 0。
            client->rx_payload_idx = 0;
            // 记忆更新：下一次进来，请直接进入解码长度阶段。
            client->rx_state = RX_STATE_REM_LENGTH; 
            break;
            
        case RX_STATE_REM_LENGTH: // 【阶段 1：疯狗式解码变长长度】
            // 【Base-128 变长解码算法核心】
            // 取出这个字节的低 7 位真实数据 (byte & 127)，乘以当前档位的权重，累加到总长度里。
            client->rx_rem_len += (byte & 127) * client->rx_multiplier;
            // 为下一个字节做准备，权重乘以 128 进阶。
            client->rx_multiplier *= 128; 
            
            // 审判时刻：检查这个字节的最高位(0x80)是不是 0。
            // 如果是 0，说明对方说：“长度数据我报完了，后面全都是真实内容了。”
            if ((byte & 128) == 0) {
                // 如果解码出来的总长度是 0（比如心跳包这种没内容的哑巴包）。
                if (client->rx_rem_len == 0) {
                    // 直接跳过吸水阶段，进入处理阶段。
                    client->rx_state = RX_STATE_PROCESS; 
                } 
                // 如果有内容，并且内容大小没有超过我的物理水池极限。
                else if (client->rx_rem_len <= client->rx_buff_size) {
                    // 记忆更新：太好了，下一次进来请进入疯狂吸水阶段。
                    client->rx_state = RX_STATE_READ_PAYLOAD; 
                } 
                // 【架构终极防御】：如果对方疯了，发了一个比我水池还大的包！
                else {
                    // 绝对不能存！直接把记忆重置回 0 阶段，丢弃这个包的一切后续内容，保护单片机不被撑死！
                    client->rx_state = RX_STATE_FIXED_HEADER; 
                }
            }
            // 如果最高位是 1，说明对方说：“还没完，下个字节还是长度”，状态机不变，继续等。
            break;
            
        case RX_STATE_READ_PAYLOAD: // 【阶段 2：吸尘器模式】
            // 既然已经确信水池装得下，那就把收到的字节安稳地放在游标指示的位置，放完后游标加 1。
            client->rx_buff[client->rx_payload_idx++] = byte;
            // 每存一个字节就看看，存够了之前算出的总长度没有？
            if (client->rx_payload_idx >= client->rx_rem_len) {
                // 存够了！记忆更新：准备进入拆信件阶段。
                client->rx_state = RX_STATE_PROCESS;
            }
            break;
            
        default:
            break;
    }
    
    // 【阶段 3：结算时刻】
    // 无论是直接跳过来的哑巴包，还是吸满水的正常包，只要到了这个阶段，意味着这包数据完美落幕。
    if (client->rx_state == RX_STATE_PROCESS) {
        // 调用内部路由函数去剥洋葱，发通知。
        MQTT_Dispatch_Packet(client);
        // 洗脑重置：消除一切记忆，乖乖回去等下一个新包裹的到来！
        client->rx_state = RX_STATE_FIXED_HEADER; 
    }
}
