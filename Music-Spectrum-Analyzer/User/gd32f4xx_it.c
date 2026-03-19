/*!
    \file    gd32f4xx_it.c
    \brief   interrupt service routines

    \version 2024-01-15, V3.2.0, firmware for GD32F4xx
*/

/*
    Copyright (c) 2024, GigaDevice Semiconductor Inc.

    Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
       list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice,
       this list of conditions and the following disclaimer in the documentation
       and/or other materials provided with the distribution.
    3. Neither the name of the copyright holder nor the names of its contributors
       may be used to endorse or promote products derived from this software without
       specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
OF SUCH DAMAGE.
*/

#include "gd32f4xx_it.h"
#include "main.h"
#include "systick.h"
#include "module.h"
#include "usart0.h"
#include "oled_task.h"
#include "audio_sample.h"

#define SYS_TICK_INTERVAL                1              /*系统滴答时间(ms) */ 

/**
  * @brief  DMA1 传输完成中断处理 
  * @retval none
  */
void DMA1_Channel0_IRQHandler(void)
{
	if (dma_flag_get(DMA1, ADC_DMA_STREAM, DMA_FLAG_FTF) == SET) {
		dma_flag_clear(DMA1, ADC_DMA_STREAM, DMA_FLAG_FTF);
		sampler.completed = true;
		audio_sample_stop();
	}
}

/*
 * @brief	    串口0收发中断
 * @param[in]   none
 * @return 	    none
 */
 void USART0_IRQHandler(void)
 {
	 uint8_t data;
    
    /* 接收中断 - 接收到一个字节数据 */
    if(usart_interrupt_flag_get(USART0, USART_INT_FLAG_RBNE) != RESET) {
        data = usart_data_receive(USART0);
        /* 存入接收缓冲区 */
        ring_buf_put(&rbrecv, &data, 1);
		// [滚动逻辑] 把 1~15 搬移到 0~14
		memmove(rx_display, &rx_display[1], MAX_DISPLAY_LEN - 1);
        
        if (data >= 0x20 && data <= 0x7E) {
			rx_display[MAX_DISPLAY_LEN - 1] = data;  // 新字符从右侧进入
		} else {
			rx_display[MAX_DISPLAY_LEN - 1] = '.';
		}
		rx_display[MAX_DISPLAY_LEN] = '\0';
		rx_count++;
    }
    
    /* 发送缓冲区空中断 - 可以发送下一个字节 */
    if(usart_interrupt_flag_get(USART0, USART_INT_FLAG_TBE) != RESET) {
        if(ring_buf_get(&rbsend, &data, 1) > 0) {
            usart_data_transmit(USART0, data);
			// [滚动逻辑] 把 1~15 搬移到 0~14
			memmove(tx_display, &tx_display[1], MAX_DISPLAY_LEN - 1);
			
			if (data >= 0x20 && data <= 0x7E) {
				tx_display[MAX_DISPLAY_LEN - 1] = data;
			} else {
				tx_display[MAX_DISPLAY_LEN - 1] = '.';
			}
			tx_display[MAX_DISPLAY_LEN] = '\0';
			tx_count++;
        } else {
            /* 发送缓冲区空了，关闭发送中断 */
            usart_interrupt_disable(USART0, USART_INT_TBE);
        }
    }
    
    /* IDLE 空闲中断（可选）- 一帧数据接收完成 */
    if(usart_interrupt_flag_get(USART0, USART_INT_FLAG_IDLE) != RESET) {
        /* 清除IDLE标志 */
        usart_data_receive(USART0);
    }
 }

/*
 * @brief	   系统滴答中断
 * @param[in]  none
 * @return 	   none
 */
void SysTick_Handler(void)
{
    systick_increase(SYS_TICK_INTERVAL);
}

/*!
    \brief      this function handles NMI exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void NMI_Handler(void)
{
    /* if NMI exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles HardFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void HardFault_Handler(void)
{
    /* if Hard Fault exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles MemManage exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void MemManage_Handler(void)
{
    /* if Memory Manage exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles BusFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void BusFault_Handler(void)
{
    /* if Bus Fault exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles UsageFault exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void UsageFault_Handler(void)
{
    /* if Usage Fault exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles SVC exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void SVC_Handler(void)
{
    /* if SVC exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles DebugMon exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void DebugMon_Handler(void)
{
    /* if DebugMon exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief      this function handles PendSV exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
void PendSV_Handler(void)
{
    /* if PendSV exception occurs, go to infinite loop */
    while(1) {
    }
}

/*!
    \brief    this function handles SysTick exception
    \param[in]  none
    \param[out] none
    \retval     none
*/
//void SysTick_Handler(void)
//{
//    delay_decrement();
//}
