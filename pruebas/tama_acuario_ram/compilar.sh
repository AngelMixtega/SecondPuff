#!/bin/sh
# Uso: sh compilar.sh   (genera acuario.elf y tamagotchi.elf)
cd "$(dirname "$0")" || exit 1
CRUZ=${CRUZ:-arm-none-eabi-}      # o CRUZ="/ruta/bin/arm-none-eabi-" sh compilar.sh
hacer() {
  "${CRUZ}gcc" -mcpu=cortex-m0 -mthumb -Os -g -ffreestanding -fno-tree-loop-distribute-patterns -Wall -Wextra $5 $6 $7 $8 -Wno-misleading-indentation -flto -nostdlib \
    -DMEM_BYTES=$2 -Wl,--defsym=MEM_BYTES=$2,--defsym=LINEA_BYTES=$3,--defsym=SOLAPA=$4,--no-check-sections -fno-jump-tables -Wl,--no-warn-rwx-segments -T ram.ld $1.c placa.c -o $1.elf || return 1
  "${CRUZ}size" -A $1.elf | grep -E "^\.(todo|bss|inicio)"; "${CRUZ}nm" $1.elf | grep -E " (PILA|mem|_fin_inicio)$"
}
[ $# = 0 ] && set -- acuario tamagotchi
for p; do echo "== $p"; case $p in acuario) hacer acuario 1448 640 0;; *) hacer tamagotchi 320 320 1 -fno-move-loop-invariants -fno-tree-dominator-opts -fno-tree-loop-im -fno-if-conversion;; esac || exit 1; done
