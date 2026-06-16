#ifndef __W25Q64_H
#define __W25Q64_H

#include "bsp_spi.h"

#define W25Q_WriteEnable       0x06
#define W25Q_WriteDisable      0x04
#define W25Q_ReadStatusReg     0x05
#define W25Q_PageProgram       0x02
#define W25Q_SectorErase_4K    0x20
#define W25Q_BlockErase_64K    0xD8
#define W25Q_ReadData          0x03
#define W25Q_JedecDeviceID     0x9F
#define W25Q_DUMMY_BYTE        0xFF

void w25q64_Init(void);
void w25q64_ReadID(SPI_Device_t* dev, uint8_t *MID, uint16_t *DID);
void w25q64_WriteBuffer(SPI_Device_t* dev, uint32_t Address, uint8_t* WriteDataBuffer, uint32_t Count);
void w25q64_ReadData(SPI_Device_t* dev, uint32_t Address, uint8_t* ReceiveDatArray, uint32_t count);
void w25q64_SectorErase_4K(SPI_Device_t* dev, uint32_t Address);
void w25q64_BlockErase_64K(SPI_Device_t* dev, uint32_t Address);

#endif
