/*
 * board.h - JKIT-128-1 (ATmega128 @16 MHz) + 2.4" ILI9341 touch shield
 *
 * Pin assignments follow the proposal (section 6) and the JKIT-128-1 manual (2.2).
 * Only hardware (hal/) and application (app/) code include this file;
 * core/ code stays hardware independent so it can be unit-tested on the PC.
 */
#ifndef BOARD_H
#define BOARD_H

#define FW_VERSION "1.0"

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

/* ---- LCD 8-bit parallel bus ----
 * LCD_D0..D7 -> PC0..PC7
 * LCD_RD (A0) -> PF1, LCD_WR (A1) -> PF2, LCD_RS (A2) -> PF3, LCD_CS (A3) -> PF4
 * LCD_RST (A4) -> PG4                                                          */
#define LCD_RD_BIT    1
#define LCD_WR_BIT    2
#define LCD_RS_BIT    3
#define LCD_CS_BIT    4
#define LCD_CTRL_MASK ((1 << LCD_RD_BIT) | (1 << LCD_WR_BIT) | (1 << LCD_RS_BIT) | (1 << LCD_CS_BIT))
#define LCD_RST_BIT   4                     /* port G */

/* The shield must not be driven right after power-on: leave every shield pin
 * Hi-Z for this long before touching the bus (cold-boot white-screen fix).   */
#define LCD_POWERUP_HIZ_MS 1000

/* Display orientation (ILI9341 MADCTL). 1 = landscape 320x240,
 * 3 = landscape rotated by 180 degrees. Touch calibration follows automatically. */
#define LCD_ROTATION 1
#define LCD_W 320
#define LCD_H 240

/* ---- Resistive touch panel (shares LCD pins, found by the bring-up scan) ----
 * plate A: A1 = LCD_WR (PF2, ADC2) <-> LCD_D7 (PC7)
 * plate B: A2 = LCD_RS (PF3, ADC3) <-> LCD_D6 (PC6)                          */
#define TOUCH_A_PF 2
#define TOUCH_A_PC 7
#define TOUCH_B_PF 3
#define TOUCH_B_PC 6

/* ---- On-board parts (JKIT-128-1 manual, table 2.2) ----
 * LEDs PA0..PA7, buzzer PB4 (= OC0), SW1 PE4, SW2 PE5, CDS PF0 (ADC0),
 * FND data PC0..PC7 (shared with the LCD bus), FND select PG0..PG3          */
#define LED_ACTIVE_LOW 0                    /* checked on hardware in Phase 13 */
#define SW_ACTIVE_LOW  1                    /* checked on hardware in Phase 13 */
#define SW1_PIN        4                    /* port E */
#define SW2_PIN        5                    /* port E */
#define BUZZER_PIN     4                    /* port B, OC0 */
#define CDS_ADC_CH     0
#define FND_SEL_MASK   0x0F                 /* port G, held LOW = FND off */

/* ---- UART0 (CP2102, UART select switch = AVR) ---- */
#define UART_BAUD 38400UL

#endif
