ENTRY(reset_handler)
/* Desde 0x0800F000 se guardan los ajustes y, desde 0x0800F800, la mascota */
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 60K  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 8K }
_pila = 0x20002000;
SECTIONS {
  .text : { KEEP(*(.vectores)) *(.text*) *(.rodata*) . = ALIGN(4); _ldata = .; } > FLASH
  .data : { _sdata = .; *(.data*) *(.ramfunc*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  /DISCARD/ : { *(.ARM.exidx*) }
}
ASSERT(_ebss <= 0x20002000 - 700, "queda poca pila de ejecucion")
