/******************************************************************************
 * @brief    OLED显示任务 - 显示串口收发信息
 *
 * 功能：
 * 1. 自动初始化OLED显示屏
 * 2. 显示系统状态信息
 * 3. 显示串口接收/发送的数据
 * 
 ******************************************************************************/
#include "oled_task.h"

char rx_display[MAX_DISPLAY_LEN + 1];
char tx_display[MAX_DISPLAY_LEN + 1];
uint32_t rx_count = 0;
uint32_t tx_count = 0;

/* 
 * @brief       OLED显示任务初始化
 */
void oled_task_init(void)
{
    /* 初始化OLED */
    OLED_Init();
    
    /* 清屏 */
    OLED_Clear();
    
    /* 显示标题 */
    OLED_ShowString(1, 1, "MusicSpectrum");
    OLED_ShowString(2, 1, "RX:");
    OLED_ShowString(3, 1, "TX:");
    OLED_ShowString(4, 1, "CNT:");
    
    /* 初始化显示缓冲 */
    memset(rx_display, ' ', MAX_DISPLAY_LEN);
    memset(tx_display, ' ', MAX_DISPLAY_LEN);
}

/* 
 * @brief       OLED显示任务处理
 * @note        每100ms刷新一次显示
 */
void oled_task_process(void)
{
    char buf[20];
    
    /* 显示接收数据（第2行，从第5列开始） */
    OLED_ShowString(2, 5, rx_display);
	/* 显示发送数据（第3行，从第5列开始） */
    OLED_ShowString(3, 5, tx_display);
	
	// [滚动逻辑] 把 1~15 搬移到 0~14
	memmove(rx_display, rx_display + 1, MAX_DISPLAY_LEN - 1);
	rx_display[MAX_DISPLAY_LEN - 1] = ' ';  // 最后一位补空格
	// [滚动逻辑] 把 1~15 搬移到 0~14
	memmove(tx_display, tx_display + 1, MAX_DISPLAY_LEN - 1);
	tx_display[MAX_DISPLAY_LEN - 1] = ' ';
    
    /* 显示收发计数（第4行） */
    snprintf(buf, sizeof(buf), "R:%03lu T:%03lu", 
             (unsigned long)(rx_count % 100), 
             (unsigned long)(tx_count % 100));
    OLED_ShowString(4, 5, buf);
}

/*******************************************************************************
 * 注册OLED模块到系统
 * - driver_init: 驱动层初始化（优先级2，在module_init之前）
 * - task_register: 注册为100ms周期任务
 ******************************************************************************/
driver_init("oled", oled_task_init);
task_register("oled", oled_task_process, 100);
