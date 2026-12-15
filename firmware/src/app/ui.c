#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "sounds.h"
#include "pen.h"
#include "ui.h"

static const screen_t *const screens[SCR_COUNT] PROGMEM = {
    [SCR_HOME] = &scr_home,
    [SCR_LEVEL] = &scr_level,
    [SCR_QUIZ] = &scr_quiz,
    [SCR_RESULT] = &scr_result,
    [SCR_CALC] = &scr_calc,
    [SCR_TOOLS] = &scr_tools,
    [SCR_COLLECT] = &scr_collect,
    [SCR_UART_IN] = &scr_uart_in,
    [SCR_INFO] = &scr_info,
    [SCR_WIRING] = &scr_wiring,
};

#define NO_BUTTON 0xFF

static screen_id_t current;
static screen_t cur;            /* RAM copy of the current screen descriptor */
static uint8_t pressed = NO_BUTTON;
static uint8_t pen_owned;       /* the current stroke started outside the buttons */

static void load(screen_id_t id)
{
    const screen_t *p = (const screen_t *)pgm_read_ptr(&screens[id]);
    memcpy_P(&cur, p, sizeof(cur));
}

static void get_button(uint8_t i, button_t *b)
{
    memcpy_P(b, &cur.buttons[i], sizeof(*b));
}

void ui_init(screen_id_t first)
{
    ui_goto(first);
}

void ui_goto(screen_id_t id)
{
    if (cur.leave) cur.leave();
    current = id;
    load(id);
    pressed = NO_BUTTON;
    pen_owned = 0;
    pen_reset();
    if (cur.enter) cur.enter();
}

screen_id_t ui_current(void) { return current; }

/* ---------------- drawing ---------------- */
void ui_draw_button(const button_t *b, uint8_t is_pressed)
{
    rect_t r = { b->x, b->y, b->w, b->h };
    uint16_t border = C_BORDER, fill = C_BG, text = C_TEXT;
    if (b->style == BTN_PRIMARY) { border = C_ACCENT; fill = C_ACCENT_BG; }
    if (is_pressed) fill = C_BTN_DOWN;
    gfx_round_rect(r, 7, b->style == BTN_PRIMARY ? 2 : 1, border, fill, C_BG);
    rect_t in = { (int16_t)(b->x + 3), (int16_t)(b->y + 3), (int16_t)(b->w - 6), (int16_t)(b->h - 6) };
    if (b->style == BTN_CHOICE) { in.x += 8; in.w -= 8; }
    gfx_text_box_P(in, &font_16b, b->label, b->style == BTN_CHOICE ? ALIGN_LEFT : ALIGN_CENTER, text, fill);
    if (cur.on_button_drawn) cur.on_button_drawn(b->id, fill);
}

void ui_draw_buttons(void)
{
    button_t b;
    for (uint8_t i = 0; i < cur.n_buttons; i++) {
        get_button(i, &b);
        ui_draw_button(&b, 0);
    }
}

void ui_title_P(const char *title)
{
    gfx_text_box_P(TOP_LABEL, &font_16b, title, ALIGN_LEFT, C_TEXT, C_BG);
}

void ui_footer(const char *left, uint16_t left_color, const char *right_P)
{
    rect_t f = FOOTER_LINE;
    int16_t y = (int16_t)(f.y + (f.h - (int16_t)font_12.height) / 2);
    int16_t lw = left ? (int16_t)font_text_width(&font_12, left) : 0;
    int16_t rw = right_P ? (int16_t)font_text_width_P(&font_12, right_P) : 0;
    lcd_fill_rect(f.x, f.y, f.w, f.h, C_BG);
    if (right_P && lw + rw + 12 <= f.w)
        gfx_text_P((int16_t)(f.x + f.w - rw), y, &font_12, right_P, C_MUTED, C_BG);
    if (left) gfx_text(f.x, y, &font_12, left, left_color, C_BG);
}

void ui_footer_P(const char *left_P, uint16_t left_color, const char *right_P)
{
    char buf[80];
    buf[0] = 0;
    if (left_P) strcpy_P(buf, left_P);
    ui_footer(left_P ? buf : 0, left_color, right_P);
}

/* ---------------- input routing ---------------- */
static uint8_t inside(const button_t *b, int16_t x, int16_t y)
{
    return x >= b->x - 2 && x < b->x + b->w + 2 && y >= b->y - 2 && y < b->y + b->h + 2;
}

static uint8_t hit(int16_t x, int16_t y)
{
    button_t b;
    for (uint8_t i = 0; i < cur.n_buttons; i++) {
        get_button(i, &b);
        if (inside(&b, x, y)) return i;
    }
    return NO_BUTTON;
}

void ui_pen_event(const touch_evt_t *e)
{
    button_t b;
    if (e->type == TOUCH_DOWN) {
        uint8_t i = hit(e->x, e->y);
        if (i != NO_BUTTON) {
            pressed = i;
            pen_owned = 0;
            get_button(i, &b);
            ui_draw_button(&b, 1);
            return;
        }
        pen_owned = 1;
    }
    if (pressed != NO_BUTTON) {
        get_button(pressed, &b);
        if (e->type == TOUCH_MOVE) {
            if (!inside(&b, e->x, e->y)) {          /* dragged off: cancel */
                ui_draw_button(&b, 0);
                pressed = NO_BUTTON;
            }
        } else if (e->type == TOUCH_UP) {
            uint8_t id = b.id;
            ui_draw_button(&b, 0);
            pressed = NO_BUTTON;
            sound_play(SND_CLICK);
            if (cur.on_button) cur.on_button(id);   /* may change the screen */
        }
        return;
    }
    if (pen_owned && cur.on_pen) cur.on_pen(e);
    if (e->type == TOUCH_UP) pen_owned = 0;
}

void ui_switches(uint8_t presses)
{
    if (cur.on_switch) cur.on_switch(presses);
}

void ui_tick(uint32_t now)
{
    if (cur.on_tick) cur.on_tick(now);
}
