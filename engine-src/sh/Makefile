# needs an sh-elf GCC with SH-2 support (configure --target=sh-elf --with-cpu=m2) and binutils
CC=sh-elf-gcc
F=-m2 -mb -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -Wall -Wno-unused -Wno-parentheses -Wno-misleading-indentation -fno-tree-loop-distribute-patterns -nostdlib
mars.bin: mars.c fx.c crt.S sh.ld sh.h sintab.h
	$(CC) $(F) -T sh.ld -o mars.elf crt.S mars.c fx.c -lgcc -Wl,--build-id=none
	sh-elf-objcopy -O binary -j .text -j .data mars.elf $@
	python3 mkhdr.py mars.elf $@
	cp $@ ../../core/engine/mars.bin
