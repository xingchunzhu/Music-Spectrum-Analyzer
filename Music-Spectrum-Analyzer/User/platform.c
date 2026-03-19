/******************************************************************************
 * @brief    平台相关初始化
 *
 * Copyright (c) 2020, <morro_luo@163.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 ******************************************************************************/

#include "platform.h"


/*
 * @brief	   重定向printf
 */
int fputc(int c, FILE *f)
{       
    usart0.write(&c, 1);
    while (usart0.tx_isfull()) {}                           //防止丢LOG
    return c;
}


/*
 * @brief	   硬件驱动初始化
 * @param[in]   none
 * @return 	   none
 */
static void bsp_init(void)
{    
    nvic_priority_group_set(NVIC_PRIGROUP_PRE2_SUB2);  
    usart0.Init(115200);
    SystemCoreClockUpdate();
 	SysTick_Config(SystemCoreClock / (1000 / SYS_TICK_INTERVAL));   //配置系统时钟
	NVIC_SetPriority(SysTick_IRQn, 0); 
    
	wdog_conf(5000);                                      //初始化看门狗
}system_init("bsp", bsp_init); 



/*
 * @brief	   喂狗任务
 */
static void wdog_task(void)
{
    fwdgt_counter_reload();
}task_register("dog", wdog_task, 1000); 

