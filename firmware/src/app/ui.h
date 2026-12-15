/*
 * ui.h - screens and touch buttons
 *
 * A screen is a set of handlers plus a button table, both in program memory.
 * The framework routes input: a pen-down on a button presses it (drawn pressed),
 * lifting the pen on it activates it, leaving it cancels; all other pen events
 * go to the screen (e.g. its writing pad). SW1/SW2 presses and a periodic tick
 * go to the current screen as well.
 */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "gfx.h"
#include "touch_track.h"

typedef enum {
    SCR_HOME,
    SCR_LEVEL,
    SCR_QUIZ,
    SCR_RESULT,
    SCR_CALC,
    SCR_TOOLS,
    SCR_COLLECT,
    SCR_UART_IN,
    SCR_INFO,
    SCR_WIRING,
    SCR_COUNT
} screen_id_t;

typedef enum {
    BTN_NORMAL,         /* outlined */
    BTN_PRIMARY,        /* accent colored, for the main choices */
    BTN_CHOICE,         /* wide, left-aligned label (lists) */
} button_style_t;

typedef struct {
    int16_t x, y, w, h;
    const char *label;  /* program memory */
    uint8_t id;
    uint8_t style;
} button_t;

typedef struct {
    void (*enter)(void);                        /* draw everything, reset state */
    void (*leave)(void);                        /* before another screen is entered */
    void (*on_button)(uint8_t id);
    void (*on_pen)(const touch_evt_t *e);       /* pen events outside buttons */
    void (*on_switch)(uint8_t presses);
    void (*on_tick)(uint32_t now);
    /* called after a button was (re)drawn, e.g. to add extra text on it;
       fill is the button's current background color */
    void (*on_button_drawn)(uint8_t id, uint16_t fill);
    const button_t *buttons;                    /* program memory */
    uint8_t n_buttons;
} screen_t;
/* screens are defined with designated initializers; unused handlers stay 0 */

void ui_init(screen_id_t first);
void ui_goto(screen_id_t id);
screen_id_t ui_current(void);

void ui_pen_event(const touch_evt_t *e);
void ui_switches(uint8_t presses);
void ui_tick(uint32_t now);

/* drawing helpers shared by the screens */
void ui_draw_buttons(void);
void ui_draw_button(const button_t *b, uint8_t pressed);
void ui_title_P(const char *title);             /* top bar title, left */

/* Bottom line: a message on the left (RAM string, may be 0) and a hint on the
 * right (program memory, may be 0). If both do not fit, only the message is
 * shown, so texts never overlap. */
void ui_footer(const char *left, uint16_t left_color, const char *right_P);
void ui_footer_P(const char *left_P, uint16_t left_color, const char *right_P);

/* set by the screens' modules */
extern const screen_t scr_home, scr_level, scr_quiz, scr_result, scr_calc,
                      scr_tools, scr_collect, scr_uart_in, scr_info, scr_wiring;

#endif
