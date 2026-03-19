/******************************************************************************
 * @brief    GD MCU 通用外设配置
 *
 *
 ******************************************************************************/
#ifndef __PUBLIC_H__
#define __PUBLIC_H__

#include "gd32f4xx.h"

void gpio_conf(rcu_periph_enum rcu_periph, uint32_t gpio_periph, uint32_t mode, uint32_t pull_up_down,
               uint32_t pin);

void exti_conf(uint8_t exti_port, uint8_t exti_pin, exti_line_enum linex,
				exti_mode_enum mode, exti_trig_type_enum trig_type, uint8_t nvic_irq, 
				uint8_t nvic_irq_pre_priority, uint8_t nvic_irq_sub_priority);

void timer_conf(rcu_periph_enum RCU_TIMERx, uint32_t TIMERx, uint32_t hz);

void usart_conf(rcu_periph_enum RCU_USARTx, uint32_t usart_periph, uint32_t baudrate, 
				uint8_t nvic_irq,  uint8_t nvic_irq_pre_priority,
                     uint8_t nvic_irq_sub_priority);

void wdog_conf(uint16_t Tout);

#endif
