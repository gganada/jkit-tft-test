/* quiz_screen.h - entry point of the problem solving screen */
#ifndef QUIZ_SCREEN_H
#define QUIZ_SCREEN_H

#include <stdint.h>

/* starts a new set of problems at level 0..2; then ui_goto(SCR_QUIZ) */
void quiz_screen_start(uint8_t level);

#endif
