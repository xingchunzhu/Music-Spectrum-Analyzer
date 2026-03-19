/******************************************************************************
 * @brief    LCD 驱动 (ST7789, SPI0, GD32F4xx)
 *
 * DMA 传输策略：
 *   - 命令/参数（SetWindow 等）：SPI 切换为 8bit 帧，CPU 轮询发送
 *   - 像素数据（大块）：SPI 切换为 16bit 帧，DMA 异步发送
 *
 * 16bit 帧模式优点：
 *   1. 字节序自动正确：SPI 硬件先发高字节，RGB565 无需软件交换
 *   2. DMA 效率翻倍：每次 DMA 传输 16bit（一个完整像素），减少传输次数
 *   3. CPU 无需拆字节，填充缓冲区直接赋 uint16_t
 *
 * DMA 路由（GD32F4xx 数据手册 DMA 通道映射表）：
 *   SPI0_TX → DMA1, CH3, PERIEN=011 (SUBPERI3)
 *   ADC0    → DMA1, CH0, PERIEN=000 (SUBPERI0) ← 已被音频采样占用，不冲突
 ******************************************************************************/
#include "lcd_driver.h"

/* =========================================================================
 * SPI 帧宽切换辅助（命令用 8bit，像素数据用 16bit）
 * ========================================================================= */

void spi_set_8bit(void)
{
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_TRANS));  // 等待上次传输完成
    spi_disable(SPI0);
    spi_i2s_data_frame_format_config(SPI0, SPI_FRAMESIZE_8BIT);
    spi_enable(SPI0);
}

void spi_set_16bit(void)
{
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_TRANS));  // 等待上次传输完成
    spi_disable(SPI0);
    spi_i2s_data_frame_format_config(SPI0, SPI_FRAMESIZE_16BIT);
    spi_enable(SPI0);
}

/* =========================================================================
 * SPI 底层（CPU 轮询，8bit 模式，用于命令/参数）
 * ========================================================================= */

static void LCD_W_Byte(uint8_t dat)
{
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_TBE) == RESET);
    spi_i2s_data_transmit(SPI0, dat);
    while (spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE) == RESET);
    spi_i2s_data_receive(SPI0);
}

static void LCD_Write_Cmd(uint8_t cmd)
{
    LCD_CS_CLR;
    LCD_DC_CLR;
    LCD_W_Byte(cmd);
    LCD_CS_SET;
}

static void LCD_Write_Data(uint8_t dat)
{
    LCD_CS_CLR;
    LCD_DC_SET;
    LCD_W_Byte(dat);
    LCD_CS_SET;
}

static void LCD_Write_Data16(uint16_t dat)
{
    LCD_CS_CLR;
    LCD_DC_SET;
    LCD_W_Byte(dat >> 8);
    LCD_W_Byte(dat);
    LCD_CS_SET;
}

/* =========================================================================
 * 窗口设置（0x2A/0x2B/0x2C），始终在 8bit 模式下执行
 * ========================================================================= */

void LCD_SetAddress(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    LCD_Write_Cmd(0x2A);
    LCD_Write_Data16(x1 + LCD_OFFSET_X);
    LCD_Write_Data16(x2 + LCD_OFFSET_X);

    LCD_Write_Cmd(0x2B);
    LCD_Write_Data16(y1 + LCD_OFFSET_Y);
    LCD_Write_Data16(y2 + LCD_OFFSET_Y);

    LCD_Write_Cmd(0x2C);  // 进入像素写入模式
}

/* =========================================================================
 * DMA 状态（volatile：中断回调写，主循环读）
 * ========================================================================= */

static volatile bool s_dma_busy = false;

/* =========================================================================
 * DMA 初始化 —— SPI0_TX: DMA1 CH3 SUBPERI3，16bit 宽度
 * ========================================================================= */

void LCD_DMA_Init(void)
{
    rcu_periph_clock_enable(RCU_DMA1);
    dma_deinit(LCD_DMA, LCD_DMA_CH);

    dma_single_data_parameter_struct dma_cfg;
    dma_single_data_para_struct_init(&dma_cfg);

    dma_cfg.periph_addr         = LCD_SPI_DR_ADDR;
    dma_cfg.periph_inc          = DMA_PERIPH_INCREASE_DISABLE;  // 外设地址固定
    dma_cfg.memory0_addr        = 0;                            // 运行时填充
    dma_cfg.memory_inc          = DMA_MEMORY_INCREASE_ENABLE;   // 内存地址递增
    dma_cfg.periph_memory_width = DMA_PERIPH_WIDTH_16BIT;       // 16bit/次，对应 RGB565
    dma_cfg.direction           = DMA_MEMORY_TO_PERIPH;
    dma_cfg.number              = 0;                            // 运行时填充
    dma_cfg.circular_mode       = DMA_CIRCULAR_MODE_DISABLE;
    dma_cfg.priority            = DMA_PRIORITY_HIGH;
    dma_single_data_mode_init(LCD_DMA, LCD_DMA_CH, &dma_cfg);

    dma_channel_subperipheral_select(LCD_DMA, LCD_DMA_CH, LCD_DMA_SUBPERI);

    // 传输完成中断，优先级低于 ADC DMA（ADC 用 1,1；LCD 用 2,2）
    dma_interrupt_enable(LCD_DMA, LCD_DMA_CH, DMA_INT_FTF);
    nvic_irq_enable(LCD_DMA_IRQn, 2, 2);
}

/* =========================================================================
 * DMA 传输完成中断
 * ========================================================================= */

void LCD_DMA_IRQHandler(void)
{
    if (dma_interrupt_flag_get(LCD_DMA, LCD_DMA_CH, DMA_INT_FLAG_FTF)) {
        dma_interrupt_flag_clear(LCD_DMA, LCD_DMA_CH, DMA_INT_FLAG_FTF);

        // 等待 SPI TX FIFO 彻底发完，再拉高 CS
        while (spi_i2s_flag_get(SPI0, SPI_FLAG_TRANS));

        // 关闭 SPI DMA 请求
        spi_dma_disable(SPI0, SPI_DMA_TRANSMIT);

        // 切回 8bit 模式，供下次 SetWindow 命令使用
        spi_set_8bit();

        LCD_CS_SET;
        s_dma_busy = false;
    }
}

/* =========================================================================
 * DMA 状态查询 / 等待
 * ========================================================================= */

bool LCD_DMA_Busy(void)
{
    return s_dma_busy;
}

void LCD_DMA_Wait(void)
{
    while (s_dma_busy);
}

/* =========================================================================
 * DMA 批量像素发送（16bit 帧，异步）
 *
 * @param x1,y1    窗口左上角
 * @param x2,y2    窗口右下角
 * @param buf      RGB565 缓冲区（必须为全局/静态地址）
 * @param n_pixels 像素数量（DMA 传输次数 = n_pixels，每次 16bit）
 * ========================================================================= */

void LCD_Fill_DMA(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2,
                  uint16_t *buf, uint32_t n_pixels)
{
    // 等待上一帧 DMA 完成（此时 SPI 已切回 8bit）
    LCD_DMA_Wait();

    // SetWindow：8bit 模式，CPU 发送命令和坐标参数
    LCD_SetAddress(x1, y1, x2, y2);

    // 切换 SPI 为 16bit 模式，准备发送像素流
    spi_set_16bit();

    // 拉低 CS，切换到数据模式，保持到 DMA 完成中断里才拉高
    LCD_CS_CLR;
    LCD_DC_SET;

    // 配置 DMA：内存地址和传输计数
    dma_channel_disable(LCD_DMA, LCD_DMA_CH);
    DMA_CHM0ADDR(LCD_DMA, LCD_DMA_CH) = (uint32_t)buf;
    DMA_CHCNT(LCD_DMA, LCD_DMA_CH)    = n_pixels;  // 16bit 模式下次数 = 像素数

    s_dma_busy = true;

    // 使能 SPI TX DMA 请求，启动传输
    spi_dma_enable(SPI0, SPI_DMA_TRANSMIT);
    dma_channel_enable(LCD_DMA, LCD_DMA_CH);
}

/* =========================================================================
 * 同步填充（CPU 轮询，8bit 模式，用于 LCD_Clear 等小面积操作）
 * ========================================================================= */

void LCD_Fill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color)
{
    // 确保 DMA 空闲且 SPI 处于 8bit 模式
    LCD_DMA_Wait();

    uint32_t size = (uint32_t)(x2 - x1 + 1) * (y2 - y1 + 1);
    LCD_SetAddress(x1, y1, x2, y2);
    LCD_CS_CLR;
    LCD_DC_SET;
    while (size--) {
        LCD_W_Byte(color >> 8);
        LCD_W_Byte(color);
    }
    LCD_CS_SET;
}

void LCD_Clear(uint16_t color)
{
    LCD_Fill(0, 0, LCD_W - 1, LCD_H - 1, color);
}

void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
    LCD_DMA_Wait();
    LCD_SetAddress(x, y, x, y);
    LCD_Write_Data16(color);
}

/* =========================================================================
 * LCD 初始化
 * ========================================================================= */

void LCD_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOD);
    rcu_periph_clock_enable(RCU_SPI0);

    // PA5(SCK), PA7(MOSI) 复用 AF5
    gpio_af_set(GPIOA, GPIO_AF_5, GPIO_PIN_5 | GPIO_PIN_7);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_5 | GPIO_PIN_7);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,
                            GPIO_PIN_5 | GPIO_PIN_7);

    // PB0(CS), PB1(DC), PB10(BLK) 输出
    gpio_mode_set(GPIOB, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE,
                  GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_10);
    gpio_output_options_set(GPIOB, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,
                            GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_10);

    // PD6(RST) 输出
    gpio_mode_set(GPIOD, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_6);
    gpio_output_options_set(GPIOD, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_6);

    LCD_CS_SET;
    LCD_BLK_SET;

    // SPI0 初始启动为 8bit 模式（命令阶段）
    spi_parameter_struct spi_cfg;
    spi_cfg.device_mode          = SPI_MASTER;
    spi_cfg.trans_mode           = SPI_TRANSMODE_FULLDUPLEX;
    spi_cfg.frame_size           = SPI_FRAMESIZE_8BIT;
    spi_cfg.nss                  = SPI_NSS_SOFT;
    spi_cfg.endian               = SPI_ENDIAN_MSB;
    spi_cfg.clock_polarity_phase = SPI_CK_PL_HIGH_PH_2EDGE;
    spi_cfg.prescale             = SPI_PSC_2;
    spi_init(SPI0, &spi_cfg);
    spi_enable(SPI0);

    // 初始化 LCD DMA（DMA1 CH3）
    LCD_DMA_Init();

    // ST7789 硬件复位
    LCD_RST_CLR; delay_1ms(50);
    LCD_RST_SET; delay_1ms(100);

    // ST7789 初始化序列
    LCD_Write_Cmd(0x11); delay_1ms(120);
    LCD_Write_Cmd(0x36); LCD_Write_Data(0x00);
    LCD_Write_Cmd(0x3A); LCD_Write_Data(0x05);       // RGB565
    LCD_Write_Cmd(0xB2);
        LCD_Write_Data(0x0C); LCD_Write_Data(0x0C);
        LCD_Write_Data(0x00); LCD_Write_Data(0x33); LCD_Write_Data(0x33);
    LCD_Write_Cmd(0xB7); LCD_Write_Data(0x35);
    LCD_Write_Cmd(0xBB); LCD_Write_Data(0x19);
    LCD_Write_Cmd(0xC0); LCD_Write_Data(0x2C);
    LCD_Write_Cmd(0xC2); LCD_Write_Data(0x01);
    LCD_Write_Cmd(0xC3); LCD_Write_Data(0x12);
    LCD_Write_Cmd(0xC4); LCD_Write_Data(0x20);
    LCD_Write_Cmd(0xC6); LCD_Write_Data(0x0F);
    LCD_Write_Cmd(0xD0); LCD_Write_Data(0xA4); LCD_Write_Data(0xA1);
    LCD_Write_Cmd(0x21);  // Display Inversion On
    LCD_Write_Cmd(0x29);  // Display On

    LCD_Clear(LCD_BLACK);
}
driver_init("lcd", LCD_Init);

/* =========================================================================
 * 频谱专用绘制（保留兼容接口）
 * ========================================================================= */

void LCD_DrawSpectrumColumn(uint16_t bar_index, uint16_t bar_height,
                             uint16_t peak_height,
                             uint16_t bar_color, uint16_t peak_color)
{
    #define _BAR_WIDTH  5
    #define _BAR_GAP    2
    #define _BAR_STEP   (_BAR_WIDTH + _BAR_GAP)

    uint16_t x_start = bar_index * _BAR_STEP;
    uint16_t x_end   = x_start + _BAR_WIDTH - 1;
    if (x_end >= LCD_W) return;

    uint16_t peak_y = LCD_H - peak_height;
    uint16_t bar_y  = LCD_H - bar_height;

    if (peak_y > 0)
        LCD_Fill(x_start, 0, x_end, peak_y - 1, LCD_BLACK);
    if (peak_height > 0)
        LCD_Fill(x_start, peak_y, x_end, peak_y + 2, peak_color);
    if (bar_y > (peak_y + 3))
        LCD_Fill(x_start, peak_y + 3, x_end, bar_y - 1, LCD_BLACK);
    if (bar_height > 0)
        LCD_Fill(x_start, bar_y, x_end, LCD_H - 1, bar_color);
}
