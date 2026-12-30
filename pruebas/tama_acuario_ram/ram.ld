ENTRY(entrada)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 8K }
SECTIONS {
  .todo : { KEEP(*(.entrada)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } > RAM
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  mem = _ebss;
  /* El codigo de arranque ocupa el lugar de mem, de la pila y (si SOLAPA) de .bss, que se limpia despues */
  .inicio (SOLAPA ? _sbss : _ebss) : { *(.prepara) *(.prepara_datos) _fin_prepara = .; *(.inicio) *(.inicio_datos) . = ALIGN(4); _fin_inicio = .; } > RAM
}
PILA = 0x20002000 - (mem + MEM_BYTES);
ASSERT(PILA >= 280, "queda poca pila de ejecucion")
ASSERT(SOLAPA || _fin_prepara <= mem + LINEA_BYTES, "iniciar() no cabe debajo de linea[]")
ASSERT(_fin_inicio <= 0x20002000 - 140, "el arranque pisa la pila de ejecucion")
