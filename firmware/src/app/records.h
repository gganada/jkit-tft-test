/* records.h - best result per level, kept in the EEPROM (proposal: 최고 기록을 EEPROM에 저장) */
#ifndef RECORDS_H
#define RECORDS_H

#include <stdint.h>
#include "quiz.h"

void records_load(void);
const record_t *records_get(uint8_t level);
/* stores r if it beats the level's record; returns 1 if it did */
uint8_t records_offer(uint8_t level, const record_t *r);

#endif
