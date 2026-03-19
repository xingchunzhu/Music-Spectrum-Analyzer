#include "usart0.h"

#if (RXBUF_SIZE & (RXBUF_SIZE - 1)) != 0 
    #error "RXBUF_SIZE must be power of 2!"
#endif

#if (TXBUF_SIZE & (TXBUF_SIZE - 1)) != 0 
    #error "RXBUF_SIZE must be power of 2!"
#endif

ring_buf_t rbsend, rbrecv;

/*
 * @brief	    串口初始化
 * @param[in]   baudrate - 波特率
 * @return 	    none
 */
static void usart_Init(int32_t baudrate)
{
	/*初始化环形缓冲区 */
	ring_buf_init(&rbsend, txbuf, sizeof(txbuf));
	ring_buf_init(&rbrecv, rxbuf, sizeof(rxbuf));
	
	// PA9 TX, PA10 RX
	rcu_periph_clock_enable(RCU_GPIOA);
	gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO_PIN_9 | GPIO_PIN_10);
	gpio_af_set(GPIOA, GPIO_AF_7, GPIO_PIN_9 | GPIO_PIN_10);
	
	// usart0
	rcu_periph_clock_enable(RCU_USART0);
	usart_deinit(USART0);
	usart_baudrate_set(USART0, baudrate);
	usart_parity_config(USART0, USART_PM_NONE);
	usart_word_length_set(USART0, USART_WL_8BIT);
	usart_stop_bit_set(USART0, USART_STB_1BIT);
	usart_data_first_config(USART0, USART_MSBF_LSB);
	
	// 开启发送接收功能与中断
	usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
	usart_receive_config(USART0, USART_RECEIVE_ENABLE);
	
	// 中断使能
	nvic_irq_enable(USART0_IRQn, 1, 1);
	usart_interrupt_enable(USART0, USART_INT_RBNE);
	usart_interrupt_enable(USART0, USART_INT_IDLE);
	usart_enable(USART0);
}

/*
 * @brief	    向串口发送缓冲区内写入数据并启动发送
 * @param[in]   buf       -  数据缓存
 * @param[in]   len       -  数据长度
 * @return 	    实际写入长度(如果此时缓冲区满,则返回len)
 */
static uint8_t usart_write(const void *buf, uint16_t len)
{
	uint8_t ret;
	ret = ring_buf_put(&rbsend, (uint8_t *)buf, len);
	usart_interrupt_enable(USART0, USART_INT_TBE);
	return ret;
}

/*
 * @brief	    读取串口接收缓冲区的数据
 * @param[in]   buf       -  数据缓存
 * @param[in]   len       -  数据长度
 * @return 	    (实际读取长度)如果接收缓冲区的有效数据大于len则返回len否则返回缓冲
 *              区有效数据的长度
 */
static uint8_t usart_read(void *buf, uint16_t len)
{
	return ring_buf_get(&rbrecv, (uint8_t *)buf, len);
}

/*发送缓冲区满*/
static bool tx_isfull(void)
{
	return ring_buf_len(&rbsend) == TXBUF_SIZE;
}

/*接收缓冲区空*/
bool rx_isempty(void)
{
	return ring_buf_len(&rbrecv) == 0;
}

/*控制台接口定义 -------------------------------------------------------------*/
const usart0_t usart0 = {
	usart_Init,
	usart_write,
	usart_read,
	tx_isfull,
	rx_isempty
};
