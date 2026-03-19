/******************************************************************************
 * @brief    音频数据采样管理
 ******************************************************************************/
 #ifndef __AUDIO_SAMPLE_H__
 #define __AUDIO_SAMPLE_H__
 
 #include "public.h"
 #include "systick.h"
 #include <stdbool.h>
 #include "cli.h"
 #include <string.h>
 
 #define AUDIO_IN_CHN		ADC_CHANNEL_2
 #define ADC_DMA_STREAM		DMA_CH0
 
 /*音频数据采样器 -------------------------------------------------------------*/
typedef struct {
    bool        completed;                                //本次采样完成标志
    uint8_t		*base;                                    //数据基地址
    uint16_t    size;                                     //采样数据长度
    uint16_t    rate;                                     //采样频率
}audio_sampler_t;
 
extern audio_sampler_t sampler;

/* 
 * @brief       音频采样初始化
 * @param[in]   base - 数据基地址
 * @param[in]   size - 采样数据长度
 * @param[in]   rate - 采样频率(hz)
 * @return      none
 */
void audio_sample_Init(uint8_t *base, uint16_t size, uint16_t rate);

/* 
 * @brief       启动音频采样
 * @return      none
 */
void audio_sample_start(void);

/* 
 * @brief       判断是否采样完成
 * @return      bool
 */ 
bool audio_sample_completed(void);

/* 
 * @brief       停止音频采样
 * @return      none
 */ 
void audio_sample_stop(void);
 
#endif
