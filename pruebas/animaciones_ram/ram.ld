ENTRY(entrada)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 7K }
SECTIONS {
  .todo : { KEEP(*(.entrada)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } > RAM
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
