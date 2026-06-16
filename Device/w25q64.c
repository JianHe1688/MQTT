//#include "w25q64.h"

///**
// * @brief 发送写使能指令 (W25Qxx 写入前必须执行)
// */
//void w25q64_WriteEnable(SPI_Device_t* dev) {
//    uint8_t cmd = W25Q_WriteEnable;
//    SPI_Start(dev);                          // 拉低 CS，选中芯片
//    SPI_SwapBufferDMA(dev, &cmd, NULL, 1);   // 发送 0x06 指令
//    SPI_Stop(dev);                           // 拉高 CS，结束指令
//}

///**
// * @brief 等待 Flash 内部擦除或写入完成
// * @note  Flash 在忙时，状态寄存器第 0 位(BUSY)为 1，循环等待直到其变为 0
// */
//void w25q64_WaitBUSY(SPI_Device_t* dev) {
//    SPI_Start(dev);
//    SPI_SwapByte(dev, W25Q_ReadStatusReg);   // 发送读取状态寄存器指令 0x05
//    // 持续读取状态，直到忙标志位(BUSY位)清零
//    while((SPI_SwapByte(dev, W25Q_DUMMY_BYTE) & 0x01) == 0x01);
//    SPI_Stop(dev);
//}

///**
// * @brief 4K 扇区擦除
// * @param Address: 必须是 4K 对齐的地址
// */
//void w25q64_SectorErase_4K(SPI_Device_t* dev, uint32_t Address) {
//    // 构造擦除指令：指令 + 地址(高位到低位)
//    uint8_t cmd[4] = {W25Q_SectorErase_4K, Address >> 16, Address >> 8, Address};
//    w25q64_WriteEnable(dev);                 // 写入前必须开启写使能
//    SPI_Start(dev);
//    SPI_SwapBufferDMA(dev, cmd, NULL, 4);    // DMA 发送指令+地址
//    SPI_Stop(dev);
//    w25q64_WaitBUSY(dev);                    // 擦除操作耗时久，必须等待
//}

///**
// * @brief 页编程 (写入数据到 Flash)
// * @param Count: 一次最多 256 字节
// */
//void w25q64_PageProgram(SPI_Device_t* dev, uint32_t Address, uint8_t* Data, uint16_t Count) {
//    uint8_t cmd[4] = {W25Q_PageProgram, Address >> 16, Address >> 8, Address};
//    w25q64_WriteEnable(dev);
//    SPI_Start(dev);
//    SPI_SwapBufferDMA(dev, cmd, NULL, 4);    // 先发指令和地址
//    SPI_SwapBufferDMA(dev, Data, NULL, Count); // 再发数据载荷
//    SPI_Stop(dev);
//    w25q64_WaitBUSY(dev);                    // 等待写入完成
//}

///**
// * @brief 多页写入处理 (处理跨页情况)
// * @note  这是实现 OTA 的基础。如果一次写入超过 256 字节或跨越页边界，
// * 此函数会自动切割成多个 PageProgram 调用
// */
//void w25q64_WriteBuffer(SPI_Device_t* dev, uint32_t Address, uint8_t* Buffer, uint32_t Count) {
//    // 计算当前页剩余空间
//    uint32_t page_remain = 256 - (Address % 256);
//    if(Count <= page_remain) page_remain = Count;
//    
//    while(Count > 0) {
//        // 分段写入
//        w25q64_PageProgram(dev, Address, Buffer, page_remain);
//        Address += page_remain;
//        Buffer += page_remain;
//        Count -= page_remain;
//        // 下一页最大写入 256 字节
//        page_remain = (Count > 256) ? 256 : Count;
//    }
//}

///**
// * @brief 数据读取
// * @param Buffer: 用于接收数据的数组指针
// */
//void w25q64_ReadData(SPI_Device_t* dev, uint32_t Address, uint8_t* Buffer, uint32_t count) {
//    uint8_t cmd[4] = {W25Q_ReadData, Address >> 16, Address >> 8, Address};
//    SPI_Start(dev);
//    SPI_SwapBufferDMA(dev, cmd, NULL, 4);    // 发送读指令
//    // 第二次调用 NULL 作为 pTxData，驱动会自动发送 Dummy Byte 驱动时钟
//    SPI_SwapBufferDMA(dev, NULL, Buffer, count);
//    SPI_Stop(dev);
//}
