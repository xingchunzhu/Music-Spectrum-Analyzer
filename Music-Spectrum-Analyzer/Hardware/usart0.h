#ifndef __USART0_H__
#define __USART0_H__

#include "gd32f4xx.h"
#include "ringbuffer.h"

#define RXBUF_SIZE		 256
#define TXBUF_SIZE		 1024

static unsigned char rxbuf[RXBUF_SIZE];         /*接收缓冲区 */
static unsigned char txbuf[TXBUF_SIZE];         /*发送缓冲区 */
extern ring_buf_t rbsend, rbrecv;		// 收发缓冲区管理

/*接口声明 --------------------------------------------------------------------*/
typedef struct {
	void (*Init)(int32_t baudrate);
	uint8_t (*write)(const void *buf, uint16_t len);
	uint8_t (*read)(void *buf, uint16_t len);
	bool (*tx_isfull)(void);                                    /*发送缓冲区满*/
    bool (*rx_isempty)(void);                                   /*接收缓冲区空*/
}usart0_t;

extern const usart0_t usart0;

#endif
