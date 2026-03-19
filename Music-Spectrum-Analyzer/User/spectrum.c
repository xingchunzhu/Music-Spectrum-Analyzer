/******************************************************************************
 * @brief    音频频谱显示 - DMA 双缓冲 + 纵向裁剪渲染版
 *
 * 刷新率分析：
 *   SPI 42MHz，单列 5×280px 全列传输 = 533us，40列 = 21ms = 47 FPS 硬上限
 *   纵向裁剪后稳态单列约 30~80px，40列 = 1.5~4ms，理论 250~650 FPS
 *   实际受限于：脏列数量 × 单列耗时
 *
 * 关键修复（本版本）：
 *   1. task_register interval 改为 0 —— 让渲染任务以调度器最高频率运行
 *      之前 interval=15 直接把帧率硬限在 66 FPS
 *   2. 去除 LCD_Fill_DMA 内部的 LCD_DMA_Wait() 调用 —— 避免双重等待
 *      等待放在 spectrum_view_render 循环内，保证 CPU 与 DMA 真正并行
 ******************************************************************************/
#include "spectrum.h"

typedef struct {
    int            sample_rate_hz;
    unsigned short audio_data[NPT * 3];
    complex_t      input[NPT];
} signal_handler_t;

static signal_handler_t sig = {
    .sample_rate_hz = SAMPLE_RATE
};

/* 视图参数 */
static spectrum_view_t view = {
    .buoy_hover_time = 10,   // 浮标悬停时间 (ms)
    .buoy_fall_time  = 10,   // 浮标下落间隔 (ms)
    .bar_fall_time   = 10,   // 谱柱下落间隔 (ms)
};

/* -------------------------------------------------------------------------
 * 双缓冲区（必须是全局/静态，DMA 访问期间地址必须有效）
 * 每帧最多传输整列：BAR_WIDTH × SPECTRUM_MAX_HEIGHT 个像素
 * 纵向裁剪后实际传输远少于整列
 * ------------------------------------------------------------------------- */
static uint16_t s_col_buf[2][BAR_WIDTH * SPECTRUM_MAX_HEIGHT];
static uint8_t  s_buf_idx = 0;

/* -------------------------------------------------------------------------
 * 帧率统计（可通过 CLI 查询，或串口打印）
 * ------------------------------------------------------------------------- */
static unsigned int s_fps_count  = 0;   // 当前秒内帧计数
static unsigned int s_fps_last   = 0;   // 上一秒的帧数（= 实际 FPS）
static unsigned int s_fps_timer  = 0;   // 统计窗口起始 tick

unsigned int spectrum_get_fps(void) { return s_fps_last; }

static void spectrum_view_render(void);

/* 开机动画 - Sinc 函数曲线 */
static void show_logo(spectrum_view_t *v)
{
    unsigned int startup_delay = get_tick();
    int i;
    int width_mid = SPECTRUM_BAR_COUNT / 2;

    LCD_Clear(LCD_BLACK);
    for (i = 0; i < SPECTRUM_BAR_COUNT; i++) {
        if (i == width_mid)
            v->power[i] = SPECTRUM_MAX_HEIGHT;
        else {
            float x = (i - width_mid) * 0.45f;
            v->power[i] = (int)(32 * (sin(x) / x) + 32);
        }
    }
    spectrum_view_render();
    while (get_tick() - startup_delay < 1500) {}
}

static void spectrum_init(void)
{
    memset(&view, 0, sizeof(spectrum_view_t));

    show_logo(&view);
    LCD_Clear(LCD_BLACK);

    view.buoy_hover_time = 10;
    view.buoy_fall_time  = 10;
    view.bar_fall_time   = 10;

    s_fps_timer = get_tick();

    audio_sample_Init((uint8_t*)sig.audio_data, NPT * 3, sig.sample_rate_hz * 3);
    audio_sample_start();
}

static float InvSqrt(float x)
{
    float xhalf = 0.5f * x;
    int i = *(int*)&x;
    i = 0x5f3759df - (i >> 1);
    x = *(float*)&i;
    x = x * (1.5f - xhalf * x * x);
    return x;
}

void calc_power(spectrum_view_t *v, complex_t *input)
{
    int i, j;
    long long real, image;
    int power, max_power = 0;
    int power_table[SPECTRUM_BAR_COUNT];

    for (i = 0; i < SPECTRUM_BAR_COUNT; i++) {
        j = i + 6;
        real  = input[j].real;
        image = input[j].imag;
        power = (int)(1.0f / InvSqrt(real * real + image * image));
        power /= NPT;
        power_table[i] = power;
        if (power > max_power) max_power = power;
    }

    float factor = max_power >= 38 ? max_power / 38.0f : 1.0001f;
    for (i = 0; i < SPECTRUM_BAR_COUNT; i++) {
        power = (int)(power_table[i] / factor * 5);
        if (power > SPECTRUM_MAX_HEIGHT) power = SPECTRUM_MAX_HEIGHT;
        v->power[i] = power;
    }
}

static void spectrum_process(void)
{
    int i;
    if (audio_sample_completed()) {
        for (i = 0; i < NPT; i++) {
            unsigned short val = (sig.audio_data[3*i] +
                                  sig.audio_data[3*i+1] +
                                  sig.audio_data[3*i+2]) / 3;
            sig.input[i].real = val;
			sig.input[i].imag  = 0;
        }
        audio_sample_start();
        cr2_fft(sig.input, NPT);
        calc_power(&view, sig.input);
    }
}

/**
 * @brief  频谱渲染 - DMA 双缓冲 + 纵向裁剪
 *
 * 执行流程（每列）：
 *   ① 计算逻辑值（bar/buoy）
 *   ② 脏区检测，未变化列跳过
 *   ③ 等待上一列 DMA 完成（通常已完成，0等待）
 *   ④ 切换缓冲区，CPU 填充裁剪区间像素
 *   ⑤ 启动新 DMA（异步返回），CPU 立即处理下一列
 *
 * 纵向裁剪：
 *   只传输 [clip_top, clip_bot] 行区间（前后帧 bar_top/peak_y 变化的并集）
 *   稳态下传输量约为整列的 1/5~1/10，帧率数倍提升
 */
static void spectrum_view_render(void)
{
    int i;
    spectrum_view_t *v = &view;
    bar_obj_t  *bar;
    buoy_obj_t *buoy;

    for (i = 0; i < SPECTRUM_BAR_COUNT; i++) {
        bar  = &v->bar[i];
        buoy = &v->buoy[i];

        // 谱柱：瞬间跳变
        bar->value = v->power[i];

        // 浮标逻辑
        if (bar->value != buoy->value) {
            if (bar->value > buoy->value) {
                buoy->value       = bar->value;
                buoy->hover_timer = get_tick();
            }
            if (is_timeout(buoy->hover_timer, v->buoy_hover_time)) {
                if (is_timeout(buoy->fall_timer, v->buoy_fall_time)) {
                    buoy->value -= 8;
                    if (buoy->value < 0) buoy->value = 0;
                    buoy->fall_timer = get_tick();
                }
            }
        }

        // 脏区检测
        if (bar->value == bar->prev_value && buoy->value == buoy->prev_value)
            continue;

        // 保存旧值用于纵向裁剪区间计算
        int old_bar  = bar->prev_value;
        int old_buoy = buoy->prev_value;
        bar->prev_value  = bar->value;
        buoy->prev_value = buoy->value;

        // 等待上一列 DMA 完成，切换缓冲区
        LCD_DMA_Wait();
        s_buf_idx ^= 1;
        uint16_t *buf = s_col_buf[s_buf_idx];

        // ------------------------------------------------------------------
        // 纵向裁剪：计算本帧与上帧颜色边界的并集区间 [clip_top, clip_bot]
        // ------------------------------------------------------------------
        int bar_top      = SPECTRUM_MAX_HEIGHT - bar->value;
        int bar_top_prev = SPECTRUM_MAX_HEIGHT - old_bar;
        int peak_y       = (buoy->value > 0) ? (SPECTRUM_MAX_HEIGHT - buoy->value) : SPECTRUM_MAX_HEIGHT;
        int peak_y_prev  = (old_buoy    > 0) ? (SPECTRUM_MAX_HEIGHT - old_buoy)    : SPECTRUM_MAX_HEIGHT;

        // clip_top = 四个边界的最小值
        int clip_top = bar_top;
        if (bar_top_prev < clip_top) clip_top = bar_top_prev;
        if (peak_y       < clip_top) clip_top = peak_y;
        if (peak_y_prev  < clip_top) clip_top = peak_y_prev;
        if (clip_top < 0) clip_top = 0;

        // clip_bot = 四个边界的最大值 + 3px（浮标高度余量）
        int clip_bot = bar_top;
        if (bar_top_prev  > clip_bot) clip_bot = bar_top_prev;
        if (peak_y   + 3  > clip_bot) clip_bot = peak_y   + 3;
        if (peak_y_prev+3 > clip_bot) clip_bot = peak_y_prev + 3;
        if (clip_bot >= SPECTRUM_MAX_HEIGHT) clip_bot = SPECTRUM_MAX_HEIGHT - 1;

        uint16_t bar_color = (bar->value > 200) ? COLOR_BAR_HIGH : COLOR_BAR_LOW;

        // 填充裁剪区间像素
        uint32_t px = 0;
        int y, c;
        for (y = clip_top; y <= clip_bot; y++) {
            uint16_t color;
            if (y == peak_y || y == peak_y + 1)
                color = COLOR_PEAK;
            else if (y < bar_top)
                color = LCD_BLACK;
            else
                color = bar_color;
            for (c = 0; c < BAR_WIDTH; c++) buf[px++] = color;
        }

        // 启动 DMA（异步，立即返回处理下一列）
        uint16_t x_start  = i * (BAR_WIDTH + BAR_GAP);
        uint16_t x_end    = x_start + BAR_WIDTH - 1;
        uint32_t n_pixels = (uint32_t)(clip_bot - clip_top + 1) * BAR_WIDTH;
        LCD_Fill_DMA(x_start, (uint16_t)clip_top, x_end, (uint16_t)clip_bot,
                     buf, n_pixels);
    }

    // 等待最后一列 DMA 完成
    LCD_DMA_Wait();

    // 帧率统计：每 1000ms 刷新一次
    s_fps_count++;
    if (get_tick() - s_fps_timer >= 1000) {
        s_fps_last  = s_fps_count;
        s_fps_count = 0;
        s_fps_timer = get_tick();
    }
}

void spectrum_config_set(spectrum_view_t *v) { view = *v; }
void spectrum_config_get(spectrum_view_t *v) { *v = view; }

/* -------------------------------------------------------------------------
 * CLI 命令：fps —— 向串口打印当前渲染帧率
 *
 * 用法：
 *   fps          打印当前每秒渲染帧数
 *
 * 示例输出：
 *   Render FPS: 312
 * ------------------------------------------------------------------------- */
static int do_fps(struct cli_obj *o, int argc, char *argv[])
{
    o->print(o, "Render FPS: %u\r\n", spectrum_get_fps());
    return 0;
}
cmd_register("fps", do_fps, "Print spectrum render FPS");

module_init("spectrum", spectrum_init);
task_register("spectrum_task",  spectrum_process,     0);
task_register("spectrum_rende", spectrum_view_render, 0);
