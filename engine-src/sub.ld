OUTPUT_ARCH(m68k)
ENTRY(submain)
SECTIONS { . = 0x6000;
 .all : { *(.header) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
 _sp_size = . - 0x6000;
 .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _end = .; }
 /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
