# JKIT-128-1 TFT bring-up test
#   make            build main.hex
#   make flash      write flash  (UART select switch -> PIC)
#   make fuses      read fuses only
#   make PORT=COM7 flash

MCU        = atmega128
F_CPU      = 16000000UL
PORT      ?= COM8
PROGRAMMER ?= stk500v2
BAUD      ?= 115200

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -std=gnu11 -Wall -Wextra \
          -ffunction-sections -fdata-sections
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections
AVRDUDE = avrdude -c $(PROGRAMMER) -P $(PORT) -b $(BAUD) -p m128

all: main.hex
	avr-size main.elf

main.elf: main.c
	avr-gcc $(CFLAGS) $(LDFLAGS) -o $@ $<

main.hex: main.elf
	avr-objcopy -O ihex -R .eeprom $< $@

flash: main.hex
	$(AVRDUDE) -U flash:w:main.hex:i

fuses:
	$(AVRDUDE) -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h

.PHONY: all flash fuses
