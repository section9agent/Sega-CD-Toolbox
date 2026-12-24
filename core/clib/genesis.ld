OUTPUT_ARCH(m68k)
ENTRY(_boot)
SECTIONS { . = 0x200000; .text : { *(.vectors) *(.text*) *(.rodata*) . = ALIGN(4); _etext = .; }
 .data 0xFF0000 : AT(_etext) { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; }
 .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
