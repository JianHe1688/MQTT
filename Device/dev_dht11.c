/**
 * @file    dev_dht11.c
 * @brief   设备层 - DHT11 单总线时序具体实现
 */

#include "dev_dht11.h"
#include "delay.h" // 跨层调用 BSP 层的精确延时能力

/* ================== 内部私有宏与辅助函数 ================== */

// 动态切换引脚为推挽输出模式 (主机发号施令)
static void DHT11_Mode_Out(void) {
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = DHT11_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);
}

// 动态切换引脚为上拉输入模式 (主机聆听传感器汇报)
static void DHT11_Mode_In(void) {
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = DHT11_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;    
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);
}

// 引脚电平控制宏
#define DHT11_OUT_H() GPIO_SetBits(DHT11_PORT, DHT11_PIN)
#define DHT11_OUT_L() GPIO_ResetBits(DHT11_PORT, DHT11_PIN)
#define DHT11_IN()    GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN)


/* ================== 对外接口实现 ================== */

/**
 * @brief 初始化传感器引脚与状态
 */
void DEV_DHT11_Init(void) {
    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);
    DHT11_Mode_Out();
    DHT11_OUT_H();  // 单总线空闲时必须拉高
    Delay_ms(1000); // 刚上电，给 DHT11 1秒钟的越过不稳定期
}

/**
 * @brief 内部机密函数：读取单总线上的 8 个 bit (1 个字节)
 */
static uint8_t DHT11_ReadByte(void) {
    uint8_t i, dat = 0;
    for (i = 0; i < 8; i++) {
        uint8_t retry = 0;
        // 1. 等待 50us 的低电平前导码结束
        while (DHT11_IN() == 0 && retry < 100) { retry++; Delay_us(1); }
        
        // 2. 低电平结束变成高电平。
        // DHT11 规定：'0'的高电平是 26~28us，'1'的高电平是 70us。
        // 我们延时 40us (比之前的 30us 更稳，完美避开 '0' 的时间) 去偷看：
        Delay_us(40); 
        
        dat <<= 1; 
        if (DHT11_IN() == 1) {
            dat |= 1; // 40us 后还是高电平，说明发的是 '1'
            // 既然是 '1'，就死等剩下那几十微秒的高电平结束
            retry = 0;
            while (DHT11_IN() == 1 && retry < 100) { retry++; Delay_us(1); }
        }
    }
    return dat;
}

/**
 * @brief 主程序调用的读数据接口
 */
bool DEV_DHT11_Read(DEV_DHT11_Data_t* out_data) {
    uint8_t buf[5];
    uint8_t retry = 0;

    // 1. 发送起始信号
    DHT11_Mode_Out();
    DHT11_OUT_L();
    Delay_ms(20); 
    
    // 释放总线，等待上拉电阻拉高
    DHT11_OUT_H();
    Delay_us(30); 
    DHT11_Mode_In();
    
    // ==========================================
    // ??? 开启金钟罩：关闭系统总中断
    __disable_irq(); 
    // ==========================================
    
    // 2. 等待 DHT11 响应 (它会先拉低 80us)
    while (DHT11_IN() == 1 && retry < 100) { retry++; Delay_us(1); }
    if (retry >= 100) { __enable_irq(); return false; } // 失败前必须解开金钟罩！
    
    retry = 0;
    while (DHT11_IN() == 0 && retry < 100) { retry++; Delay_us(1); }
    if (retry >= 100) { __enable_irq(); return false; }

    // ??【关键修复】：DHT11 会再拉高 80us，必须等这个高电平过去！
    retry = 0;
    while (DHT11_IN() == 1 && retry < 100) { retry++; Delay_us(1); }
    if (retry >= 100) { __enable_irq(); return false; }

    // 3. 开始接收 5 个字节
    for (uint8_t i = 0; i < 5; i++) {
        buf[i] = DHT11_ReadByte();
    }

    // ==========================================
    //撤销金钟罩：读取完毕，恢复中断
    __enable_irq(); 
    // ==========================================

    // 4. 通讯结束，主机拉高总线
    DHT11_Mode_Out();
    DHT11_OUT_H();

    // 5. 校验数据完整性 (前4个字节之和的低8位，必须等于第5个字节)
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) == buf[4]) {
        out_data->humi_int = buf[0];
        out_data->humi_dec = buf[1];
        out_data->temp_int = buf[2];
        out_data->temp_dec = buf[3];
        return true; 
    }
    
    return false; // 校验失败
}
