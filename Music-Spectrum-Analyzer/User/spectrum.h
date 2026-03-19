/******************************************************************************
 * @brief    音频频谱显示 (适配 1.69 寸 LCD，GD32F4xx)
 ******************************************************************************/
#ifndef _SPECTRUM_H_
#define _SPECTRUM_H_

#include "lcd_driver.h"
#include "audio_sample.h"
#include "module.h"
#include "cr2fft.h"
#include "public.h"
#include "cli.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NPT                    256    // FFT 采样点数
#define SAMPLE_RATE            15000  // 采样率 (Hz)，建议 16k~44k

/* 频谱显示参数 */
#define SPECTRUM_BAR_COUNT     40     // 谱柱数量 (240px / 6px = 40)
#define SPECTRUM_MAX_HEIGHT    LCD_H  // 屏幕最大高度 (280px)
#define BAR_WIDTH              5      // 单根谱柱宽度 (px)
#define BAR_GAP                1      // 谱柱间距 (px)

/* 调优参数 */
#define NOISE_GATE_THRESHOLD   45     // 静噪门限，无声时背景保持纯黑
#define BUOY_FALL_STEP         15     // 浮标下落步进 (px/10ms)
#define BUOY_HOVER_TIME        10     // 浮标悬停时间 (ms)

/* 颜色定义 */
#define COLOR_BAR_LOW      LCD_BLUE     // 谱柱主体色（蓝）
#define COLOR_BAR_HIGH     LCD_MAGENTA  // 谱柱高亮色（紫，幅度 > 200 时）
#define COLOR_PEAK         LCD_RED      // 浮标颜色（红）

/* 谱柱对象 */
typedef struct {
    unsigned int rise_timer;   // 上升计时器（保留备用）
    unsigned int fall_timer;   // 下落计时器
    int          value;        // 当前高度 (0 ~ 280)
    int          prev_value;   // 上一帧高度，用于脏区检测
} bar_obj_t;

/* 浮标对象 */
typedef struct {
    unsigned int hover_timer;  // 悬停计时器
    unsigned int fall_timer;   // 下落计时器
    int          value;        // 当前高度
    int          prev_value;   // 上一帧高度，用于脏区检测
} buoy_obj_t;

/* 频谱视图管理结构 */
typedef struct {
    unsigned int bar_fall_time;              // 谱柱下落间隔 (ms)
    unsigned int buoy_hover_time;            // 浮标悬停时间 (ms)
    unsigned int buoy_fall_time;             // 浮标下落间隔 (ms)
    bar_obj_t    bar[SPECTRUM_BAR_COUNT];    // 谱柱对象数组
    buoy_obj_t   buoy[SPECTRUM_BAR_COUNT];   // 浮标对象数组
    unsigned int power[SPECTRUM_BAR_COUNT];  // 当前帧各频段能量值
} spectrum_view_t;

void spectrum_config_set(spectrum_view_t *v);
void spectrum_config_get(spectrum_view_t *v);
unsigned int spectrum_get_fps(void);   // 查询实际渲染帧率

#endif
