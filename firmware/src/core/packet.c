#include "packet.h"
#include "crc16.h"

void pkt_write2(pkt_put_fn put, uint8_t type, const uint8_t *a, uint16_t alen, const uint8_t *b, uint16_t blen)
{
    uint16_t len = (uint16_t)(alen + blen);
    uint8_t hdr[3] = { type, (uint8_t)len, (uint8_t)(len >> 8) };
    uint16_t crc = CRC16_INIT;
    put(PKT_SYNC0);
    put(PKT_SYNC1);
    for (uint8_t i = 0; i < 3; i++) { put(hdr[i]); crc = crc16_update(crc, hdr[i]); }
    for (uint16_t i = 0; i < alen; i++) { put(a[i]); crc = crc16_update(crc, a[i]); }
    for (uint16_t i = 0; i < blen; i++) { put(b[i]); crc = crc16_update(crc, b[i]); }
    put((uint8_t)crc);
    put((uint8_t)(crc >> 8));
}

void pkt_write(pkt_put_fn put, uint8_t type, const uint8_t *payload, uint16_t len)
{
    pkt_write2(put, type, payload, len, 0, 0);
}

enum { S_SYNC0, S_SYNC1, S_TYPE, S_LEN0, S_LEN1, S_DATA, S_CRC0, S_CRC1 };

void pkt_decoder_init(pkt_decoder_t *d, uint8_t *buf, uint16_t cap)
{
    d->buf = buf;
    d->cap = cap;
    d->ready = 0;
    d->state = S_SYNC0;
    d->errors = 0;
}

void pkt_release(pkt_decoder_t *d)
{
    d->state = S_SYNC0;
    d->ready = 0;
}

uint8_t pkt_feed(pkt_decoder_t *d, uint8_t b)
{
    if (d->ready) return 0;
    switch (d->state) {
    case S_SYNC0:
        if (b == PKT_SYNC0) d->state = S_SYNC1;
        break;
    case S_SYNC1:
        d->state = (b == PKT_SYNC1) ? S_TYPE : (b == PKT_SYNC0 ? S_SYNC1 : S_SYNC0);
        break;
    case S_TYPE:
        d->type = b;
        d->crc = crc16_update(CRC16_INIT, b);
        d->state = S_LEN0;
        break;
    case S_LEN0:
        d->len = b;
        d->crc = crc16_update(d->crc, b);
        d->state = S_LEN1;
        break;
    case S_LEN1:
        d->len |= (uint16_t)b << 8;
        d->crc = crc16_update(d->crc, b);
        if (d->len > d->cap) {                  /* cannot be ours: resynchronize */
            d->errors++;
            d->state = S_SYNC0;
        } else {
            d->pos = 0;
            d->state = d->len ? S_DATA : S_CRC0;
        }
        break;
    case S_DATA:
        d->buf[d->pos++] = b;
        d->crc = crc16_update(d->crc, b);
        if (d->pos == d->len) d->state = S_CRC0;
        break;
    case S_CRC0:
        d->rx_crc = b;
        d->state = S_CRC1;
        break;
    default:                                    /* S_CRC1 */
        d->rx_crc |= (uint16_t)b << 8;
        d->state = S_SYNC0;
        if (d->rx_crc == d->crc) {
            d->ready = 1;
            return 1;
        }
        d->errors++;
        break;
    }
    return 0;
}
