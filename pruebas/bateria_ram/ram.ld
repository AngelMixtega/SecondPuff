ENTRY(entrada)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 7424 }   /* deja 768 bytes de pila */
SECTIONS {
  .todo : { KEEP(*(.entrada)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } > RAM
  /* El codigo de arranque y mem[] comparten la misma zona */
  .inicio : { mem = .; *(.inicio) *(.inicio_datos) . = ALIGN(4); . = MAX(., 1280); } > RAM
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
