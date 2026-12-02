#include <string.h>
#include "nvm.h"
#include "store.h"
#include "records.h"

#define RECORDS_VERSION 1

static struct { record_t level[QUIZ_LEVELS]; } rec;

void records_load(void)
{
    if (!nvm_load(EE_ADDR_RECORDS, EE_MAGIC_RECORDS, RECORDS_VERSION, &rec, sizeof(rec)))
        memset(&rec, 0, sizeof(rec));               /* none yet, or unreadable */
}

const record_t *records_get(uint8_t level) { return &rec.level[level < QUIZ_LEVELS ? level : 0]; }

uint8_t records_offer(uint8_t level, const record_t *r)
{
    if (level >= QUIZ_LEVELS || !record_better(r, &rec.level[level])) return 0;
    rec.level[level] = *r;
    nvm_save(EE_ADDR_RECORDS, EE_MAGIC_RECORDS, RECORDS_VERSION, &rec, sizeof(rec));
    return 1;
}
