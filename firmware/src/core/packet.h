/*
 * packet.h - binary packets on UART0, shared with tools/uart/protocol.py
 *
 *   A5 5A | type | length (u16 LE) | payload | CRC-16/CCITT-FALSE (u16 LE)
 *   the CRC covers type, length and payload
 *
 * Text log lines use the same UART; they are ASCII, so the sync byte 0xA5 never
 * appears in them and the receiver skips them while looking for a packet.
 */
#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>

#define PKT_SYNC0 0xA5
#define PKT_SYNC1 0x5A

enum {
    PKT_HELLO  = 0x01,  /* kit -> PC: mode (u8) + model id (8 ASCII) */
    PKT_SAMPLE = 0x02,  /* kit -> PC: label (u8) + 784 pixels (data collection) */
    PKT_IMAGE  = 0x03,  /* PC -> kit: seq (u8) + mask (u16 LE) + 784 pixels */
    PKT_RESULT = 0x04,  /* kit -> PC: seq, status, class, prob %, 15 logits (int8) */
};

enum { HELLO_COLLECT = 1, HELLO_UART_INPUT = 2 };

#define PKT_IMAGE_LEN   (1 + 2 + 784)
#define PKT_SAMPLE_LEN  (1 + 784)
#define PKT_RESULT_LEN  (4 + 15)
#define PKT_HELLO_LEN   (1 + 8)

/* ---- encoder: emits bytes through a callback ---- */
typedef void (*pkt_put_fn)(uint8_t byte);
void pkt_write(pkt_put_fn put, uint8_t type, const uint8_t *payload, uint16_t len);
/* same, payload given in two parts (header + data) */
void pkt_write2(pkt_put_fn put, uint8_t type, const uint8_t *a, uint16_t alen, const uint8_t *b, uint16_t blen);

/* ---- streaming decoder (safe to run in an interrupt) ---- */
typedef struct {
    uint8_t  *buf;      /* payload storage */
    uint16_t  cap;
    volatile uint8_t ready;     /* a complete, valid packet waits in buf */
    uint8_t   type;
    uint16_t  len;
    volatile uint8_t state;     /* reset by pkt_release() before ready is cleared */
    uint16_t  pos;
    uint16_t  crc, rx_crc;
    uint16_t  errors;           /* CRC failures and oversized packets */
} pkt_decoder_t;

void pkt_decoder_init(pkt_decoder_t *d, uint8_t *buf, uint16_t cap);
/* feeds one byte; returns 1 when a packet just completed (d->ready set).
 * While ready is set, incoming bytes are ignored until pkt_release(). */
uint8_t pkt_feed(pkt_decoder_t *d, uint8_t byte);
void pkt_release(pkt_decoder_t *d);

#endif
