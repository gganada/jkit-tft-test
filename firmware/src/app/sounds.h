/* sounds.h - effect sounds (proposal: short sound = correct, long warning = wrong) */
#ifndef SOUNDS_H
#define SOUNDS_H

#include <stdint.h>

typedef enum {
    SND_START,
    SND_CLICK,
    SND_CORRECT,
    SND_WRONG,
    SND_RETRY,      /* low-confidence recognition: please write again */
    SND_RECORD,     /* new best record */
    SND_ERROR,
} sound_t;

void sound_play(sound_t s);

#endif
