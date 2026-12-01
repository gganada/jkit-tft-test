#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdarg.h>
#include <stdio.h>
#include <util/atomic.h>
#include "board.h"
#include "uart.h"

#define UBRR_VALUE ((F_CPU + 8UL * UART_BAUD) / (16UL * UART_BAUD) - 1)

#define RX_SIZE 128                             /* power of two */
static volatile uint8_t rx_buf[RX_SIZE];
static volatile uint8_t rx_head, rx_tail, rx_err;
static void (*volatile rx_hook)(uint8_t);

void uart_init(void)
{
    UBRR0H = (uint8_t)(UBRR_VALUE >> 8);
    UBRR0L = (uint8_t)UBRR_VALUE;
    UCSR0A = 0;
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);    /* 8N1 */
    UCSR0B = (1 << TXEN0) | (1 << RXEN0) | (1 << RXCIE0);
}

void uart_putc(uint8_t c)
{
    while (!(UCSR0A & (1 << UDRE0)))
        ;
    UDR0 = c;
}

void uart_write(const uint8_t *p, uint16_t n)
{
    while (n--) uart_putc(*p++);
}

void uart_puts(const char *s)
{
    while (*s) uart_putc((uint8_t)*s++);
}

void uart_puts_P(const char *s)
{
    char c;
    while ((c = pgm_read_byte(s++))) uart_putc((uint8_t)c);
}

ISR(USART0_RX_vect)
{
    uint8_t status = UCSR0A;
    uint8_t c = UDR0;
    if (status & ((1 << FE0) | (1 << DOR0))) rx_err++;
    void (*hook)(uint8_t) = rx_hook;
    if (hook) {
        hook(c);
        return;
    }
    uint8_t next = (rx_head + 1) & (RX_SIZE - 1);
    if (next == rx_tail) {
        rx_err++;
        return;
    }
    rx_buf[rx_head] = c;
    rx_head = next;
}

int16_t uart_getc(void)
{
    if (rx_tail == rx_head) return -1;
    uint8_t c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) & (RX_SIZE - 1);
    return c;
}

uint8_t uart_rx_errors(void)
{
    uint8_t e;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { e = rx_err; rx_err = 0; }
    return e;
}

void uart_set_rx_hook(void (*hook)(uint8_t c))
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        rx_hook = hook;
        rx_head = rx_tail = 0;
    }
}

static int stream_put(char c, FILE *f)
{
    (void)f;
    if (c == '\n') uart_putc('\r');
    uart_putc((uint8_t)c);
    return 0;
}

static FILE uart_stream = FDEV_SETUP_STREAM(stream_put, NULL, _FDEV_SETUP_WRITE);

void log_printf_P(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf_P(&uart_stream, fmt, ap);
    va_end(ap);
}
