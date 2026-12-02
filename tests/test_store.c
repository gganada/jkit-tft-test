#include <string.h>
#include "test.h"
#include "crc16.h"
#include "store.h"

SUITE(crc_store)
{
    /* CRC-16/CCITT-FALSE check value */
    CHECK_EQ(crc16("123456789", 9), 0x29B1);
    CHECK_EQ(crc16("", 0), 0xFFFF);

    struct { int32_t a; uint8_t b; } in = { -123456, 7 }, out;
    uint8_t buf[STORE_MAX_PAYLOAD + STORE_OVERHEAD];
    uint8_t n = store_pack(buf, 0x4354, 1, &in, sizeof(in));
    CHECK_EQ(n, sizeof(in) + STORE_OVERHEAD);

    memset(&out, 0, sizeof(out));
    CHECK_EQ(store_unpack(buf, 0x4354, 1, &out, sizeof(out)), 1);
    CHECK_EQ(out.a, -123456);
    CHECK_EQ(out.b, 7);

    /* wrong magic, version or length */
    CHECK_EQ(store_unpack(buf, 0x4355, 1, &out, sizeof(out)), 0);
    CHECK_EQ(store_unpack(buf, 0x4354, 2, &out, sizeof(out)), 0);
    CHECK_EQ(store_unpack(buf, 0x4354, 1, &out, sizeof(out) - 1), 0);

    /* any single corrupted byte is detected */
    for (uint8_t i = 0; i < n; i++) {
        uint8_t copy[sizeof(buf)];
        memcpy(copy, buf, n);
        copy[i] ^= 0x10;
        CHECK_EQ(store_unpack(copy, 0x4354, 1, &out, sizeof(out)), 0);
    }

    /* blank EEPROM */
    memset(buf, 0xFF, sizeof(buf));
    CHECK_EQ(store_unpack(buf, 0x4354, 1, &out, sizeof(out)), 0);
}
