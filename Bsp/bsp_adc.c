//#include "bsp_adc.h"

//// 实体实例化：将之前定义好的 DMA 和 Timer 实体像拼乐高一样塞进来！
//const BSP_ADC_Device_t BSP_ADC_MainVoltage = {
//    ADC1, RCC_APB2Periph_ADC1,
//    GPIOA, GPIO_Pin_1, RCC_APB2Periph_GPIOA, ADC_Channel_1,
//    &BSP_DMA_ADC1_RX,   // <--- 调用你在 bsp_dma.c 里写好的 ADC 专用 DMA 实体
//    &BSP_Timer_ADC_Trig // <--- 调用你在 bsp_basic_timer.c 里写好的触发器实体
//};

//void BSP_ADC_InitAutoStream(const BSP_ADC_Device_t* dev, uint16_t* buffer_ptr, uint32_t sample_freq_hz)
//{
//    GPIO_InitTypeDef GPIO_InitStructure;
//    ADC_InitTypeDef ADC_InitStructure;

//    // 1. 开启 ADC 本身的引脚和时钟
//    RCC_APB2PeriphClockCmd(dev->gpio_clk | dev->adc_clk, ENABLE);
//    GPIO_InitStructure.GPIO_Pin = dev->pin;
//    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
//    GPIO_Init(dev->port, &GPIO_InitStructure);

//    // ==========================================
//    // 2. 呼叫物流部 (调用 bsp_dma 模块) 
//    // 完全隐藏了令人作呕的 DMA 寄存器操作！
//    // ==========================================
//    BSP_DMA_Init(dev->dma_channel_dev); 
//    // (注意: 这里的 BSP_DMA_Start 被改造为支持外设到内存的循环搬运)
//    BSP_DMA_StartCircular(dev->dma_channel_dev, (uint32_t)&(dev->adc_periph->DR), (uint32_t)buffer_ptr, 1);

//    // 3. 部署 ADC 自身
//    ADC_InitStructure.ADC_Mode = ADC_Mode_Independent;
//    ADC_InitStructure.ADC_ScanConvMode = DISABLE;
//    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE; // 由定时器决定转换
//    ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_T3_TRGO; 
//    ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right;
//    ADC_InitStructure.ADC_NbrOfChannel = 1;
//    ADC_Init(dev->adc_periph, &ADC_InitStructure);

//    ADC_RegularChannelConfig(dev->adc_periph, dev->adc_channel, 1, ADC_SampleTime_55Cycles5);
//    ADC_DMACmd(dev->adc_periph, ENABLE); 
//    ADC_ExternalTrigConvCmd(dev->adc_periph, ENABLE); 
//    ADC_Cmd(dev->adc_periph, ENABLE);
//    // (此处省略 ADC_ResetCalibration 等校准代码)

//    // ==========================================
//    // 4. 呼叫计时部 (调用 bsp_basic_timer 模块)
//    // 完全隐藏了定时器 PSC/ARR 的数学计算！
//    // ==========================================
//    BSP_BasicTimer_Init(dev->trigger_timer_dev, sample_freq_hz);
//    
//    // 【核心联动】：让这个定时器不仅内部计数，还要向外发出 TRGO 脉冲去戳 ADC
//    TIM_SelectOutputTrigger(dev->trigger_timer_dev->timer_periph, TIM_TRGOSource_Update); 
//    
//    // 开机，水泵开始工作！
//    BSP_BasicTimer_Start(dev->trigger_timer_dev);
//}
