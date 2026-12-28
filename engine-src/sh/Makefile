T=$(HOME)/ext/shgcc
CC=$(T)/inst/bin/sh-elf-gcc
export PATH:=$(T)/inst/bin:$(PATH)
F=-m2 -mb -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -fno-tree-loop-distribute-patterns -nostdlib
mars.bin: mars.c fx.c ui.c font.h crt.S sh.ld sh.h sintab.h mkhdr.py
	$(CC) $(F) -c mars.c && $(CC) $(F) -c fx.c && $(CC) $(F) -Os -c ui.c && $(CC) $(F) -c crt.S
	$(CC) $(F) -T sh.ld -o mars.elf crt.o mars.o fx.o ui.o -lgcc -Wl,--build-id=none
	sh-elf-objcopy -O binary -j .text -j .data mars.elf $@
	sh-elf-objcopy -O binary -j .ovl mars.elf ovl.bin
	python3 mkhdr.py mars.elf $@ ovl.bin
	cp $@ ../../app/core/engine/mars.bin
