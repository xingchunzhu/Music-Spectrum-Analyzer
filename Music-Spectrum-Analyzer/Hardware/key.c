#include "key.h"

void Key_Init(void)
{	// GPIO PC0 PC1
	rcu_periph_clock_enable(RCU_GPIOC);
    gpio_mode_set(GPIOC, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, GPIO_PIN_0);
	gpio_mode_set(GPIOC, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, GPIO_PIN_1);
}

uint8_t Key_GetNum(void)
{
	uint8_t KeyNum = 0;
    if (gpio_input_bit_get(GPIOC, GPIO_PIN_0) == RESET)
    {
        // 2. 消抖延时
        delay_1ms(20);
        
        // 3. 再次确认是否真的按下了
        if (gpio_input_bit_get(GPIOC, GPIO_PIN_0) == RESET)
        {
            KeyNum = 1; // 标记按键有效
            
            // ==========================================
            // 死循环等待，直到松开按键！
            // 只要引脚还是高电平，就卡在这里不往下走
            // ==========================================
            while (gpio_input_bit_get(GPIOC, GPIO_PIN_0) == RESET);
        }
    }
	else if (gpio_input_bit_get(GPIOC, GPIO_PIN_1) == RESET)
    {
        delay_1ms(20); // 消抖
		
        if (gpio_input_bit_get(GPIOC, GPIO_PIN_1) == RESET)
        {
            KeyNum = 2; // 【修正】这里必须赋值 2，否则 main 函数无法识别
            
            // 【修正】等待 PC1 松开，而不是 PA1
            while (gpio_input_bit_get(GPIOC, GPIO_PIN_1) == RESET);
        }
    }
    
    return KeyNum;
}
