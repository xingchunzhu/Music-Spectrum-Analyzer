#include "LED.h"

void LED_Init(void)
{	// GPIO PB2
	rcu_periph_clock_enable(RCU_GPIOB);
    gpio_mode_set(GPIOB, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, GPIO_PIN_2);
	gpio_output_options_set(GPIOB, GPIO_OTYPE_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_2);
}

void LED_ON(void)
{
	gpio_bit_set(RCU_GPIOB, GPIO_PIN_2);
}

void LED_OFF(void)
{
	gpio_bit_reset(RCU_GPIOB, GPIO_PIN_2);
}
