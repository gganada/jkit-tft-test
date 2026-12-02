/*
 * stats.h - recognition timing statistics (Timer1), shown by the info screen and
 * logged over UART (proposal: per-character time measured with Timer1).
 */
#ifndef STATS_H
#define STATS_H

#include <stdint.h>

typedef struct {
    uint16_t count;
    uint32_t last_pre_us, last_mlp_us;
    uint32_t max_total_us;
    uint32_t sum_total_us;
} recog_stats_t;

void stats_record(uint32_t pre_us, uint32_t mlp_us);
const recog_stats_t *stats_get(void);

#endif
