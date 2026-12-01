# Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
#
#   make                 build build/firmware.hex
#   make flash           upload (UART select switch UP = PIC); PORT=COM8 by default
#   make fuses           read fuses only
#   make test            build and run the host unit tests of firmware/src/core
#   make clean
#
# firmware/src/core  hardware independent, also compiled for the PC tests
# firmware/src/hal   ATmega128 / shield drivers
# firmware/src/app   screens and modes

MCU        := atmega128
F_CPU      := 16000000UL
PORT       ?= COM8
PROGRAMMER ?= stk500v2
BAUD       ?= 115200

BUILD   := build
SRC_DIR := firmware/src
FW_SRC  := $(wildcard $(SRC_DIR)/core/*.c $(SRC_DIR)/hal/*.c $(SRC_DIR)/app/*.c)
FW_OBJ  := $(patsubst $(SRC_DIR)/%.c,$(BUILD)/fw/%.o,$(FW_SRC))
INC     := -I$(SRC_DIR) -I$(SRC_DIR)/core -I$(SRC_DIR)/hal -I$(SRC_DIR)/app

AVR_CFLAGS  := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -std=gnu11 -g \
               -Wall -Wextra -Werror -ffunction-sections -fdata-sections -MMD -MP $(INC)
AVR_LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections -Wl,-Map=$(BUILD)/firmware.map
AVR_LIBS    := -lm
AVRDUDE     := avrdude -c $(PROGRAMMER) -P $(PORT) -b $(BAUD) -p m128

HOST_SRC    := $(wildcard $(SRC_DIR)/core/*.c) $(wildcard tests/*.c)
HOST_HDR    := $(wildcard $(SRC_DIR)/core/*.h) $(wildcard tests/*.h)
HOST_BIN    := $(BUILD)/test/run_tests.exe
HOST_CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -DHOST_TEST $(INC) -Itests

# file operations through Python so the same Makefile works from bash, cmd and PowerShell
PY    := python
MKDIR := $(PY) -c "import os,sys;[os.makedirs(d,exist_ok=True) for d in sys.argv[1:]]"
RMDIR := $(PY) -c "import shutil,sys;[shutil.rmtree(d,ignore_errors=True) for d in sys.argv[1:]]"

all: $(BUILD)/firmware.hex size

$(BUILD)/fw/%.o: $(SRC_DIR)/%.c
	@$(MKDIR) $(dir $@)
	avr-gcc $(AVR_CFLAGS) -c -o $@ $<

$(BUILD)/firmware.elf: $(FW_OBJ)
	avr-gcc $(AVR_LDFLAGS) -o $@ $^ $(AVR_LIBS)

$(BUILD)/firmware.hex: $(BUILD)/firmware.elf
	avr-objcopy -O ihex -R .eeprom $< $@

size: $(BUILD)/firmware.elf
	@avr-size $<

flash: $(BUILD)/firmware.hex
	$(AVRDUDE) -U flash:w:$<:i

fuses:
	$(AVRDUDE) -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h

test: $(HOST_BIN)
	./$(HOST_BIN)

$(HOST_BIN): $(HOST_SRC) $(HOST_HDR)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -o $@ $(HOST_SRC) -lm

clean:
	$(RMDIR) $(BUILD)

-include $(FW_OBJ:.o=.d)

.PHONY: all size flash fuses test clean
