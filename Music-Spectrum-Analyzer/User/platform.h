/******************************************************************************
 * @brief    设备相关操作
 *
 * Copyright (c) 2020, <morro_luo@163.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs: 
 * Date           Author       Notes 
 *
 ******************************************************************************/

#ifndef _PLATFORM_DEVICE_H_
#define _PLATFORM_DEVICE_H_

#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "usart0.h"
#include "module.h"
#include "public.h"

#define SYS_TICK_INTERVAL                1              /*系统滴答时间(ms) */    

bool is_timeout(unsigned int start, unsigned int timeout);

#endif
