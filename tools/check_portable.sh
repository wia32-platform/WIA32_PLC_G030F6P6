#!/bin/bash
# Checks that the core is platform-independent: builds VM/src + Platform/Template for Cortex-M0+
# WITHOUT any MCU headers and links them. Success = (1) the core does not depend on the MCU,
# (2) the Template stubs cover the entire VM/port/ contract (no undefined symbols).
# Requires arm-none-eabi-gcc.  Can be run from any directory.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; OUT="$(mktemp -d)"
CF="-mcpu=cortex-m0plus -mthumb -std=gnu11 -Os -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter"
INC="-I$ROOT/VM/inc -I$ROOT/VM/port -I$ROOT/Platform/Template"
for f in "$ROOT"/VM/src/*.c "$ROOT"/Platform/Template/*.c; do
  arm-none-eabi-gcc $CF $INC -c "$f" -o "$OUT/$(basename "$f" .c).o"
done
arm-none-eabi-gcc -mcpu=cortex-m0plus -mthumb -nostartfiles --specs=nosys.specs \
  -Wl,--gc-sections -Wl,-e,main "$OUT"/*.o -o "$OUT/check.elf"
arm-none-eabi-size "$OUT/check.elf"; echo "OK: the core builds without MCU headers"
rm -rf "$OUT"
