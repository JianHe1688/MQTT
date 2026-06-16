/**
 * @file    bsp_can.c
 * @brief   底层总线驱动 - CAN 核心实现
 */

#include "bsp_can.h"
#include <stddef.h>

/* ================= 实体实例化 ================= */
const BSP_CAN_Device_t BSP_CAN_Main = {
    CAN1, RCC_APB1Periph_CAN1, 
    GPIOA, GPIO_Pin_12, GPIO_Pin_11, 
    RCC_APB2Periph_GPIOA, USB_LP_CAN1_RX0_IRQn // STM32F1 的 CAN1 RX0 和 USB 共用中断号
};

static BSP_CAN_RxCallback_t g_can_rx_cb = NULL;

/* ================= API 实现 ================= */

void BSP_CAN_Init(const BSP_CAN_Device_t* dev)
{
    if (!dev) return;

    GPIO_InitTypeDef        GPIO_InitStructure;
    CAN_InitTypeDef         CAN_InitStructure;
    CAN_FilterInitTypeDef   CAN_FilterInitStructure;
    NVIC_InitTypeDef        NVIC_InitStructure;

    // 1. 开启时钟
    CAN_HW_ENABLE_GPIO_CLK(dev->gpio_clk);
    CAN_HW_ENABLE_CLK(dev->periph_clk);

    // 2. 引脚配置 (TX 必须是复用推挽，RX 必须是上拉或浮空输入)
    GPIO_InitStructure.GPIO_Pin = dev->pin_tx;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(dev->port, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = dev->pin_rx;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // 上拉输入，抵抗干扰
    GPIO_Init(dev->port, &GPIO_InitStructure);

    // 3. 配置 CAN 核心工作模式与波特率 (这里以 36MHz 时钟，500kbps 为例)
    CAN_DeInit(dev->periph);
    CAN_StructInit(&CAN_InitStructure);
    CAN_InitStructure.CAN_TTCM = DISABLE; 
    CAN_InitStructure.CAN_ABOM = ENABLE;  // 开启自动离线恢复 (极其重要，防止总线死锁！)
    CAN_InitStructure.CAN_AWUM = DISABLE; 
    CAN_InitStructure.CAN_NART = DISABLE; // 允许自动重传 (保证数据到达)
    CAN_InitStructure.CAN_RFLM = DISABLE; 
    CAN_InitStructure.CAN_TXFP = DISABLE; 
    CAN_InitStructure.CAN_Mode = CAN_Mode_Normal;
    // 【500Kbps 时序参数】 (基于 36MHz APB1 时钟)
    CAN_InitStructure.CAN_SJW = CAN_SJW_1tq;
    CAN_InitStructure.CAN_BS1 = CAN_BS1_9tq;
    CAN_InitStructure.CAN_BS2 = CAN_BS2_8tq;
    CAN_InitStructure.CAN_Prescaler = 4;
    CAN_Init(dev->periph, &CAN_InitStructure);

    // 4. 配置硬件过滤器 (灵魂！这里配置为“接收所有报文”，让上层软件去过滤)
    CAN_FilterInitStructure.CAN_FilterNumber = 0;                     // 使用 0 号过滤器
    CAN_FilterInitStructure.CAN_FilterMode = CAN_FilterMode_IdMask;   // 掩码模式
    CAN_FilterInitStructure.CAN_FilterScale = CAN_FilterScale_32bit;  
    CAN_FilterInitStructure.CAN_FilterIdHigh = 0x0000;                // ID 和 Mask 全设为 0
    CAN_FilterInitStructure.CAN_FilterIdLow = 0x0000;                 // 代表：我全都要！
    CAN_FilterInitStructure.CAN_FilterMaskIdHigh = 0x0000;
    CAN_FilterInitStructure.CAN_FilterMaskIdLow = 0x0000;
    CAN_FilterInitStructure.CAN_FilterFIFOAssignment = CAN_Filter_FIFO0; // 扔进 FIFO0
    CAN_FilterInitStructure.CAN_FilterActivation = ENABLE;
    CAN_FilterInit(&CAN_FilterInitStructure);

    // 5. 开启接收中断
    CAN_ITConfig(dev->periph, CAN_IT_FMP0, ENABLE); // 只要 FIFO0 收到消息就中断
    NVIC_InitStructure.NVIC_IRQChannel = dev->irq_rx_n;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

void BSP_CAN_SetRxCallback(const BSP_CAN_Device_t* dev, BSP_CAN_RxCallback_t cb)
{
    g_can_rx_cb = cb;
}

bool BSP_CAN_SendMsg(const BSP_CAN_Device_t* dev, const BSP_CAN_Msg_t* msg)
{
    if (!dev || !msg) return false;

    CanTxMsg TxMessage;

    // 将我们漂亮的高级图纸 (BSP_CAN_Msg_t)，翻译成 STM32 底层丑陋的寄存器格式
    if (msg->is_ext_id) {
        TxMessage.ExtId = msg->id;
        TxMessage.IDE = CAN_Id_Extended;
    } else {
        TxMessage.StdId = msg->id;
        TxMessage.IDE = CAN_Id_Standard;
    }

    TxMessage.RTR = msg->is_rtr ? CAN_RTR_Remote : CAN_RTR_Data;
    TxMessage.DLC = (msg->dlc > 8) ? 8 : msg->dlc; // 安全保护：DLC 绝不能超过 8

    for (uint8_t i = 0; i < TxMessage.DLC; i++) {
        TxMessage.Data[i] = msg->data[i];
    }

    // 呼叫底层硬件：寻找空闲邮箱并把数据塞进去
    uint8_t mailbox = CAN_Transmit(dev->periph, &TxMessage);
    
    // 如果没有空闲邮箱 (总线极度拥堵)，CAN_TxStatus_NoMailBox == 4
    if (mailbox == CAN_TxStatus_NoMailBox) {
        return false; 
    }

    // 【可移植死等】：等待这个邮箱发送成功
    uint32_t timeout = 0xFFFF;
    while (CAN_TransmitStatus(dev->periph, mailbox) == CAN_TxStatus_Failed) {
        if (--timeout == 0) return false;
    }

    return true;
}

/* ================= 底层消防员 (FIFO0 接收中断) ================= */

void USB_LP_CAN1_RX0_IRQHandler(void)
{
    // 如果真的是收到了消息 (FMP0 代表 FIFO0 里的消息数量)
    if (CAN_MessagePending(CAN1, CAN_FIFO0) != 0) 
    {
        CanRxMsg RxMessage;
        BSP_CAN_Msg_t parsed_msg;

        // 从硬件 FIFO 里把数据掏出来
        CAN_Receive(CAN1, CAN_FIFO0, &RxMessage);

        // 翻译回我们的高级图纸格式，供大老板享用
        parsed_msg.is_ext_id = (RxMessage.IDE == CAN_Id_Extended);
        parsed_msg.id = parsed_msg.is_ext_id ? RxMessage.ExtId : RxMessage.StdId;
        parsed_msg.is_rtr = (RxMessage.RTR == CAN_RTR_Remote);
        parsed_msg.dlc = RxMessage.DLC;
        
        for (uint8_t i = 0; i < RxMessage.DLC; i++) {
            parsed_msg.data[i] = RxMessage.Data[i];
        }

        // 把组装好的高级包裹扔给锦囊
        if (g_can_rx_cb != NULL) {
            g_can_rx_cb(&parsed_msg);
        }
    }
}
