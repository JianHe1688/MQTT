/**
 * @file    bsp_spi.h
 * @brief   底层总线驱动 - SPI 高速同步总线 (共享架构)
 */

#ifndef __BSP_SPI_H
#define __BSP_SPI_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================== *
 * 【移植层 (Porting Layer)】                        
 * 屏蔽寄存器细节，只暴露宏。换芯片只改这里。
 * ============================================================================== */
#include "stm32f10x.h" // 当前平台依赖

// 1. 硬件类型映射
typedef SPI_TypeDef* SPI_HW_HANDLE; 

// 2. 硬件行为宏 (以 STM32 标准库为例)
#define SPI_HW_ENABLE_CLK(clk)         RCC_APB2PeriphClockCmd(clk, ENABLE) // 或 APB1
#define SPI_HW_IS_TXE(h)               (((h)->SR & SPI_I2S_FLAG_TXE) != RESET)
#define SPI_HW_IS_RXNE(h)              (((h)->SR & SPI_I2S_FLAG_RXNE) != RESET)
#define SPI_HW_WRITE_DR(h, data)       ((h)->DR = (data))
#define SPI_HW_READ_DR(h)              ((h)->DR)

/* ================== 1. 物理分身图纸 (The Bus Blueprint) ================== */
/**
 * @brief SPI 公共总线定义
 * @note  绝对不要在这里定义 CS (片选) 引脚！CS 归 Device 层管辖。
 */
typedef struct {
    SPI_HW_HANDLE   periph;      // SPI 外设基地址 (如 SPI1)
    uint32_t        periph_clk;  // SPI 时钟线
    GPIO_TypeDef* port;        // 引脚所在端口 (假设共用一侧端口)
    uint16_t        pin_sck;     // 时钟线引脚
    uint16_t        pin_miso;    // 主入从出引脚
    uint16_t        pin_mosi;    // 主出从入引脚
    uint32_t        gpio_clk;    // GPIO 时钟
} BSP_SPI_Bus_t;

/* ================== 2. 暴露公共实体对象 ================== */
extern const BSP_SPI_Bus_t BSP_SPI_MainBus; // 比如：挂载了 Flash 和 NRF24L01 的主总线

/* ================== 3. API 动作 ================== */

/**
 * @brief 初始化 SPI 公共总线
 */
void BSP_SPI_Init(const BSP_SPI_Bus_t* bus);

/**
 * @brief SPI 核心动作：全双工字节交换
 * @note  SPI 是交换机制。想发数据必须读，想读数据必须发(通常发 0xFF)。
 * @param tx_data 要发送的字节
 * @return uint8_t 交换回来的字节
 */
uint8_t BSP_SPI_ReadWriteByte(const BSP_SPI_Bus_t* bus, uint8_t tx_data);

#endif /* __BSP_SPI_H */
