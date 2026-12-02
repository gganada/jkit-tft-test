/* nvm.h - EEPROM records in the self-checking format of core/store.h */
#ifndef NVM_H
#define NVM_H

#include <stdint.h>

uint8_t nvm_load(uint16_t addr, uint16_t magic, uint8_t version, void *payload, uint8_t len);
void    nvm_save(uint16_t addr, uint16_t magic, uint8_t version, const void *payload, uint8_t len);

#endif
