#!/bin/sh
# Uso: sh compilar.sh   (genera firmware.elf y firmware.bin)
cd "$(dirname "$0")" || exit 1
# Usa el compilador del PATH; si no esta, busca la instalacion normal de Windows. Tambien se puede dar: CRUZ=/ruta/arm-none-eabi- sh compilar.sh
if [ -z "$CRUZ" ]; then
  if command -v arm-none-eabi-gcc >/dev/null; then CRUZ=arm-none-eabi-
  else for d in "/c/Program Files/Arm/"*/*/bin "/c/Program Files (x86)/"*arm*/*/bin; do [ -x "$d/arm-none-eabi-gcc.exe" ] && CRUZ="$d/arm-none-eabi-"; done; fi
fi
[ -n "$CRUZ" ] || { echo "No encuentro arm-none-eabi-gcc"; exit 1; }
PY=$(command -v python3 >/dev/null && python3 -c "" 2>/dev/null && echo python3 || echo python)
[ -f imagenes.bin ] && [ -f imagenes.h ] || $PY imagenes.py || exit 1
"${CRUZ}gcc" -mcpu=cortex-m0 -mthumb ${OPT:--Os} -g -flto=1 -ffreestanding -fno-strict-aliasing -fno-tree-loop-distribute-patterns -ffunction-sections -Wall -Wextra -Wno-misleading-indentation -Wno-lto-type-mismatch \
  -nostdlib -Wl,--gc-sections,--no-warn-rwx-segments -T flash.ld base.c registro.c menu.c tamagotchi.c acuario.c planta.c lava.c reloj.c pomodoro.c dado.c flappy.c carta.c animaciones.c fondos.c placa.c -lgcc -o firmware.elf || exit 1
"${CRUZ}objcopy" -O binary firmware.elf firmware.bin
"${CRUZ}size" firmware.elf
"${CRUZ}gcc" -mcpu=cortex-m0 -mthumb -Os -g -ffreestanding -Wall -Wextra -nostdlib -Wl,--no-warn-rwx-segments -T grabador/ram.ld grabador/grabador.c -o grabador/grabador.elf || exit 1
$PY grabador/generar.py
