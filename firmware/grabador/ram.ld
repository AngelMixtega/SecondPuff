ENTRY(entrada)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 1792 }
SECTIONS { .todo : { KEEP(*(.entrada)) *(.text*) *(.rodata*) *(.data*) *(.bss*) . = ALIGN(4); } > RAM }
