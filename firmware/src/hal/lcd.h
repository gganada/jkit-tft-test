/*
 * lcd.h - ILI9341 on the 8-bit parallel bus of the 2.4" shield (landscape 320x240)
 *
 * Boot sequence (verified on the kit): shield pins stay Hi-Z for
 * LCD_POWERUP_HIZ_MS after power-on, then hardware reset, ID check (0x9341),
 * init table, and a RDDPM (0x0A) read-back. A failed attempt releases the bus
 * for a second and retries.
 */
#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include <stdint.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

typedef enum {
    LCD_OK = 0,
    LCD_ERR_ID,         /* controller is not an ILI9341 */
    LCD_ERR_INIT,       /* ILI9341 found but it did not come up */
} lcd_status_t;

#define LCD_MAX_TRIES 5

lcd_status_t lcd_init(void);
uint16_t lcd_id(void);              /* ID read by the last attempt */
uint8_t  lcd_init_tries(void);      /* attempts used by lcd_init() */
uint8_t  lcd_power_mode(void);      /* RDDPM of the last attempt (0x9C when up) */

/* Pixel streaming: begin a window (must be inside the screen), push pixels
 * row by row, end. Nothing else may use the bus in between. */
void lcd_begin(int16_t x, int16_t y, int16_t w, int16_t h);
void lcd_push(uint16_t color, uint16_t count);
void lcd_end(void);

void lcd_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);   /* clipped */
void lcd_fill_screen(uint16_t color);

/* The touch panel shares pins with the bus; the touch driver changes them
 * between LCD transactions and calls this to restore the idle bus state. */
void lcd_bus_restore(void);

#endif
