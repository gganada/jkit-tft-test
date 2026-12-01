/* lcd_sim.c - framebuffer implementation of hal/lcd.h (ILI9341 window semantics) */
#include <stdio.h>
#include "lcd.h"
#include "sim.h"

uint16_t sim_fb[LCD_H][LCD_W];
long sim_errors;

static int win_x, win_y, win_w, win_h, cur_x, cur_y, active;

lcd_status_t lcd_init(void)   { return LCD_OK; }
uint16_t lcd_id(void)         { return 0x9341; }
uint8_t  lcd_init_tries(void) { return 1; }
uint8_t  lcd_power_mode(void) { return 0x9C; }
void     lcd_bus_restore(void) {}

void lcd_begin(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (active || w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > LCD_W || y + h > LCD_H) {
        fprintf(stderr, "sim: bad window %d,%d %dx%d (active=%d)\n", x, y, w, h, active);
        sim_errors++;
    }
    win_x = x; win_y = y; win_w = w; win_h = h;
    cur_x = cur_y = 0;
    active = 1;
}

void lcd_push(uint16_t color, uint16_t count)
{
    while (count--) {
        if (!active || cur_y >= win_h) { sim_errors++; continue; }
        int px = win_x + cur_x, py = win_y + cur_y;
        if (px >= 0 && px < LCD_W && py >= 0 && py < LCD_H) sim_fb[py][px] = color;
        if (++cur_x == win_w) { cur_x = 0; cur_y++; }
    }
}

void lcd_end(void)
{
    if (!active) sim_errors++;
    active = 0;
}

void lcd_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;
    lcd_begin(x, y, w, h);
    for (int16_t r = 0; r < h; r++) lcd_push(color, (uint16_t)w);
    lcd_end();
}

void lcd_fill_screen(uint16_t color) { lcd_fill_rect(0, 0, LCD_W, LCD_H, color); }

void sim_reset(uint16_t color)
{
    for (int y = 0; y < LCD_H; y++)
        for (int x = 0; x < LCD_W; x++) sim_fb[y][x] = color;
    sim_errors = 0;
    active = 0;
}

uint16_t sim_pixel(int x, int y) { return sim_fb[y][x]; }

int sim_write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
    for (int y = 0; y < LCD_H; y++)
        for (int x = 0; x < LCD_W; x++) {
            uint16_t c = sim_fb[y][x];
            uint8_t rgb[3] = { (uint8_t)(((c >> 11) & 0x1F) * 255 / 31),
                               (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                               (uint8_t)((c & 0x1F) * 255 / 31) };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
    return 0;
}
