/*
 * store.h - self-checking record format for the EEPROM
 *
 *   [magic lo][magic hi][version][length][payload ...][crc lo][crc hi]
 *   crc = CRC-16/CCITT-FALSE over everything before it
 *
 * A record is accepted only if magic, version, length and CRC all match, so a
 * blank (0xFF) EEPROM, a half-written record or an older format is rejected.
 */
#ifndef STORE_H
#define STORE_H

#include <stdint.h>

#define STORE_OVERHEAD 6
#define STORE_MAX_PAYLOAD 64

uint8_t store_pack(uint8_t *out, uint16_t magic, uint8_t version, const void *payload, uint8_t len);
uint8_t store_unpack(const uint8_t *in, uint16_t magic, uint8_t version, void *payload, uint8_t len);

/* EEPROM map */
#define EE_ADDR_TOUCH_CAL  0
#define EE_ADDR_RECORDS    64
#define EE_MAGIC_TOUCH_CAL 0x4354      /* "TC" */
#define EE_MAGIC_RECORDS   0x4452      /* "RD" */

#endif
