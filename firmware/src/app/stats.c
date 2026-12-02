#include "uart.h"
#include "stats.h"

static recog_stats_t st;

void stats_record(uint32_t pre_us, uint32_t mlp_us)
{
    uint32_t total = pre_us + mlp_us;
    st.count++;
    st.last_pre_us = pre_us;
    st.last_mlp_us = mlp_us;
    if (total > st.max_total_us) st.max_total_us = total;
    st.sum_total_us += total;
    LOG("recognition: preprocess %lu us + mlp %lu us\n", (unsigned long)pre_us, (unsigned long)mlp_us);
}

const recog_stats_t *stats_get(void) { return &st; }
