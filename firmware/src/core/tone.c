#include "tone.h"
#include "compat.h"

static const uint16_t prescaler[8] PROGMEM = { 0, 1, 8, 32, 64, 128, 256, 1024 };

uint8_t tone_config(uint32_t f_cpu, uint16_t hz, tone_cfg_t *cfg)
{
    if (hz == 0) return 0;
    for (uint8_t cs = 1; cs <= 7; cs++) {
        uint32_t div = 2UL * pgm_read_word(&prescaler[cs]) * hz;
        uint32_t top = (f_cpu + div / 2) / div;        /* OCR0 + 1, rounded */
        if (top >= 1 && top <= 256) {
            cfg->cs = cs;
            cfg->ocr = (uint8_t)(top - 1);
            return 1;
        }
    }
    return 0;
}

uint32_t tone_actual_hz(uint32_t f_cpu, const tone_cfg_t *cfg)
{
    uint32_t div = 2UL * pgm_read_word(&prescaler[cfg->cs]) * ((uint32_t)cfg->ocr + 1);
    return (f_cpu + div / 2) / div;
}
