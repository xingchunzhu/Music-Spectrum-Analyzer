#ifndef __OLED_H
#define __OLED_H 

#include "gd32f4xx.h"
#include "stdlib.h"	

#ifndef u8
#define u8 uint8_t
#endif

#ifndef u16
#define u16 uint16_t
#endif

#ifndef u32
#define u32 uint32_t
#endif

#define SCL_PORT_RCC	rcu_periph_clock_enabel(RCU_GPIOB)
#define SCL_PORT			GPIOB

#define SDA_PORT_RCC	rcu_periph_clock_enabel(RCU_GPIOB)
#define SDA_PORT			GPIOB

//#define SDA_IN() 	0
//#define SDA_OUT() 0

//-----------------OLED端口定义---------------- 
#define OLED_SCL_Clr() gpio_bit_set(SCL_PORT,SCL_PIN)//SCL
#define OLED_SCL_Set() gpio_bit_reset(SCL_PORT,SCL_PIN)

#define OLED_SDA_Clr() gpio_bit_set(SDA_PORT,SDA_PIN)//DIN
#define OLED_SDA_Set() gpio_bit_reset(SDA_PORT,SDA_PIN)

//#define OLED_RES_Clr() GPIO_ResetBits(GPIOD,GPIO_Pin_4)//RES
//#define OLED_RES_Set() GPIO_SetBits(GPIOD,GPIO_Pin_4)


#define OLED_CMD  0	//写命令
#define OLED_DATA 1	//写数据

void OLED_Init(void);
void OLED_Clear(void);
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String);
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);

#endif
