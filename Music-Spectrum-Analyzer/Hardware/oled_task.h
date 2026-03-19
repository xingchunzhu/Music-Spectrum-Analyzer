#ifndef __OLED_TASK_H__
#define __OLED_TASK_H__

#include "module.h"
#include "OLED.h"
#include "ringbuffer.h"
#include <stdio.h>
#include <string.h>

/* 显示缓冲区 */
#define MAX_DISPLAY_LEN  12

extern char rx_display[MAX_DISPLAY_LEN + 1];   /* 接收数据显示 */
extern char tx_display[MAX_DISPLAY_LEN + 1];   /* 发送数据显示 */
extern uint32_t rx_count;                   /* 接收计数 */
extern uint32_t tx_count;                   /* 发送计数 */

/* 外部访问的环形缓冲区（在usart0.c中定义，需要添加extern声明） */
extern ring_buf_t rbrecv;

/* 任务初始化 */
void oled_task_init(void);

/* 任务处理函数 */
void oled_task_process(void);

#endif
