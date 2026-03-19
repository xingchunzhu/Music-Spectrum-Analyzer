#include "gd32f4xx.h"
#include "systick.h"
#include <stdio.h>
#include "main.h"
#include "module.h"

int main(void)
{
//	// 系统滴答定时器配置（必须存在）
//    systick_config();
	module_task_init();
	
	while(1) {
		module_task_process();	
	}
}
