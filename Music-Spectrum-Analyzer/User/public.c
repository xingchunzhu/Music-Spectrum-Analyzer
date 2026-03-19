/******************************************************************************
 * @brief    GD MCU 通用外设配置
 *
 * Copyright (c) 2019, <morro_luo@163.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 ******************************************************************************/
#include "public.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* 
 * @brief       GPIO配置
 * @return      none
 */ 
void gpio_conf(rcu_periph_enum rcu_periph, uint32_t gpio_periph, uint32_t mode, uint32_t pull_up_down,
               uint32_t pin)
{
    rcu_periph_clock_enable(rcu_periph);
    gpio_mode_set(gpio_periph, mode, pull_up_down, pin);
}

/* 
 * @brief       外部中断配置
 * @param[in]   - exti_port: 指定EXTI使用的GPIO端口
		\arg        EXTI_SOURCE_GPIOx(x = A,B,C,D,E,F,G,H,I): EXTI GPIO port
 * @\param[in]  exti_pin: 指定EXTI引脚
		\arg        EXTI_SOURCE_PINx(x = 0..15): EXTI GPIO pin
 * @param[in]  	linex: EXTI 线路编号，参见 exti_line_enum
		\arg        EXTI_x (x=0..22): EXTI line x
 * @param[in]  	模式：中断模式或事件模式，请参阅 exti_mode_enum
		\arg        EXTI_INTERRUPT：中断模式
		\arg        EXTI_EVENT：事件模式
 * @param[in]   trig_type: 中断触发类型，参见 exti_trig_type_enum
		\arg        EXTI_TRIG_RISING：上升沿触发
		\arg        EXTI_TRIG_FALLING：下降沿触发
		\arg        EXTI_TRIG_BOTH：上升沿与下降沿触发
		\arg        EXTI_TRIG_NONE：无上升沿或下降沿触发
 * @param[in]  nvic_irq: NVIC中断请求，详见IRQn_Type
 * @param[in]  nvic_irq_pre_priority: 需要设置的优先级
 * @param[in]  nvic_irq_sub_priority: 需要设置的次要优先级
 * @return      none
 */
void exti_conf(uint8_t exti_port, uint8_t exti_pin, exti_line_enum linex,
				exti_mode_enum mode, exti_trig_type_enum trig_type, uint8_t nvic_irq,
				uint8_t nvic_irq_pre_priority, uint8_t nvic_irq_sub_priority)
{
	rcu_periph_clock_enable(RCU_SYSCFG);
    syscfg_exti_line_config(exti_port, exti_pin);								// 外部中断源
	exti_init(linex, mode, trig_type);											// 触发沿选择
	nvic_irq_enable(nvic_irq, nvic_irq_pre_priority, nvic_irq_sub_priority);	// 设置抢占和响应优先级
	exti_interrupt_enable(linex);												// 外部中断通道linex开启
	exti_interrupt_flag_clear(linex);											// 清理外部中断的flag标记全新开始
}

/* 
 * @brief       定时器配置
 * @param[in]	- RCU_TIMERx		定时器时钟
 * @param[in]   - TIMERx       		定时器
 * @param[in]   - hz         		计数频率(max:1Mhz)
 * @return      none
 */
void timer_conf(rcu_periph_enum RCU_TIMERx, uint32_t TIMERx, uint32_t hz)
{
    timer_parameter_struct initpara;
	timer_struct_para_init(&initpara);
    float Period;
	uint32_t apb1 = rcu_clock_freq_get(CK_APB1);
	uint32_t apb2 = rcu_clock_freq_get(CK_APB2);
    rcu_periph_clock_enable(RCU_TIMERx);
    timer_deinit(TIMERx); 
    /* Time base configuration */
    initpara.prescaler = 24 - 1;
    if (TIMERx == TIMER0 || TIMERx == TIMER7 || TIMERx == TIMER8 || 
        TIMERx == TIMER9|| TIMERx == TIMER10)
        Period = (float)(apb2 / (hz * 24.0) + 0.5);     
    else 
        Period = (float)(apb1 / (hz * 24.0 * 2) + 0.5);   

    initpara.period = (uint32_t)Period - 1;    
    initpara.clockdivision = TIMER_CKDIV_DIV1;
    initpara.counterdirection = TIMER_COUNTER_UP;
    timer_init(TIMERx, &initpara);  
	timer_enable(TIMERx);	
}

/* 
 * @brief       串口配置
 * @param[in]   - RCU_USARTx 		串口时钟(x = 0, 1, 2, 5)
 * @param[in]   - usart_periph      串口号(USART[0,1,2,5])
 * @param[in]   - baudrate   		波特率
 * @param[in]   - nvic_irq			NVIC中断请求，详见IRQn_Type
 * @param[in]   - nvic_irq_pre_priority		需要设置的优先级
 * @param[in]   - nvic_irq_sub_priority		需要设置的次要优先级
 * @return      none
 */
void usart_conf(rcu_periph_enum RCU_USARTx, uint32_t usart_periph, uint32_t baudrate, 
				uint8_t nvic_irq,  uint8_t nvic_irq_pre_priority,
                     uint8_t nvic_irq_sub_priority)
{
	rcu_periph_clock_enable(RCU_USARTx);
    usart_deinit(usart_periph);
    usart_baudrate_set(usart_periph, baudrate);  
    usart_parity_config(usart_periph, USART_PM_NONE);
    usart_word_length_set(usart_periph, USART_WL_8BIT);
    usart_stop_bit_set(usart_periph, USART_STB_1BIT);
	usart_data_first_config(usart_periph, USART_MSBF_LSB);
    usart_transmit_config(usart_periph, USART_TRANSMIT_ENABLE);
    usart_receive_config(usart_periph, USART_RECEIVE_ENABLE);
	
    nvic_irq_enable(nvic_irq, nvic_irq_pre_priority, nvic_irq_sub_priority);
    usart_interrupt_enable(usart_periph, USART_INT_RBNE);
 	usart_interrupt_enable(usart_periph, USART_INT_IDLE);

	usart_enable(usart_periph);      

}

/* 
 * @brief       看门狗配置
 * @param[in]   Tout  - 喂狗超时时间(ms)
 * @return      none
 */
void wdog_conf(uint16_t Tout)
{
    fwdgt_write_enable();

    fwdgt_prescaler_value_config(FWDGT_PSC_DIV256);
    //IRC = 32 Khz
    fwdgt_reload_value_config(Tout * 32 / 256);

    fwdgt_counter_reload();

    fwdgt_enable();
}
