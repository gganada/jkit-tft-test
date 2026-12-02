#include <string.h>
#include "store.h"
#include "crc16.h"

uint8_t store_pack(uint8_t *out, uint16_t magic, uint8_t version, const void *payload, uint8_t len)
{
    out[0] = (uint8_t)magic;
    out[1] = (uint8_t)(magic >> 8);
    out[2] = version;
    out[3] = len;
    memcpy(out + 4, payload, len);
    uint16_t crc = crc16(out, (uint16_t)(4 + len));
    out[4 + len] = (uint8_t)crc;
    out[5 + len] = (uint8_t)(crc >> 8);
    return (uint8_t)(len + STORE_OVERHEAD);
}

uint8_t store_unpack(const uint8_t *in, uint16_t magic, uint8_t version, void *payload, uint8_t len)
{
    if (in[0] != (uint8_t)magic || in[1] != (uint8_t)(magic >> 8)) return 0;
    if (in[2] != version || in[3] != len) return 0;
    uint16_t crc = crc16(in, (uint16_t)(4 + len));
    if (in[4 + len] != (uint8_t)crc || in[5 + len] != (uint8_t)(crc >> 8)) return 0;
    memcpy(payload, in + 4, len);
    return 1;
}
