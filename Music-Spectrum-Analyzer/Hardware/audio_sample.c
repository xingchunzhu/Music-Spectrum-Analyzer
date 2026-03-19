/******************************************************************************
 * @brief    音频数据采样管理
 ******************************************************************************/
#include "audio_sample.h"

audio_sampler_t sampler;

/*************************************************************
  * @brief  ADC配置(PA2)
  * @retval none
  ************************************************************/
static void adc_config(void)
{
	gpio_conf(RCU_GPIOA, GPIOA, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, GPIO_PIN_2);
	
	rcu_periph_clock_enable(RCU_ADC0);
	adc_deinit();
	adc_clock_config(ADC_ADCCK_PCLK2_DIV4);			// 21MHz
	
	adc_routine_channel_config(ADC0, 0, AUDIO_IN_CHN, ADC_SAMPLETIME_28);
	adc_resolution_config(ADC0, ADC_RESOLUTION_12B);
	adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);
	adc_channel_length_config(ADC0, ADC_ROUTINE_CHANNEL, 1);
	/////////// 模式配置
	adc_special_function_config(ADC0, ADC_SCAN_MODE, DISABLE);
	adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, DISABLE);
	
	adc_external_trigger_config(ADC0, ADC_ROUTINE_CHANNEL, EXTERNAL_TRIGGER_RISING);
	adc_external_trigger_source_config(ADC0, ADC_ROUTINE_CHANNEL, ADC_EXTTRIG_ROUTINE_T1_CH2);
	
	adc_dma_request_after_last_enable(ADC0);
	adc_dma_mode_enable(ADC0);
	adc_enable(ADC0);
}

/**
  * @brief  adm DMA传输配置(ADC0->ADC_DMA_STREAM, DMA1)
  * @retval none
  */ 
static void adc_dma_config(void)
{
	rcu_periph_clock_enable(RCU_DMA1);
	dma_deinit(DMA1, ADC_DMA_STREAM);
	
	dma_single_data_parameter_struct init_struct;
	dma_single_data_para_struct_init(&init_struct);
	init_struct.periph_addr = (uint32_t)(&ADC_RDATA(ADC0));
	init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
	init_struct.memory0_addr = (uint32_t)sampler.base;
	init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
	init_struct.periph_memory_width = DMA_PERIPH_WIDTH_16BIT;
	init_struct.direction = DMA_PERIPH_TO_MEMORY;
	init_struct.number = sampler.size;
	init_struct.circular_mode = DMA_CIRCULAR_MODE_ENABLE;
	init_struct.priority = DMA_PRIORITY_ULTRA_HIGH;
	dma_single_data_mode_init(DMA1, ADC_DMA_STREAM, &init_struct);
	dma_channel_subperipheral_select(DMA1, ADC_DMA_STREAM, DMA_SUBPERI0);
	
	dma_circulation_enable(DMA1, ADC_DMA_STREAM);
	dma_channel_enable(DMA1, ADC_DMA_STREAM);
	
	adc_calibration_enable(ADC0);
	delay_1ms(1);
	
	dma_interrupt_enable(DMA1, ADC_DMA_STREAM, DMA_INT_FTF);
	dma_flag_clear(DMA1, ADC_DMA_STREAM, DMA_FLAG_FTF);
	nvic_irq_enable(DMA1_Channel0_IRQn, 1, 1);
}

/*
 * @brief       ADC0 定时器触发(timer cc2)
 * @param[in]   rate - 触发频率(hz)
 * @return      none
 **/ 
static void adc_timer_config(uint32_t hz)
{
	float Period;
	uint32_t apb1 = rcu_clock_freq_get(CK_APB1);
	rcu_periph_clock_enable(RCU_TIMER1);
	timer_deinit(TIMER1);
	timer_parameter_struct initpara;
	timer_struct_para_init(&initpara);
	
	initpara.prescaler = 0;
	Period = apb1 / hz + 0.5;
	initpara.period = (uint32_t)Period - 1;    
    initpara.clockdivision = TIMER_CKDIV_DIV1;
    initpara.counterdirection = TIMER_COUNTER_UP;
    timer_init(TIMER1, &initpara);  
	
	timer_oc_parameter_struct ocpara;
	ocpara.outputstate = (uint16_t)TIMER_CCX_ENABLE;
	ocpara.ocpolarity = TIMER_OC_POLARITY_LOW;
	ocpara.ocidlestate = TIMER_OC_IDLE_STATE_LOW;
	timer_channel_output_config(TIMER1, TIMER_CH_2, &ocpara);
	timer_channel_output_mode_config(TIMER1, TIMER_CH_2, TIMER_OC_MODE_PWM0);
	timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, 20);
}

/* 
 * @brief       音频采样初始化
 * @param[in]   base - 数据基地址
 * @param[in]   size - 采样数据长度
 * @param[in]   rate - 采样频率(hz)
 * @return      none
 */
void audio_sample_Init(uint8_t *base, uint16_t size, uint16_t rate)
{
	sampler.base = base;
	sampler.size = size;
	
	adc_config();
	adc_dma_config();
	adc_timer_config(rate);
}

/* 
 * @brief       启动音频采样
 * @return      none
 */
void audio_sample_start(void)
{
	sampler.completed = false;
	
	adc_enable(ADC0);
	timer_enable(TIMER1);
}

/* 
 * @brief       判断是否采样完成
 * @return      bool
 */ 
bool audio_sample_completed(void)
{
	return sampler.completed;
}

/* 
 * @brief       停止音频采样
 * @return      none
 */ 
void audio_sample_stop(void)
{
	adc_disable(ADC0);
	timer_disable(TIMER1);
}

/* * 命令格式: 
 * audio start  -> 启动采样
 * audio stop   -> 停止采样
 * audio status -> 查看当前状态
 */
static int do_audio(struct cli_obj *o, int argc, char *argv[])
{
    // 1. 如果没有参数，打印帮助
    if (argc < 2) {
        o->print(o, "Usage: audio <start|stop|status>\r\n");
        return 0;
    }

    // 2. 解析第一个参数 argv[1]
    if (strcmp(argv[1], "start") == 0) {
        audio_sample_start();
        o->print(o, "Audio sample STARTED.\r\n");
    }
    else if (strcmp(argv[1], "stop") == 0) {
        audio_sample_stop();
        o->print(o, "Audio sample STOPPED.\r\n");
    }
    else if (strcmp(argv[1], "status") == 0) {
        bool is_done = audio_sample_completed();
        o->print(o, "Status: %s\r\n", is_done ? "Completed" : "Running/Idle");
        // 甚至可以打印前几个数据看看
        if (sampler.base != NULL) {
            o->print(o, "Data[0]: %d, Data[1]: %d\r\n", sampler.base[0], sampler.base[1]);
        }
    }
    else {
        o->print(o, "Unknown parameter: %s\r\n", argv[1]);
    }

    return 0;
}

/* 注册命令 "audio" */
cmd_register("audio", do_audio, "Control audio sampling module");
