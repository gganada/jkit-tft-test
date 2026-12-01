/*
 * uart.h - UART0 (PE0/PE1, CP2102 when the UART select switch is at AVR)
 *
 * TX is blocking. RX is interrupt driven: bytes go to a ring buffer, or to a
 * hook (called in interrupt context) when one is installed, e.g. a packet parser.
 */
#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <avr/pgmspace.h>

void uart_init(void);

void uart_putc(uint8_t c);
void uart_write(const uint8_t *p, uint16_t n);
void uart_puts(const char *s);
void uart_puts_P(const char *s);

int16_t uart_getc(void);                        /* -1 when empty */
uint8_t uart_rx_errors(void);                   /* overrun/framing/overflow count, then cleared */
void    uart_set_rx_hook(void (*hook)(uint8_t c));

/* printf-style text log ("\n" becomes "\r\n") */
void log_printf_P(const char *fmt, ...);
#define LOG(fmt, ...) log_printf_P(PSTR(fmt), ##__VA_ARGS__)

#endif
