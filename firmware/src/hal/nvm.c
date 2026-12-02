#include <avr/eeprom.h>
#include "nvm.h"
#include "store.h"

uint8_t nvm_load(uint16_t addr, uint16_t magic, uint8_t version, void *payload, uint8_t len)
{
    uint8_t buf[STORE_MAX_PAYLOAD + STORE_OVERHEAD];
    if (len > STORE_MAX_PAYLOAD) return 0;
    eeprom_read_block(buf, (const void *)addr, (size_t)(len + STORE_OVERHEAD));
    return store_unpack(buf, magic, version, payload, len);
}

void nvm_save(uint16_t addr, uint16_t magic, uint8_t version, const void *payload, uint8_t len)
{
    uint8_t buf[STORE_MAX_PAYLOAD + STORE_OVERHEAD];
    if (len > STORE_MAX_PAYLOAD) return;
    uint8_t n = store_pack(buf, magic, version, payload, len);
    eeprom_update_block(buf, (void *)addr, n);      /* writes only changed bytes */
}
