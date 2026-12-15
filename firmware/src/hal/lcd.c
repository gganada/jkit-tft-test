#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include "board.h"
#include "lcd.h"
#include "systick.h"

#define RD_BIT  (1 << LCD_RD_BIT)
#define WR_BIT  (1 << LCD_WR_BIT)
#define RS_BIT  (1 << LCD_RS_BIT)
#define CS_BIT  (1 << LCD_CS_BIT)
#define RST_BIT (1 << LCD_RST_BIT)

/* PORTF/PORTG are extended I/O on the ATmega128 (no sbi/cbi): read-modify-write.
 * Nothing touches these ports from interrupt context. */
#define CS_LOW()   (PORTF &= (uint8_t)~CS_BIT)
#define CS_HIGH()  (PORTF |= CS_BIT)
#define RS_CMD()   (PORTF &= (uint8_t)~RS_BIT)
#define RS_DATA()  (PORTF |= RS_BIT)
#define RD_LOW()   (PORTF &= (uint8_t)~RD_BIT)
#define RD_HIGH()  (PORTF |= RD_BIT)

#if LCD_ROTATION == 1
#define MADCTL_VALUE 0x28       /* MV | BGR */
#elif LCD_ROTATION == 3
#define MADCTL_VALUE 0xE8       /* MY | MX | MV | BGR */
#else
#error "LCD_ROTATION must be 1 or 3 (landscape)"
#endif

/* ILI9341 init: cmd, nargs (| 0x80 = 150 ms delay afterwards), args */
static const uint8_t init_table[] PROGMEM = {
    0x01, 0x80,                                     /* software reset */
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,                      /* power control B */
    0xED, 4, 0x64, 0x03, 0x12, 0x81,               /* power on sequence */
    0xE8, 3, 0x85, 0x00, 0x78,                      /* driver timing A */
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,         /* power control A */
    0xF7, 1, 0x20,                                  /* pump ratio */
    0xEA, 2, 0x00, 0x00,                            /* driver timing B */
    0xC0, 1, 0x23,                                  /* power control 1 */
    0xC1, 1, 0x10,                                  /* power control 2 */
    0xC5, 2, 0x3E, 0x28,                            /* VCOM 1 */
    0xC7, 1, 0x86,                                  /* VCOM 2 */
    0x36, 1, MADCTL_VALUE,                          /* memory access control */
    0x3A, 1, 0x55,                                  /* 16 bit/pixel */
    0xB1, 2, 0x00, 0x18,                            /* frame rate 79 Hz */
    0xB6, 3, 0x08, 0x82, 0x27,                      /* display function control */
    0xF2, 1, 0x00,                                  /* 3-gamma off */
    0x26, 1, 0x01,                                  /* gamma curve 1 */
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    0x11, 0x80,                                     /* sleep out */
    0x29, 0x80,                                     /* display on */
};

static uint16_t last_id;
static uint8_t  tries_used, last_pwr;

/* ---------------- bus ---------------- */
void lcd_bus_restore(void)
{
    PORTF |= LCD_CTRL_MASK;                         /* RD, WR, RS, CS idle HIGH */
    DDRF  |= LCD_CTRL_MASK;
    DDRC   = 0xFF;
}

static void bus_release(void)
{
    DDRC = 0x00;  PORTC = 0x00;
    DDRF  &= (uint8_t)~LCD_CTRL_MASK;
    PORTF &= (uint8_t)~LCD_CTRL_MASK;
    DDRG  &= (uint8_t)~RST_BIT;
    PORTG &= (uint8_t)~RST_BIT;
}

static void wr8(uint8_t d)
{
    uint8_t f = PORTF;
    PORTC = d;
    PORTF = f & (uint8_t)~WR_BIT;
    PORTF = f | WR_BIT;
}

static void cmd(uint8_t c)       { RS_CMD(); wr8(c); RS_DATA(); }
static void data16(uint16_t d)   { wr8((uint8_t)(d >> 8)); wr8((uint8_t)d); }

static uint8_t rd8(void)
{
    RD_LOW();
    _delay_us(1);
    uint8_t d = PINC;
    RD_HIGH();
    _delay_us(1);
    return d;
}

/* command followed by n read bytes (the first one is the dummy read) */
static void read_cmd(uint8_t c, uint8_t *buf, uint8_t n)
{
    CS_LOW();
    cmd(c);
    DDRC = 0x00;
    PORTC = 0x00;
    _delay_us(2);
    for (uint8_t i = 0; i < n; i++) buf[i] = rd8();
    DDRC = 0xFF;
    CS_HIGH();
}

/* ---------------- init ---------------- */
static void hw_reset(void)
{
    lcd_bus_restore();
    PORTG |= RST_BIT;  DDRG |= RST_BIT;
    delay_ms(5);
    PORTG &= (uint8_t)~RST_BIT;
    delay_ms(20);
    PORTG |= RST_BIT;
    delay_ms(150);
}

static void run_init_table(void)
{
    uint16_t i = 0;
    CS_LOW();
    while (i < sizeof(init_table)) {
        uint8_t c = pgm_read_byte(&init_table[i++]);
        uint8_t n = pgm_read_byte(&init_table[i++]);
        cmd(c);
        for (uint8_t k = 0; k < (n & 0x7F); k++) wr8(pgm_read_byte(&init_table[i++]));
        if (n & 0x80) delay_ms(150);
    }
    CS_HIGH();
}

lcd_status_t lcd_init(void)
{
    /* the shield pins have been Hi-Z since reset (board_init_early leaves them) */
    while (millis() < LCD_POWERUP_HIZ_MS)
        ;

    lcd_status_t st = LCD_ERR_INIT;
    for (tries_used = 1; tries_used <= LCD_MAX_TRIES; tries_used++) {
        uint8_t b[4];
        hw_reset();
        read_cmd(0xD3, b, 4);                       /* dummy, 0x00, 0x93, 0x41 */
        last_id = (uint16_t)((b[2] << 8) | b[3]);
        if (last_id == 0x9341) {
            run_init_table();
            read_cmd(0x0A, b, 2);                   /* dummy, RDDPM */
            last_pwr = b[1];
            if ((last_pwr & 0x14) == 0x14) return LCD_OK;   /* sleep out + display on */
            st = LCD_ERR_INIT;
        } else {
            last_pwr = 0;
            st = LCD_ERR_ID;
        }
        bus_release();
        delay_ms(1000);
    }
    tries_used = LCD_MAX_TRIES;
    return st;
}

uint16_t lcd_id(void)         { return last_id; }
uint8_t  lcd_init_tries(void) { return tries_used; }
uint8_t  lcd_power_mode(void) { return last_pwr; }

/* ---------------- wiring diagnostic ---------------- */
uint8_t lcd_madctl(void) { return MADCTL_VALUE; }

void lcd_read_reg(uint8_t c, uint8_t pullup, uint8_t *buf, uint8_t n)
{
    CS_LOW();
    cmd(c);
    PORTC = pullup ? 0xFF : 0x00;                   /* precharge (no WR pulse: nothing is written) */
    _delay_us(1);
    DDRC = 0x00;                                    /* release; PORTC = 0xFF keeps the pull-ups on */
    _delay_us(2);
    rd8();                                          /* dummy read */
    for (uint8_t i = 0; i < n; i++) buf[i] = rd8();
    DDRC = 0xFF;
    CS_HIGH();
}

void lcd_write_reg(uint8_t c, uint8_t value)
{
    CS_LOW();
    cmd(c);
    wr8(value);
    CS_HIGH();
}

/* CS stays HIGH, so the controller's data pins are inputs and the pin activity
 * is ignored. RS and WR stay HIGH: through the touch plates they hold D6 and D7
 * up as well, so only a real bridge pulls a line down. */
void lcd_bus_levels(uint8_t *idle, uint8_t low[8])
{
    lcd_bus_restore();
    DDRC = 0x00;
    PORTC = 0xFF;
    _delay_us(20);
    *idle = PINC;
    for (uint8_t i = 0; i < 8; i++) {
        uint8_t bit = (uint8_t)(1 << i);
        PORTC = (uint8_t)~bit;
        DDRC = bit;
        _delay_us(10);
        low[i] = PINC;
        DDRC = 0x00;
        PORTC = 0xFF;
        _delay_us(10);
    }
    lcd_bus_restore();
}

/* ---------------- drawing ---------------- */
void lcd_begin(int16_t x, int16_t y, int16_t w, int16_t h)
{
    CS_LOW();
    cmd(0x2A); data16((uint16_t)x); data16((uint16_t)(x + w - 1));
    cmd(0x2B); data16((uint16_t)y); data16((uint16_t)(y + h - 1));
    cmd(0x2C);
}

void lcd_push(uint16_t color, uint16_t count)
{
    uint8_t hi = (uint8_t)(color >> 8), lo = (uint8_t)color;
    uint8_t f = PORTF;
    uint8_t wl = f & (uint8_t)~WR_BIT, wh = f | WR_BIT;
    if (hi == lo) {
        PORTC = hi;
        while (count--) { PORTF = wl; PORTF = wh; PORTF = wl; PORTF = wh; }
    } else {
        while (count--) {
            PORTC = hi; PORTF = wl; PORTF = wh;
            PORTC = lo; PORTF = wl; PORTF = wh;
        }
    }
}

void lcd_end(void) { CS_HIGH(); }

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
