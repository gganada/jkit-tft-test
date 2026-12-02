"""
Post-link checks of build/firmware.elf:
  - all PROGMEM data must end below 64 KiB, because pgm_read_byte() (LPM) only
    reaches the first 64 KiB of flash (the linker puts .progmem first in .text)
  - flash and static RAM usage against the ATmega128 limits
"""
import subprocess
import sys

FLASH, SRAM = 128 * 1024, 4 * 1024

elf = sys.argv[1]
syms = {}
for line in subprocess.run(['avr-nm', elf], capture_output=True, text=True, check=True).stdout.splitlines():
    parts = line.split()
    if len(parts) == 3:
        syms[parts[2]] = int(parts[0], 16)

sizes = {}
for line in subprocess.run(['avr-size', '-A', elf], capture_output=True, text=True, check=True).stdout.splitlines():
    parts = line.split()
    if len(parts) >= 2 and parts[0].startswith('.') and parts[1].isdigit():
        sizes[parts[0]] = int(parts[1])

progmem_end = syms.get('__trampolines_start', syms.get('__ctors_start'))
if progmem_end is None:
    sys.exit('check_size: cannot find the end of the progmem area')
flash = sizes.get('.text', 0) + sizes.get('.data', 0)
ram = sizes.get('.data', 0) + sizes.get('.bss', 0) + sizes.get('.noinit', 0)
print(f'flash {flash} B ({flash * 100 / FLASH:.1f} %), static RAM {ram} B ({ram * 100 / SRAM:.1f} %), '
      f'PROGMEM ends at 0x{progmem_end:04X}')
if progmem_end > 0x10000:
    sys.exit('check_size: PROGMEM data crosses 64 KiB; pgm_read_byte() would read wrong data')
if ram > SRAM - 1024:
    sys.exit('check_size: less than 1 KiB of SRAM left for the stack')
