OUTPUT_FORMAT("elf32-sh") OUTPUT_ARCH(sh)
MEMORY { ram : ORIGIN = 0x06000000, LENGTH = 0xC000 }
SECTIONS { .text : { KEEP(*(.text.start)) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(16); } > ram
 .data : { *(.data .data.*) . = ALIGN(16); _edata = .; } > ram
 .bss (NOLOAD) : { ___bss = .; *(.bss .bss.*) *(COMMON) . = ALIGN(16); ___end = .; } > ram
 /DISCARD/ : { *(.comment) *(.eh_frame) *(.note*) } }
_stack_m = 0x06040000; _stack_s = 0x0603F400;
