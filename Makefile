# Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
#
#   make                 build build/firmware.hex
#   make flash           upload (UART select switch UP = PIC); PORT=COM8 by default
#   make fuses           read fuses only
#   make test            host unit tests of firmware/src/core + generated-file checks
#   make venv            create .venv with the Python tools' packages (tools/requirements.txt)
#   make fonts           regenerate firmware/src/core/font_data.c from the UI strings
#   make sim             render the app screens on the PC to build/sim/*.png
#   make model           train + quantize the recognizer, regenerate core/model_weights.c
#   make eval            firmware kernel vs TFLite on the full test sets (FIRMWARE_EVAL.md)
#   make bench           recognition time on the ATmega128 via a cycle-counting emulator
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
FW_ASM  := $(wildcard $(SRC_DIR)/hal/*.S)
FW_OBJ  := $(patsubst $(SRC_DIR)/%.c,$(BUILD)/fw/%.o,$(FW_SRC)) $(patsubst $(SRC_DIR)/%.S,$(BUILD)/fw/%.o,$(FW_ASM))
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

# PC simulator of the screens: core + app (without the AVR-only parts) + tests/sim
SIM_APP     := $(filter-out $(SRC_DIR)/app/main.c $(SRC_DIR)/app/sounds.c,$(wildcard $(SRC_DIR)/app/*.c))
SIM_COMMON  := $(wildcard $(SRC_DIR)/core/*.c) $(SIM_APP) $(filter-out tests/sim/ui_sim.c,$(wildcard tests/sim/*.c))
SIM_SRC     := $(SIM_COMMON) tests/sim/ui_sim.c
SIM_HDR     := $(wildcard $(SRC_DIR)/*/*.h) $(wildcard tests/sim/*.h) $(wildcard tests/app/*.h)
SIM_BIN     := $(BUILD)/sim/ui_sim.exe

# app tests: the screens run on the simulated HAL, driven with synthetic input
APP_SRC     := $(SIM_COMMON) $(wildcard tests/app/*.c)
APP_BIN     := $(BUILD)/sim/app_tests.exe

# PC build of the firmware's stroke preprocessing, used to render synthetic training data
RENDER_BIN  := $(BUILD)/tools/render_strokes.exe
RENDER_SRC  := tools/model/render_strokes.c $(SRC_DIR)/core/stroke.c $(SRC_DIR)/core/preprocess.c

EVAL_BIN    := $(BUILD)/tools/eval_firmware.exe
RECOG_SRC   := $(SRC_DIR)/core/mlp.c $(SRC_DIR)/core/recog.c $(SRC_DIR)/core/preprocess.c \
               $(SRC_DIR)/core/stroke.c $(SRC_DIR)/core/model_weights.c $(SRC_DIR)/core/model_selftest.c
EVAL_SRC    := tools/model/eval_firmware.c $(RECOG_SRC)

# timing benchmark: firmware sources for the ATmega128, run on tools/bench/avrsim.py
BENCH_SRC   := tools/bench/bench.c $(RECOG_SRC) $(FW_ASM)
BENCH_ELF   := $(BUILD)/bench/bench.elf

# file operations through Python so the same Makefile works from bash, cmd and PowerShell
PY    := python
MKDIR := $(PY) -c "import os,sys;[os.makedirs(d,exist_ok=True) for d in sys.argv[1:]]"
RMDIR := $(PY) -c "import shutil,sys;[shutil.rmtree(d,ignore_errors=True) for d in sys.argv[1:]]"

# Python tools run in the project virtualenv
VENV_PY := .venv/Scripts/python.exe

all: $(BUILD)/firmware.hex size

$(BUILD)/fw/%.o: $(SRC_DIR)/%.c
	@$(MKDIR) $(dir $@)
	avr-gcc $(AVR_CFLAGS) -c -o $@ $<

$(BUILD)/fw/%.o: $(SRC_DIR)/%.S
	@$(MKDIR) $(dir $@)
	avr-gcc -mmcu=$(MCU) -c -o $@ $<

$(BUILD)/firmware.elf: $(FW_OBJ)
	avr-gcc $(AVR_LDFLAGS) -o $@ $^ $(AVR_LIBS)

$(BUILD)/firmware.hex: $(BUILD)/firmware.elf
	avr-objcopy -O ihex -R .eeprom $< $@

size: $(BUILD)/firmware.elf
	@avr-size $<
	@$(PY) tools/scripts/check_size.py $<

flash: $(BUILD)/firmware.hex
	$(AVRDUDE) -U flash:w:$<:i

fuses:
	$(AVRDUDE) -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h

test: $(HOST_BIN) $(APP_BIN) fonts-check
	./$(HOST_BIN)
	./$(APP_BIN)
	$(VENV_PY) -m unittest discover -s tools/uart -p "test_*.py"

sim: $(SIM_BIN)
	./$(SIM_BIN) $(BUILD)/sim
	$(VENV_PY) tools/scripts/ppm_to_png.py $(BUILD)/sim

$(SIM_BIN): $(SIM_SRC) $(SIM_HDR)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -Itests/sim -o $@ $(SIM_SRC) -lm

$(APP_BIN): $(APP_SRC) $(SIM_HDR)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -Itests/sim -Itests/app -o $@ $(APP_SRC) -lm

tools: $(RENDER_BIN)

$(RENDER_BIN): $(RENDER_SRC) $(wildcard $(SRC_DIR)/core/*.h)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -O2 -o $@ $(RENDER_SRC)

model: $(RENDER_BIN)
	$(VENV_PY) tools/model/train.py

$(EVAL_BIN): $(EVAL_SRC) $(wildcard $(SRC_DIR)/core/*.h)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -O2 -o $@ $(EVAL_SRC) -lm

eval: $(EVAL_BIN) $(RENDER_BIN)
	$(VENV_PY) tools/model/eval_firmware.py

$(BENCH_ELF): $(BENCH_SRC) $(wildcard $(SRC_DIR)/core/*.h)
	@$(MKDIR) $(dir $@)
	avr-gcc -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DMLP_BENCH_MARK -Os -std=gnu11 -Wall -Wextra -Werror \
	        -ffunction-sections -fdata-sections -Wl,--gc-sections $(INC) -o $@ $(BENCH_SRC) -lm

bench: $(BENCH_ELF)
	avr-objcopy -O binary -R .eeprom $(BENCH_ELF) $(BUILD)/bench/bench.bin
	$(PY) tools/bench/bench.py $(BUILD)/bench/bench.bin

venv:
	$(PY) -m venv .venv
	$(VENV_PY) -m pip install -r tools/requirements.txt

fonts:
	$(VENV_PY) tools/fontgen/gen_font.py --preview

fonts-check:
	$(VENV_PY) tools/fontgen/gen_font.py --check

$(HOST_BIN): $(HOST_SRC) $(HOST_HDR)
	@$(MKDIR) $(dir $@)
	gcc $(HOST_CFLAGS) -o $@ $(HOST_SRC) -lm

clean:
	$(RMDIR) $(BUILD)

-include $(FW_OBJ:.o=.d)

.PHONY: all size flash fuses test sim tools model eval bench venv fonts fonts-check clean
