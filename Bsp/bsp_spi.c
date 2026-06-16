/**
 * @file    bsp_spi.c
 * @brief   底层总线驱动 - SPI 核心实现
 */

#include "bsp_spi.h"
#include <stddef.h>

/* ================= 实体实例化 ================= */
// 装配一条真实的 SPI1 高速总线 (位于 APB2，最高 36MHz)
const BSP_SPI_Bus_t BSP_SPI_MainBus = {
    SPI1, RCC_APB2Periph_SPI1, 
    GPIOA, GPIO_Pin_5, GPIO_Pin_6, GPIO_Pin_7, 
    RCC_APB2Periph_GPIOA
};

/* ================= API 实现 ================= */

void BSP_SPI_Init(const BSP_SPI_Bus_t* bus)
{
    if (bus == NULL) return;

    GPIO_InitTypeDef GPIO_InitStructure;
    SPI_InitTypeDef  SPI_InitStructure;

    // 1. 开启时钟
    RCC_APB2PeriphClockCmd(bus->gpio_clk, ENABLE);
    SPI_HW_ENABLE_CLK(bus->periph_clk); // 使用宏适配

    // 2. 配置公共引脚 (SCK 和 MOSI 必须是复用推挽，MISO 通常浮空或上拉输入)
    GPIO_InitStructure.GPIO_Pin = bus->pin_sck | bus->pin_mosi;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(bus->port, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = bus->pin_miso;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(bus->port, &GPIO_InitStructure);

    // 3. 配置 SPI 核心参数 (此处默认采用 SPI Mode 0，最通用的模式)
    SPI_InitStructure.SPI_Direction = SPI_Direction_2Lines_FullDuplex; // 全双工
    SPI_InitStructure.SPI_Mode = SPI_Mode_Master;                      // 主机模式
    SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;                  // 8位数据帧
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;                         // 模式0：空闲 SCK 为低
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;                       // 模式0：第一个跳变沿采样
    SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;                          // 软件管理片选 (极其关键！)
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_4; // 波特率预分频
    SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;                 // 高位在前
    SPI_InitStructure.SPI_CRCPolynomial = 7;
    
    // 【架构注意】虽然这里直接用了标准库的 SPI_Init，如果你要做到极致解耦，
    // 可以把这部分也变成移植宏，或者把需要动态调整的模式/分频作为参数传进来。
    SPI_Init(bus->periph, &SPI_InitStructure);

    // 4. 使能总线
    SPI_Cmd(bus->periph, ENABLE);
}

uint8_t BSP_SPI_ReadWriteByte(const BSP_SPI_Bus_t* bus, uint8_t tx_data)
{
    uint32_t timeout;

    // 1. 等待发送缓冲区空 (TXE)
    timeout = 0xFFFF;
    while (!SPI_HW_IS_TXE(bus->periph)) {
        if (--timeout == 0) return 0xFF; // 防死机超时退出
    }
    
    // 2. 塞入数据，硬件开始自动发送并同步产生时钟
    SPI_HW_WRITE_DR(bus->periph, tx_data);
    
    // 3. 等待接收缓冲区非空 (RXNE) - 因为是交换，发完的同时必然收完
    timeout = 0xFFFF;
    while (!SPI_HW_IS_RXNE(bus->periph)) {
        if (--timeout == 0) return 0xFF;
    }
    
    // 4. 读取交换回来的数据
    return (uint8_t)SPI_HW_READ_DR(bus->periph);
}
