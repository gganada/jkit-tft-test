#include <avr/pgmspace.h>
#include "io.h"
#include "sounds.h"

static const note_t snd_start[]   PROGMEM = { { 1047, 70 }, { 1319, 70 }, { 1568, 110 } };
static const note_t snd_click[]   PROGMEM = { { 2637, 12 } };
static const note_t snd_correct[] PROGMEM = { { 1568, 80 }, { 2093, 140 } };
static const note_t snd_wrong[]   PROGMEM = { { 220, 650 } };
static const note_t snd_retry[]   PROGMEM = { { 880, 60 }, { 0, 50 }, { 880, 60 } };
static const note_t snd_record[]  PROGMEM = { { 1319, 90 }, { 1568, 90 }, { 2093, 90 }, { 2637, 220 } };
static const note_t snd_error[]   PROGMEM = { { 330, 120 }, { 0, 60 }, { 330, 120 } };

#define SEQ(a) { a, sizeof(a) / sizeof(a[0]) }

static const struct { const note_t *seq; uint8_t n; } table[] = {
    [SND_START]   = SEQ(snd_start),
    [SND_CLICK]   = SEQ(snd_click),
    [SND_CORRECT] = SEQ(snd_correct),
    [SND_WRONG]   = SEQ(snd_wrong),
    [SND_RETRY]   = SEQ(snd_retry),
    [SND_RECORD]  = SEQ(snd_record),
    [SND_ERROR]   = SEQ(snd_error),
};

void sound_play(sound_t s)
{
    if ((uint8_t)s < sizeof(table) / sizeof(table[0]))
        buzzer_play_P(table[s].seq, table[s].n);
}
