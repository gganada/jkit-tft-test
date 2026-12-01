/*
 * JKIT-128-1 (ATmega128) + 2.4" 8-bit parallel touch TFT shield bring-up test
 *
 * Wiring (proposal section 6):
 *   LCD_D0..D7    -> PC0..PC7
 *   LCD_RD  (A0)  -> PF1
 *   LCD_WR  (A1)  -> PF2
 *   LCD_RS  (A2)  -> PF3
 *   LCD_CS  (A3)  -> PF4
 *   LCD_RST (A4)  -> PG4
 *
 * Sequence:
 *   1. Read the controller ID (reg 0x00, 0xD3, 0x04), pick an init sequence
 *   2. Color bars + gradients (a missing/swapped data line shows up as banding)
 *   3. Scan which LCD pins the resistive touch panel shares
 *   4. 3-point touch calibration, then free drawing (SW1 = clear, SW2 = report)
 *
 * Results go to UART0 (38400 8N1, set the UART select switch to AVR),
 * the screen, and PORTA LEDs (= low byte of the ID).
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdlib.h>

/* ---------------- pins ---------------- */
#define RD_BIT    (1 << PF1)
#define WR_BIT    (1 << PF2)
#define RS_BIT    (1 << PF3)
#define CS_BIT    (1 << PF4)
#define CTRL_MASK (RD_BIT | WR_BIT | RS_BIT | CS_BIT)
#define RST_BIT   (1 << PG4)
#define FND_SEL   0x0F            /* PG0..PG3 */
#define SW1_BIT   (1 << PE4)
#define SW2_BIT   (1 << PE5)
#define BUZ_BIT   (1 << PB4)

#define CS_LOW()  (PORTF &= ~CS_BIT)
#define CS_HIGH() (PORTF |=  CS_BIT)
#define RS_CMD()  (PORTF &= ~RS_BIT)
#define RS_DATA() (PORTF |=  RS_BIT)
#define RD_LOW()  (PORTF &= ~RD_BIT)
#define RD_HIGH() (PORTF |=  RD_BIT)

#define LCD_W 240
#define LCD_H 320

#define BLACK  0x0000
#define WHITE  0xFFFF
#define RED    0xF800
#define GREEN  0x07E0
#define BLUE   0x001F
#define YELLOW 0xFFE0
#define CYAN   0x07FF

/* ---------------- 5x7 font, ' '..'Z' ---------------- */
static const uint8_t font5x7[] PROGMEM = {
    0x00,0x00,0x00,0x00,0x00, 0x00,0x00,0x5F,0x00,0x00, 0x00,0x07,0x00,0x07,0x00, 0x14,0x7F,0x14,0x7F,0x14,
    0x24,0x2A,0x7F,0x2A,0x12, 0x23,0x13,0x08,0x64,0x62, 0x36,0x49,0x55,0x22,0x50, 0x00,0x05,0x03,0x00,0x00,
    0x00,0x1C,0x22,0x41,0x00, 0x00,0x41,0x22,0x1C,0x00, 0x14,0x08,0x3E,0x08,0x14, 0x08,0x08,0x3E,0x08,0x08,
    0x00,0x50,0x30,0x00,0x00, 0x08,0x08,0x08,0x08,0x08, 0x00,0x60,0x60,0x00,0x00, 0x20,0x10,0x08,0x04,0x02,
    0x3E,0x51,0x49,0x45,0x3E, 0x00,0x42,0x7F,0x40,0x00, 0x42,0x61,0x51,0x49,0x46, 0x21,0x41,0x45,0x4B,0x31,
    0x18,0x14,0x12,0x7F,0x10, 0x27,0x45,0x45,0x45,0x39, 0x3C,0x4A,0x49,0x49,0x30, 0x01,0x71,0x09,0x05,0x03,
    0x36,0x49,0x49,0x49,0x36, 0x06,0x49,0x49,0x29,0x1E, 0x00,0x36,0x36,0x00,0x00, 0x00,0x56,0x36,0x00,0x00,
    0x08,0x14,0x22,0x41,0x00, 0x14,0x14,0x14,0x14,0x14, 0x00,0x41,0x22,0x14,0x08, 0x02,0x01,0x51,0x09,0x06,
    0x32,0x49,0x79,0x41,0x3E, 0x7E,0x11,0x11,0x11,0x7E, 0x7F,0x49,0x49,0x49,0x36, 0x3E,0x41,0x41,0x41,0x22,
    0x7F,0x41,0x41,0x22,0x1C, 0x7F,0x49,0x49,0x49,0x41, 0x7F,0x09,0x09,0x09,0x01, 0x3E,0x41,0x49,0x49,0x7A,
    0x7F,0x08,0x08,0x08,0x7F, 0x00,0x41,0x7F,0x41,0x00, 0x20,0x40,0x41,0x3F,0x01, 0x7F,0x08,0x14,0x22,0x41,
    0x7F,0x40,0x40,0x40,0x40, 0x7F,0x02,0x0C,0x02,0x7F, 0x7F,0x04,0x08,0x10,0x7F, 0x3E,0x41,0x41,0x41,0x3E,
    0x7F,0x09,0x09,0x09,0x06, 0x3E,0x41,0x51,0x21,0x5E, 0x7F,0x09,0x19,0x29,0x46, 0x46,0x49,0x49,0x49,0x31,
    0x01,0x01,0x7F,0x01,0x01, 0x3F,0x40,0x40,0x40,0x3F, 0x1F,0x20,0x40,0x20,0x1F, 0x3F,0x40,0x38,0x40,0x3F,
    0x63,0x14,0x08,0x14,0x63, 0x07,0x08,0x70,0x08,0x07, 0x61,0x51,0x49,0x45,0x43,
};

/* ---------------- controller init tables ---------------- */
/* MIPI-DCS: cmd, nargs (|0x80 = 150 ms delay after), args... */
static const uint8_t ili9341_init[] PROGMEM = {
    0x01, 0x80,
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,
    0xED, 4, 0x64, 0x03, 0x12, 0x81,
    0xE8, 3, 0x85, 0x00, 0x78,
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
    0xF7, 1, 0x20,
    0xEA, 2, 0x00, 0x00,
    0xC0, 1, 0x23,
    0xC1, 1, 0x10,
    0xC5, 2, 0x3E, 0x28,
    0xC7, 1, 0x86,
    0x36, 1, 0x48,
    0x3A, 1, 0x55,
    0xB1, 2, 0x00, 0x18,
    0xB6, 3, 0x08, 0x82, 0x27,
    0xF2, 1, 0x00,
    0x26, 1, 0x01,
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    0x11, 0x80,
    0x29, 0x80,
};

static const uint8_t st7789_init[] PROGMEM = {
    0x01, 0x80,
    0x11, 0x80,
    0x3A, 1, 0x55,
    0x36, 1, 0x00,
    0x21, 0,
    0x13, 0,
    0x29, 0x80,
};

static const uint8_t mipi_generic_init[] PROGMEM = {
    0x01, 0x80,
    0x11, 0x80,
    0x3A, 1, 0x55,
    0x36, 1, 0x48,
    0x29, 0x80,
};

/* ILI932x family: reg, value (reg 0xFFFF = delay value ms) */
static const uint16_t ili932x_init[] PROGMEM = {
    0x0000, 0x0001, 0xFFFF, 50,
    0x0001, 0x0100, 0x0002, 0x0700, 0x0003, 0x1030, 0x0004, 0x0000,
    0x0008, 0x0202, 0x0009, 0x0000, 0x000A, 0x0000, 0x000C, 0x0000,
    0x000D, 0x0000, 0x000F, 0x0000,
    0x0010, 0x0000, 0x0011, 0x0007, 0x0012, 0x0000, 0x0013, 0x0000, 0xFFFF, 200,
    0x0010, 0x1690, 0x0011, 0x0227, 0xFFFF, 50,
    0x0012, 0x001A, 0xFFFF, 50,
    0x0013, 0x1800, 0x0029, 0x002A, 0xFFFF, 50,
    0x0030, 0x0000, 0x0031, 0x0000, 0x0032, 0x0000, 0x0035, 0x0206,
    0x0036, 0x0808, 0x0037, 0x0007, 0x0038, 0x0201, 0x0039, 0x0000,
    0x003C, 0x0000, 0x003D, 0x0000,
    0x0020, 0x0000, 0x0021, 0x0000,
    0x0050, 0x0000, 0x0051, 0x00EF, 0x0052, 0x0000, 0x0053, 0x013F,
    0x0060, 0xA700, 0x0061, 0x0003, 0x006A, 0x0000,
    0x0090, 0x0010, 0x0092, 0x0000, 0x0093, 0x0003, 0x0095, 0x1100,
    0x0097, 0x0000, 0x0098, 0x0000,
    0x0007, 0x0133,
};

/* ---------------- UART0 ---------------- */
static void uart_init(void)
{
    UBRR0H = 0;
    UBRR0L = 25;                              /* 16 MHz / (16 * 38400) - 1 */
    UCSR0A = 0;
    UCSR0B = (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}
static void uart_putc(char c) { while (!(UCSR0A & (1 << UDRE0))) ; UDR0 = c; }
static void uart_puts(const char *s) { while (*s) uart_putc(*s++); }
static void uart_puts_p(const char *s) { char c; while ((c = pgm_read_byte(s++))) uart_putc(c); }
#define UP(str) uart_puts_p(PSTR(str))
static char hexc(uint8_t n) { n &= 15; return n < 10 ? '0' + n : 'A' + n - 10; }
static void uart_hex8(uint8_t v) { uart_putc(hexc(v >> 4)); uart_putc(hexc(v)); }
static void uart_hex16(uint16_t v) { uart_hex8(v >> 8); uart_hex8(v); }
static void uart_dec(uint16_t v) { char b[6]; utoa(v, b, 10); uart_puts(b); }

/* ---------------- LCD bus ---------------- */
static void bus_restore(void)
{
    PORTF |= CTRL_MASK;
    DDRF  |= CTRL_MASK;
    DDRC   = 0xFF;
}

static void wr8(uint8_t d)
{
    uint8_t f = PORTF;
    PORTC = d;
    PORTF = f & ~WR_BIT;
    PORTF = f | WR_BIT;
}

static void push_color(uint16_t color, uint16_t n)
{
    uint8_t hi = color >> 8, lo = color;
    uint8_t f = PORTF;
    uint8_t wl = f & ~WR_BIT, wh = f | WR_BIT;
    while (n--) {
        PORTC = hi; PORTF = wl; PORTF = wh;
        PORTC = lo; PORTF = wl; PORTF = wh;
    }
}

static void cmd8(uint8_t c)    { RS_CMD(); wr8(c); RS_DATA(); }
static void data8(uint8_t d)   { wr8(d); }
static void cmd16(uint16_t c)  { RS_CMD(); wr8(c >> 8); wr8(c); RS_DATA(); }
static void data16(uint16_t d) { wr8(d >> 8); wr8(d); }
static void reg932x(uint16_t r, uint16_t v) { cmd16(r); data16(v); }

static uint8_t rd8(void)
{
    RD_LOW();
    _delay_us(1);
    uint8_t d = PINC;
    RD_HIGH();
    _delay_us(1);
    return d;
}

static void read_reg(uint16_t reg, uint8_t *buf, uint8_t n)
{
    CS_LOW();
    cmd16(reg);
    DDRC = 0x00;
    PORTC = 0x00;
    _delay_us(2);
    for (uint8_t i = 0; i < n; i++) buf[i] = rd8();
    DDRC = 0xFF;
    CS_HIGH();
}

static void lcd_reset(void)
{
    PORTF |= CTRL_MASK;
    PORTG |= RST_BIT;  _delay_ms(5);
    PORTG &= ~RST_BIT; _delay_ms(20);
    PORTG |= RST_BIT;  _delay_ms(150);
    /* 8-bit bus resync for ILI932x (= 4 NOPs on MIPI controllers) */
    CS_LOW(); RS_CMD();
    for (uint8_t i = 0; i < 4; i++) wr8(0x00);
    RS_DATA(); CS_HIGH();
}

/* ---------------- controller detection / init ---------------- */
enum { FAM_MIPI, FAM_932X };
static uint8_t  lcd_family;
static uint16_t lcd_id;
static const char *lcd_name;
static uint8_t  id_r00[2], id_d3[4], id_04[4];

static void lcd_detect(void)
{
    read_reg(0x0000, id_r00, 2);
    read_reg(0x00D3, id_d3, 4);
    read_reg(0x0004, id_04, 4);
    uint16_t r0 = ((uint16_t)id_r00[0] << 8) | id_r00[1];

    lcd_family = FAM_MIPI;
    if (id_d3[2] == 0x93 && id_d3[3] == 0x41) {
        lcd_id = 0x9341; lcd_name = "ILI9341";
    } else if (id_04[1] == 0x85 && id_04[2] == 0x85 && id_04[3] == 0x52) {
        lcd_id = 0x7789; lcd_name = "ST7789";
    } else if (r0 == 0x9320 || r0 == 0x9325 || r0 == 0x9328 || r0 == 0x9331 ||
               r0 == 0x9335 || r0 == 0x5408 || r0 == 0x7783) {
        lcd_id = r0; lcd_family = FAM_932X;
        lcd_name = (r0 == 0x7783) ? "ST7781" : (r0 == 0x5408) ? "SPFD5408" : "ILI932X";
    } else {
        lcd_id = r0 ? r0 : (((uint16_t)id_d3[2] << 8) | id_d3[3]);
        lcd_name = "UNKNOWN";
    }
}

static void mipi_run(const uint8_t *t, uint16_t len)
{
    uint16_t i = 0;
    CS_LOW();
    while (i < len) {
        uint8_t c = pgm_read_byte(t + i++);
        uint8_t n = pgm_read_byte(t + i++);
        cmd8(c);
        for (uint8_t k = 0; k < (n & 0x7F); k++) data8(pgm_read_byte(t + i++));
        if (n & 0x80) _delay_ms(150);
    }
    CS_HIGH();
}

static void r932x_run(const uint16_t *t, uint16_t n)
{
    CS_LOW();
    for (uint16_t i = 0; i < n; i += 2) {
        uint16_t r = pgm_read_word(t + i), v = pgm_read_word(t + i + 1);
        if (r == 0xFFFF) { while (v--) _delay_ms(1); }
        else reg932x(r, v);
    }
    CS_HIGH();
}

/* MIPI RDDPM (0x0A): bit4 = sleep out, bit2 = display on (0x9C when fully up) */
static uint8_t lcd_read_pwr(void)
{
    uint8_t b[2];
    read_reg(0x000A, b, 2);
    return b[1];
}

static void lcd_init(void)
{
    if (lcd_family == FAM_932X)  r932x_run(ili932x_init, sizeof(ili932x_init) / 2);
    else if (lcd_id == 0x9341)   mipi_run(ili9341_init, sizeof(ili9341_init));
    else if (lcd_id == 0x7789)   mipi_run(st7789_init, sizeof(st7789_init));
    else                         mipi_run(mipi_generic_init, sizeof(mipi_generic_init));
}

/* ---------------- drawing ---------------- */
static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    if (lcd_family == FAM_932X) {
        reg932x(0x50, x0); reg932x(0x51, x1);
        reg932x(0x52, y0); reg932x(0x53, y1);
        reg932x(0x20, x0); reg932x(0x21, y0);
        cmd16(0x0022);
    } else {
        cmd8(0x2A); data16(x0); data16(x1);
        cmd8(0x2B); data16(y0); data16(y1);
        cmd8(0x2C);
    }
}

static void fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;
    CS_LOW();
    set_window(x, y, x + w - 1, y + h - 1);
    for (int16_t r = 0; r < h; r++) push_color(c, w);
    CS_HIGH();
}

static void draw_char(int16_t x, int16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t s)
{
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 0x20 || ch > 0x5A) ch = '?';
    uint8_t cols[5];
    for (uint8_t i = 0; i < 5; i++) cols[i] = pgm_read_byte(font5x7 + (ch - 0x20) * 5 + i);
    if (x < 0 || y < 0 || x + 6 * s > LCD_W || y + 8 * s > LCD_H) return;
    CS_LOW();
    set_window(x, y, x + 6 * s - 1, y + 8 * s - 1);
    for (uint8_t row = 0; row < 8; row++)
        for (uint8_t sy = 0; sy < s; sy++)
            for (uint8_t col = 0; col < 6; col++)
                push_color((col < 5 && ((cols[col] >> row) & 1)) ? fg : bg, s);
    CS_HIGH();
}

static void draw_text(int16_t x, int16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t s)
{
    while (*str) { draw_char(x, y, *str++, fg, bg, s); x += 6 * s; }
}

static void dot(int16_t x, int16_t y, uint16_t c) { fill_rect(x - 1, y - 1, 3, 3, c); }

static void draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c)
{
    int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy;
    for (;;) {
        dot(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* small string helpers for the screen */
static char *put_str(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_hex16(char *p, uint16_t v)
{
    for (int8_t sh = 12; sh >= 0; sh -= 4) *p++ = hexc(v >> sh);
    *p = 0; return p;
}
static char *put_dec(char *p, uint16_t v, uint8_t width)
{
    char b[6]; utoa(v, b, 10);
    for (uint8_t n = 0; b[n]; n++) if (width) width--;
    while (width--) *p++ = ' ';
    return put_str(p, b);
}

/* ---------------- misc I/O ---------------- */
static uint8_t sw_idle;

static uint8_t sw_pressed(uint8_t bit) { return (PINE & bit) != (sw_idle & bit); }
static void sw_wait_release(uint8_t bit) { while (sw_pressed(bit)) ; _delay_ms(30); }

static void beep(void)
{
    for (uint8_t i = 0; i < 120; i++) { PORTB ^= BUZ_BIT; _delay_us(250); }
    PORTB &= ~BUZ_BIT;
}

static uint16_t adc_read(uint8_t ch)
{
    ADMUX = (1 << REFS0) | ch;               /* AVCC reference */
    _delay_us(10);
    ADCSRA |= (1 << ADSC); while (ADCSRA & (1 << ADSC)) ;   /* discard first */
    ADCSRA |= (1 << ADSC); while (ADCSRA & (1 << ADSC)) ;
    return ADC;
}

/* ---------------- touch ---------------- */
/* A plate = one analog-capable end (PF bit = ADC channel) + one data-line end (PC bit). */
typedef struct { uint8_t pf, pc; uint16_t adc; } plate_t;
static plate_t  plate[2];
static uint8_t  nplates;
static uint16_t scan_adc[4][8];               /* [PF1..PF4][PC0..PC7] */

#define TOUCH_Z_TH 600

static void touch_find(void)
{
    nplates = 0;
    for (uint8_t a = 1; a <= 4; a++) {
        for (uint8_t d = 0; d < 8; d++) {
            DDRF &= ~CTRL_MASK; PORTF |= CTRL_MASK;     /* candidates: input + pull-up */
            PORTC = 0; DDRC = (1 << d);                 /* only D<d> driven low */
            _delay_us(100);
            uint16_t v = adc_read(a);
            scan_adc[a - 1][d] = v;
            if (v < 300) {
                if (nplates < 2) { plate[nplates].pf = a; plate[nplates].pc = d; plate[nplates].adc = v; }
                nplates++;
            }
        }
    }
    bus_restore();
}

/* drive plate 'drv' (PC end high, PF end low), sense on the other plate's PF end */
static uint16_t touch_axis(uint8_t drv)
{
    const plate_t *p = &plate[drv], *q = &plate[drv ^ 1];
    uint8_t pfb = 1 << p->pf, qfb = 1 << q->pf;
    PORTC = (1 << p->pc);
    DDRC  = 0xFF & ~(1 << q->pc);
    PORTF &= ~(pfb | qfb);
    DDRF   = (DDRF | pfb) & ~qfb;
    _delay_us(30);
    uint16_t v = adc_read(q->pf);
    bus_restore();
    return v;
}

/* plate 0 grounded, plate 1 PF end pulled up: ~1023 = no touch, low = touched */
static uint16_t touch_z(void)
{
    const plate_t *p = &plate[0], *q = &plate[1];
    uint8_t pfb = 1 << p->pf, qfb = 1 << q->pf;
    PORTC = 0;
    DDRC  = 0xFF & ~(1 << q->pc);
    PORTF = (PORTF & ~pfb) | qfb;
    DDRF  = (DDRF | pfb) & ~qfb;
    _delay_us(30);
    uint16_t v = adc_read(q->pf);
    bus_restore();
    return v;
}

static uint16_t median3(uint16_t a, uint16_t b, uint16_t c)
{
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) b = c;
    return a > b ? a : b;
}

static uint8_t touch_get(uint16_t *ra, uint16_t *rb)
{
    if (touch_z() > TOUCH_Z_TH) return 0;
    uint16_t a0 = touch_axis(0), b0 = touch_axis(1);
    uint16_t a1 = touch_axis(0), b1 = touch_axis(1);
    uint16_t a2 = touch_axis(0), b2 = touch_axis(1);
    if (touch_z() > TOUCH_Z_TH) return 0;
    *ra = median3(a0, a1, a2);
    *rb = median3(b0, b1, b2);
    return 1;
}

/* ---------------- calibration ---------------- */
#define CAL_X0 20
#define CAL_Y0 20
#define CAL_X1 219
#define CAL_Y2 299
static uint8_t cal_ok, cal_swap;
static int16_t cal_rx0, cal_rx1, cal_ry0, cal_ry2;

static uint8_t touch_map(uint16_t ra, uint16_t rb, int16_t *x, int16_t *y)
{
    int16_t rx = cal_swap ? rb : ra;
    int16_t ry = cal_swap ? ra : rb;
    int32_t xx = CAL_X0 + (int32_t)(rx - cal_rx0) * (CAL_X1 - CAL_X0) / (cal_rx1 - cal_rx0);
    int32_t yy = CAL_Y0 + (int32_t)(ry - cal_ry0) * (CAL_Y2 - CAL_Y0) / (cal_ry2 - cal_ry0);
    *x = xx; *y = yy;
    return xx >= 0 && xx < LCD_W && yy >= 0 && yy < LCD_H;
}

static void report(void);

static void wait_touch_avg(uint16_t *ra, uint16_t *rb, uint8_t nag)
{
    uint16_t t = 0;
    for (;;) {
        uint16_t a, b;
        if (touch_get(&a, &b)) {
            _delay_ms(30);
            uint32_t sa = 0, sb = 0;
            uint8_t n = 0;
            while (n < 16 && touch_get(&a, &b)) { sa += a; sb += b; n++; _delay_ms(4); }
            if (n == 16) { *ra = sa / 16; *rb = sb / 16; break; }
        }
        _delay_ms(10);
        if (nag && ++t >= 200) { t = 0; report(); }
    }
    beep();
    for (uint8_t rel = 0; rel < 20; ) {
        if (touch_z() > TOUCH_Z_TH) rel++; else rel = 0;
        _delay_ms(5);
    }
}

static void crosshair(int16_t x, int16_t y, uint16_t c)
{
    fill_rect(x - 12, y - 1, 25, 3, c);
    fill_rect(x - 1, y - 12, 3, 25, c);
}

static void calibrate(void)
{
    static const int16_t px[3] = { CAL_X0, CAL_X1, CAL_X0 };
    static const int16_t py[3] = { CAL_Y0, CAL_Y0, CAL_Y2 };
    uint16_t ra[3], rb[3];
    for (;;) {
        fill_rect(0, 0, LCD_W, LCD_H, BLACK);
        draw_text(54, 140, "TOUCH THE +", WHITE, BLACK, 2);
        for (uint8_t i = 0; i < 3; i++) {
            crosshair(px[i], py[i], YELLOW);
            wait_touch_avg(&ra[i], &rb[i], i == 0);
            crosshair(px[i], py[i], BLACK);
            UP("CAL P"); uart_dec(i); UP(": A="); uart_dec(ra[i]); UP(" B="); uart_dec(rb[i]); UP("\r\n");
        }
        uint16_t dax = abs((int16_t)(ra[1] - ra[0])), dbx = abs((int16_t)(rb[1] - rb[0]));
        cal_swap = dbx > dax;
        const uint16_t *rx = cal_swap ? rb : ra, *ry = cal_swap ? ra : rb;
        cal_rx0 = rx[0]; cal_rx1 = rx[1];
        cal_ry0 = ry[0]; cal_ry2 = ry[2];
        if (abs(cal_rx1 - cal_rx0) > 50 && abs(cal_ry2 - cal_ry0) > 50) { cal_ok = 1; return; }
        UP("CAL FAILED, RETRY\r\n");
        draw_text(90, 170, "RETRY", RED, BLACK, 2);
        _delay_ms(1500);
    }
}

/* ---------------- boot diagnostics ---------------- */
#define MAX_TRIES 5
typedef struct {
    uint8_t  pinc_pu;      /* PINC with data lines as inputs + pull-ups (0 bit = held low by shield) */
    uint16_t af[4];        /* PF1..PF4 ADC, floating */
    uint16_t afpu[4];      /* PF1..PF4 ADC, pull-up on */
    uint16_t id;
    uint8_t  pwr;
} bootdiag_t;
static bootdiag_t bd[MAX_TRIES];
static uint8_t boot_tries, boot_pwr;

static void bus_snapshot(bootdiag_t *d)
{
    DDRC = 0x00; PORTC = 0xFF;
    DDRF &= ~CTRL_MASK; PORTF &= ~CTRL_MASK;
    _delay_ms(2);
    d->pinc_pu = PINC;
    for (uint8_t i = 0; i < 4; i++) d->af[i] = adc_read(i + 1);
    PORTF |= CTRL_MASK;
    _delay_ms(2);
    for (uint8_t i = 0; i < 4; i++) d->afpu[i] = adc_read(i + 1);
    PORTC = 0x00;
    PORTF &= ~CTRL_MASK;                      /* leave every LCD pin as plain input */
}

/* tri-state every LCD pin for a while (same as what an ISP reset does) */
static void bus_release(uint16_t ms)
{
    DDRC = 0x00; PORTC = 0x00;
    DDRF &= ~CTRL_MASK; PORTF &= ~CTRL_MASK;
    DDRG &= ~RST_BIT; PORTG &= ~RST_BIT;
    while (ms--) _delay_ms(1);
    PORTG |= RST_BIT; DDRG |= RST_BIT;
    bus_restore();
}

static void print_try(uint8_t n)
{
    const bootdiag_t *d = &bd[n];
    UP("TRY "); uart_dec(n + 1);
    UP(": pinc_pu="); uart_hex8(d->pinc_pu);
    UP(" pf_float="); for (uint8_t i = 0; i < 4; i++) { uart_dec(d->af[i]); uart_putc(i < 3 ? ',' : ' '); }
    UP("pf_pullup="); for (uint8_t i = 0; i < 4; i++) { uart_dec(d->afpu[i]); uart_putc(i < 3 ? ',' : ' '); }
    UP("id="); uart_hex16(d->id); UP(" pwr="); uart_hex8(d->pwr); UP("\r\n");
}

/* ---------------- report ---------------- */

static void report(void)
{
    UP("\r\n=== JKIT TFT TEST ===\r\nREG00 :");
    for (uint8_t i = 0; i < 2; i++) { uart_putc(' '); uart_hex8(id_r00[i]); }
    UP("\r\nREGD3 :");
    for (uint8_t i = 0; i < 4; i++) { uart_putc(' '); uart_hex8(id_d3[i]); }
    UP("\r\nREG04 :");
    for (uint8_t i = 0; i < 4; i++) { uart_putc(' '); uart_hex8(id_04[i]); }
    UP("\r\nID    : "); uart_hex16(lcd_id); uart_putc(' '); uart_puts(lcd_name);
    if (lcd_family == FAM_932X) UP(" (ILI932x init)\r\n");
    else                        UP(" (MIPI init)\r\n");
    UP("BOOT  : tries="); uart_dec(boot_tries); UP(" pwr=0x"); uart_hex8(boot_pwr); UP("\r\n");
    for (uint8_t i = 0; i < boot_tries; i++) print_try(i);

    UP("TOUCH SCAN adc (row=PF1..PF4 / A0..A3, col=LCD_D0..D7, <300 = connected)\r\n");
    for (uint8_t a = 0; a < 4; a++) {
        UP("  A"); uart_dec(a); UP(":");
        for (uint8_t d = 0; d < 8; d++) { uart_putc(' '); uart_dec(scan_adc[a][d]); }
        UP("\r\n");
    }
    UP("TOUCH : ");
    if (nplates == 2) {
        for (uint8_t i = 0; i < 2; i++) {
            UP("plate"); uart_dec(i); UP("=A"); uart_dec(plate[i].pf - 1);
            UP("(PF"); uart_dec(plate[i].pf); UP(")-LCD_D"); uart_dec(plate[i].pc);
            UP("(PC"); uart_dec(plate[i].pc); UP(") ");
        }
        UP("\r\n");
    } else {
        UP("NOT FOUND, connections="); uart_dec(nplates); UP("\r\n");
    }
    if (cal_ok) {
        UP("CAL   : swap="); uart_dec(cal_swap);
        UP(" rx0="); uart_dec(cal_rx0); UP(" rx1="); uart_dec(cal_rx1);
        UP(" ry0="); uart_dec(cal_ry0); UP(" ry2="); uart_dec(cal_ry2); UP("\r\n");
    }
}

/* ---------------- screens ---------------- */
static void id_line(char *buf)
{
    char *p = put_str(buf, "ID ");
    p = put_hex16(p, lcd_id);
    p = put_str(p, " ");
    put_str(p, lcd_name);
}

static void test_screen(void)
{
    char buf[24];
    static const uint16_t bars[4] = { RED, GREEN, BLUE, WHITE };

    fill_rect(0, 0, LCD_W, LCD_H, BLACK);
    draw_text(6, 4, "JKIT TFT TEST", WHITE, BLACK, 2);
    id_line(buf);
    draw_text(6, 24, buf, YELLOW, BLACK, 2);
    {
        char *p = put_str(buf, "BOOT ");
        p = put_dec(p, boot_tries, 0);
        p = put_str(p, " PWR ");
        *p++ = hexc(boot_pwr >> 4); *p++ = hexc(boot_pwr); *p = 0;
        draw_text(6, 64, buf, boot_tries == 1 ? WHITE : CYAN, BLACK, 2);
    }

    for (uint8_t i = 0; i < 4; i++) {
        fill_rect(i * 60, 90, 60, 90, bars[i]);
        draw_char(i * 60 + 24, 96, "RGBW"[i], BLACK, bars[i], 2);
    }
    for (uint16_t x = 0; x < LCD_W; x++) {
        uint16_t r5 = x * 32 / LCD_W, g6 = x * 64 / LCD_W;
        fill_rect(x, 190, 1, 30, r5 << 11);
        fill_rect(x, 222, 1, 30, g6 << 5);
        fill_rect(x, 254, 1, 30, r5);
        fill_rect(x, 286, 1, 30, (r5 << 11) | (g6 << 5) | r5);
    }
}

static void touch_line(void)
{
    char buf[24], *p = buf;
    if (nplates == 2) {
        p = put_str(p, "TOUCH");
        for (uint8_t i = 0; i < 2; i++) {
            p = put_str(p, " A"); p = put_dec(p, plate[i].pf - 1, 0);
            p = put_str(p, "-D"); p = put_dec(p, plate[i].pc, 0);
        }
        draw_text(6, 44, buf, GREEN, BLACK, 2);
    } else {
        draw_text(6, 44, "TOUCH NOT FOUND", RED, BLACK, 2);
    }
}

#define HDR_H 42

static void draw_header(void)
{
    char buf[24];
    fill_rect(0, 0, LCD_W, HDR_H, BLACK);
    id_line(buf);
    draw_text(4, 2, buf, YELLOW, BLACK, 2);
    draw_text(4, 21, "SW1 CLEAR   SW2 REPORT", WHITE, BLACK, 1);
}

static void show_raw(uint16_t ra, uint16_t rb, int16_t x, int16_t y)
{
    char buf[40], *p = buf;
    p = put_str(p, "A="); p = put_dec(p, ra, 4);
    p = put_str(p, " B="); p = put_dec(p, rb, 4);
    p = put_str(p, " X="); p = put_dec(p, x, 3);
    p = put_str(p, " Y="); p = put_dec(p, y, 3);
    draw_text(4, 31, buf, CYAN, BLACK, 1);
    uart_puts(buf); UP("\r\n");
}

static void draw_mode(void)
{
    int16_t lx = -1, ly = -1;
    uint8_t miss = 0, tick = 0;

    draw_header();
    fill_rect(0, HDR_H, LCD_W, LCD_H - HDR_H, WHITE);
    for (;;) {
        if (sw_pressed(SW1_BIT)) { fill_rect(0, HDR_H, LCD_W, LCD_H - HDR_H, WHITE); sw_wait_release(SW1_BIT); }
        if (sw_pressed(SW2_BIT)) { report(); sw_wait_release(SW2_BIT); }

        uint16_t ra, rb;
        int16_t x, y;
        if (touch_get(&ra, &rb) && touch_map(ra, rb, &x, &y)) {
            miss = 0;
            if (y > HDR_H + 1 && x > 0 && x < LCD_W - 1 && y < LCD_H - 1) {
                if (lx >= 0 && abs(x - lx) < 40 && abs(y - ly) < 40) draw_line(lx, ly, x, y, BLACK);
                else dot(x, y, BLACK);
                lx = x; ly = y;
            }
            if (++tick >= 20) { tick = 0; show_raw(ra, rb, x, y); }
        } else if (miss < 255 && ++miss > 3) {
            lx = -1;
        }
    }
}

/* ---------------- main ---------------- */
int main(void)
{
    uint8_t m = MCUCSR | (1 << JTD);          /* JTAG off: write twice within 4 cycles */
    MCUCSR = m;
    MCUCSR = m;

    DDRA = 0xFF; PORTA = 0x00;                /* LEDs */
    DDRG |= FND_SEL;                          /* FND select off; LCD pins stay Hi-Z for now */
    PORTG &= ~FND_SEL;
    DDRB |= BUZ_BIT; PORTB &= ~BUZ_BIT;
    DDRE &= ~(SW1_BIT | SW2_BIT);
    PORTE |= SW1_BIT | SW2_BIT;
    uart_init();
    ADCSRA = (1 << ADEN) | 7;                 /* ADC on, /128 = 125 kHz */
    _delay_ms(20);
    sw_idle = PINE & (SW1_BIT | SW2_BIT);

    UP("\r\nJKIT TFT TEST boot\r\n");
    /* Don't drive any shield pin until its own supply has had time to come up.
       TRY 1's snapshot is therefore the shield's state before we ever drove it. */
    _delay_ms(1000);
    for (boot_tries = 1; ; boot_tries++) {
        bootdiag_t *d = &bd[boot_tries - 1];
        bus_snapshot(d);
        bus_restore();
        PORTG |= RST_BIT; DDRG |= RST_BIT;
        lcd_reset();
        lcd_detect();
        lcd_init();
        boot_pwr = d->pwr = lcd_read_pwr();
        d->id = lcd_id;
        print_try(boot_tries - 1);
        if (lcd_family == FAM_932X || (boot_pwr & 0x14) == 0x14 || boot_tries >= MAX_TRIES) break;
        bus_release(1000);
    }
    PORTA = lcd_id & 0xFF;
    test_screen();

    touch_find();
    touch_line();
    report();
    beep();

    if (nplates != 2) {
        for (;;) { _delay_ms(2000); report(); }
    }
    _delay_ms(4000);
    calibrate();
    report();
    draw_mode();
}
