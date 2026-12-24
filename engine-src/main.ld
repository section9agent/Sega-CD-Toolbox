OUTPUT_ARCH(m68k)
ENTRY(start)
SECTIONS { . = 0xFF1000;
 .all : { *(.header) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
 _main_size = . - 0xFF1000;
 .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _end = .; }
 ASSERT(_end < 0xFFF900, "main program too big")
 /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
