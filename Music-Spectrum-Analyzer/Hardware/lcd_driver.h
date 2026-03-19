/******************************************************************************
 * @brief    LCD 驱动 (ST7789, SPI0, GD32F4xx)
 *           新增 SPI DMA 发送支持，用于频谱整列批量传输
 ******************************************************************************/
#ifndef __LCD_DRIVER_H
#define __LCD_DRIVER_H

#include "gd32f4xx.h"
#include "systick.h"
#include "module.h"
#include <stdbool.h>

/* 屏幕参数 */
#define LCD_W        240
#define LCD_H        280
#define LCD_OFFSET_X 0
#define LCD_OFFSET_Y 20   // ST7789 240x280 在 240x320 RAM 中的偏移

/* 颜色定义 (RGB565) */
#define LCD_WHITE   0xFFFF
#define LCD_BLACK   0x0000
#define LCD_BLUE    0x001F
#define LCD_BRED    0XF81F
#define LCD_GRED    0XFFE0
#define LCD_GBLUE   0X07FF
#define LCD_RED     0xF800
#define LCD_MAGENTA 0xF81F
#define LCD_GREEN   0x07E0
#define LCD_CYAN    0x7FFF
#define LCD_YELLOW  0xFFE0
#define LCD_BROWN   0XBC40
#define LCD_BRRED   0XFC07
#define LCD_GRAY    0X8430

/* 兼容旧宏 */
#define LED_COLOR_RED    LCD_RED
#define LED_COLOR_GREEN  LCD_GREEN
#define LED_COLOR_YELLOW LCD_YELLOW
#define LED_COLOR_BLACK  LCD_BLACK

/* GPIO 控制宏 */
#define LCD_CS_CLR  gpio_bit_reset(GPIOB, GPIO_PIN_0)
#define LCD_CS_SET  gpio_bit_set(GPIOB,   GPIO_PIN_0)
#define LCD_DC_CLR  gpio_bit_reset(GPIOB, GPIO_PIN_1)  // 命令模式
#define LCD_DC_SET  gpio_bit_set(GPIOB,   GPIO_PIN_1)  // 数据模式
#define LCD_RST_CLR gpio_bit_reset(GPIOD, GPIO_PIN_6)
#define LCD_RST_SET gpio_bit_set(GPIOD,   GPIO_PIN_6)
#define LCD_BLK_CLR gpio_bit_reset(GPIOB, GPIO_PIN_10)
#define LCD_BLK_SET gpio_bit_set(GPIOB,   GPIO_PIN_10)

/* -----------------------------------------------------------------------
 * DMA 配置参数（依据 GD32F4xx 数据手册 DMA 通道映射表）
 *   SPI0_TX -> DMA1, CH3, PERIEN=011 (SUBPERI3)
 *   SPI0_RX -> DMA1, CH2, PERIEN=011 (SUBPERI3)
 *   ADC0    -> DMA1, CH0, PERIEN=000 (SUBPERI0)  ← 已被音频采样占用，不冲突
 *   传输完成中断: DMA1_Channel3_IRQn
 *
 * 帧宽策略：
 *   命令/参数（SetWindow）→ SPI 8bit，CPU 轮询
 *   像素数据（大块写入）  → SPI 16bit + DMA，字节序自动正确，效率翻倍
 * ----------------------------------------------------------------------- */
#define LCD_DMA             DMA1
#define LCD_DMA_CH          DMA_CH3
#define LCD_DMA_SUBPERI     DMA_SUBPERI3
#define LCD_DMA_IRQn        DMA1_Channel3_IRQn
#define LCD_DMA_IRQHandler  DMA1_Channel3_IRQHandler
/* SPI0 数据寄存器地址 (GD32F4xx: SPI0 基址 0x40013000，DR 偏移 0x0C) */
#define LCD_SPI_DR_ADDR     ((uint32_t)(&SPI_DATA(SPI0)))

/* 双缓冲区大小：频谱单列 = BAR_WIDTH(5) × LCD_H(280) 个像素 */
#define LCD_DMA_BUF_PIXELS  (5 * 280)
#define LCD_DMA_BUF_BYTES   (LCD_DMA_BUF_PIXELS * 2)

/* -----------------------------------------------------------------------
 * 基础接口
 * ----------------------------------------------------------------------- */
 void spi_set_8bit(void);
void spi_set_16bit(void);
void LCD_Init(void);
void LCD_Clear(uint16_t color);
void LCD_Fill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color);
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
void LCD_SetAddress(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);

/* -----------------------------------------------------------------------
 * DMA 批量传输接口
 *
 * LCD_DMA_Init()
 *   在 LCD_Init() 内调用，初始化 DMA1 CH3，无需外部调用。
 *
 * LCD_Fill_DMA(x1, y1, x2, y2, buf, n)
 *   设置窗口后，通过 DMA 将 buf 中 n 个 RGB565 像素异步发送到 LCD。
 *   发送期间 CPU 可执行其他工作（FFT/AGC）。
 *   调用前须保证上一次 DMA 已完成（用 LCD_DMA_Busy() 检查）。
 *
 * LCD_DMA_Busy()
 *   返回 true  表示 DMA 正在传输，不可覆盖缓冲区。
 *   返回 false 表示传输完成，缓冲区可以安全写入。
 *
 * LCD_DMA_Wait()
 *   阻塞等待当前 DMA 传输完成（最坏情况 < 0.7ms/列）。
 * ----------------------------------------------------------------------- */
void LCD_DMA_Init(void);
void LCD_Fill_DMA(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2,
                  uint16_t *buf, uint32_t n_pixels);
bool LCD_DMA_Busy(void);
void LCD_DMA_Wait(void);

/* 频谱专用绘制函数（保留兼容） */
void LCD_DrawSpectrumColumn(uint16_t bar_index, uint16_t bar_height,
                             uint16_t peak_height,
                             uint16_t bar_color, uint16_t peak_color);

#endif /* __LCD_DRIVER_H */
