///**
// * @file    bsp_dma.c
// * @brief   底层支持包 - DMA 驱动实现
// */

//#include "bsp_dma.h"
//#include <stddef.h>

///* ================= 实体实例化 (查阅芯片手册的 DMA 映射表) ================= */
//// 例如：查表得知 STM32F1 的 SPI1_TX 固定挂在 DMA1_Channel3 上
//const BSP_DMA_Device_t BSP_DMA_SPI1_TX = {
//    DMA1_Channel3,             
//    RCC_AHBPeriph_DMA1,        
//    (uint32_t)&(SPI1->DR),     // 目标：SPI1 的数据寄存器物理地址
//    BSP_DMA_DIR_MEM_TO_PERIPH, // 方向：内存去往 SPI
//    DMA1_Channel3_IRQn,        
//    DMA1_IT_TC3                // Channel 3 的传输完成标志
//};

///* ================= 内部锦囊管理 ================= */
//static BSP_DMA_TcCallback_t g_tc_cb_spi1_tx = NULL;

///* ================= API 实现 ================= */

//void BSP_DMA_Init(const BSP_DMA_Device_t* dev)
//{
//    if (!dev) return;

//    DMA_InitTypeDef DMA_InitStructure;
//    NVIC_InitTypeDef NVIC_InitStructure;

//    DMA_HW_ENABLE_CLK(dev->dma_clk); // 开启 DMA 时钟

//    // 关停机器，准备重新设置参数
//    DMA_HW_DISABLE_CHANNEL(dev->channel);

//    // 配置静态管线参数
//    DMA_InitStructure.DMA_PeripheralBaseAddr = dev->periph_addr; // 外设地址 (焊死)
//    DMA_InitStructure.DMA_MemoryBaseAddr = 0;                    // 内存地址 (等 Start 时再给)
//    DMA_InitStructure.DMA_DIR = (dev->direction == BSP_DMA_DIR_MEM_TO_PERIPH) ? DMA_DIR_PeripheralDST : DMA_DIR_PeripheralSRC;
//    DMA_InitStructure.DMA_BufferSize = 0;                        // 搬运数量 (等 Start 时再给)
//    DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable; // 外设地址不自增 (永远往 DR 寄存器里砸)
//    DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;          // 内存地址自增 (搬完数组第0个搬第1个)
//    DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
//    DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
//    DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;                    // 搬完一次就停工
//    DMA_InitStructure.DMA_Priority = DMA_Priority_High;
//    DMA_InitStructure.DMA_M2M = DMA_M2M_Disable;
//    
//    // 【可移植点】这里调用标准库，若换 HAL 库则换成 HAL_DMA_Init
//    DMA_Init(dev->channel, &DMA_InitStructure);

//    // 开启中断
//    if (dev->irq_n != 0) {
//        DMA_ITConfig(dev->channel, DMA_IT_TC, ENABLE);
//        NVIC_InitStructure.NVIC_IRQChannel = dev->irq_n;
//        NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
//        NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
//        NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
//        NVIC_Init(&NVIC_InitStructure);
//    }
//}

//void BSP_DMA_SetTcCallback(const BSP_DMA_Device_t* dev, BSP_DMA_TcCallback_t cb)
//{
//    if (dev->channel == DMA1_Channel3) g_tc_cb_spi1_tx = cb;
//    // ... 其他通道对应赋值
//}

//void BSP_DMA_Start(const BSP_DMA_Device_t* dev, const uint8_t* mem_addr, uint16_t length)
//{
//    if (!dev || !mem_addr || length == 0) return;

//    // 1. 必须先停掉机器，才能修改地址和计数值
//    DMA_HW_DISABLE_CHANNEL(dev->channel);
//    
//    // 2. 告诉机器：去哪个内存地址搬，搬多少个
//    DMA_HW_SET_MEM_ADDR(dev->channel, mem_addr);
//    DMA_HW_SET_DATA_LEN(dev->channel, length);
//    
//    // 3. 拉下电闸，发车！ (此时函数瞬间 return，CPU 继续干别的活，硬件在后台狂奔)
//    DMA_HW_ENABLE_CHANNEL(dev->channel);
//}

///* ================= 底层消防员 ================= */

//void DMA1_Channel3_IRQHandler(void)
//{
//    // 检查是否真的是“搬运完成”引发的中断
//    if (DMA_HW_GET_TC_FLAG(BSP_DMA_SPI1_TX.tc_flag)) 
//    {
//        // 擦屁股：清除完成标志位
//        DMA_HW_CLEAR_TC_FLAG(BSP_DMA_SPI1_TX.tc_flag);
//        
//        // 唤醒上层：大老板，快递送完了！
//        if (g_tc_cb_spi1_tx != NULL) {
//            g_tc_cb_spi1_tx();
//        }
//    }
//}
