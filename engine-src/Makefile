P=m68k-linux-gnu-
CF=-m68000 -mstrict-align -fno-store-merging -Os -fomit-frame-pointer -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -Wall -Wno-main -Wno-unused -Wno-misleading-indentation -Wno-dangling-else -Wno-parentheses
B=../build
all: $(B)/sub.bin $(B)/main.bin $(B)/main32.bin $(B)/ip_us.bin $(B)/ip_eu.bin $(B)/ip_jp.bin
$(B)/sub.bin: sub.c sp_head.S proto.h sub.ld
	$(P)gcc $(CF) -c sub.c -o $(B)/sub.o && $(P)gcc $(CF) -c sp_head.S -o $(B)/sph.o && $(P)ld --no-warn-rwx-segments -T sub.ld $(B)/sph.o $(B)/sub.o -o $(B)/sub.elf 2>/dev/null && $(P)objcopy -O binary $(B)/sub.elf $@
$(B)/main.bin: main.c video.c music.c main_head.S proto.h assets.h main.ld
	$(P)gcc $(CF) -c main.c -o $(B)/main.o && $(P)gcc $(CF) -c main_head.S -o $(B)/mainh.o && $(P)ld --no-warn-rwx-segments -T main.ld $(B)/mainh.o $(B)/main.o -o $(B)/main.elf && $(P)objcopy -O binary $(B)/main.elf $@
$(B)/main32.bin: main.c video.c music.c mars68.c main_head.S proto.h assets.h main.ld
	$(P)gcc $(CF) -DMARS -c main.c -o $(B)/main32.o && $(P)gcc $(CF) -c main_head.S -o $(B)/mainh.o && $(P)ld --no-warn-rwx-segments -T main.ld $(B)/mainh.o $(B)/main32.o -o $(B)/main32.elf && $(P)objcopy -O binary $(B)/main32.elf $@
$(B)/ip_%.bin: ip.S security_%.bin
	$(P)gcc -m68000 -c ip.S -o $(B)/ip.o && $(P)ld -Ttext 0 $(B)/ip.o -o $(B)/ip.elf 2>/dev/null; $(P)objcopy -O binary -j .text $(B)/ip.elf $(B)/ipc.bin && cat security_$*.bin $(B)/ipc.bin > $@
loader: glsub.c glip.S
	$(P)gcc $(CF) -c glsub.c -o $(B)/glsub.o && $(P)gcc $(CF) -c sp_head.S -o $(B)/sph.o && $(P)ld -T sub.ld $(B)/sph.o $(B)/glsub.o -o $(B)/glsub.elf 2>/dev/null; $(P)objcopy -O binary $(B)/glsub.elf $(B)/gl_sub.bin
	$(P)gcc -m68000 -c glip.S -o $(B)/glip.o && $(P)ld -Ttext 0 $(B)/glip.o -o $(B)/glip.elf 2>/dev/null; $(P)objcopy -O binary -j .text $(B)/glip.elf $(B)/glipc.bin
	for r in us eu jp; do cat security_$$r.bin $(B)/glipc.bin > $(B)/gl_ip_$$r.bin; done
cart: cartsub.c cartrt.S
	$(P)gcc $(CF) -c cartsub.c -o $(B)/cartsub.o && $(P)gcc $(CF) -DCART -c sp_head.S -o $(B)/sphc.o && $(P)ld --no-warn-rwx-segments -T sub.ld $(B)/sphc.o $(B)/cartsub.o -o $(B)/cartsub.elf && $(P)objcopy -O binary $(B)/cartsub.elf $(B)/cart_sub.bin
	$(P)gcc -m68000 -c cartrt.S -o $(B)/cartrt.o && $(P)ld -Ttext 0 $(B)/cartrt.o -o $(B)/cartrt.elf && $(P)objcopy -O binary -j .text $(B)/cartrt.elf $(B)/cart_rt.bin
