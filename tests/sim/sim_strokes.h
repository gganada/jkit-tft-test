/*
 * sim_strokes.h - handwriting for the simulator: the strokes of the core 'recog'
 * test (recognized correctly by the firmware pipeline), placed in the writing pad.
 */
#ifndef SIM_STROKES_H
#define SIM_STROKES_H

/* writes the character's strokes on the pad, then waits for the 1 s pause.
 * ch: '0', '1', '7', '+', '-', '*', '/', '=' */
void sim_write_char(char ch);

/* the same strokes without waiting (the character stays on the pad) */
void sim_write_stroke_only(char ch);

#endif
