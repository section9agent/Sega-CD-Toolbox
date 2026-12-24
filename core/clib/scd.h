/* scd.h - tiny Genesis library for C programs built by Sega CD Toolbox */
#ifndef SCD_H
#define SCD_H
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16; typedef unsigned long u32; typedef long s32;
#define VDP_CTRL (*(volatile u16*)0xC00004)
#define VDP_CTRL_L (*(volatile u32*)0xC00004)
#define VDP_DATA (*(volatile u16*)0xC00000)
enum { BTN_UP=1, BTN_DOWN=2, BTN_LEFT=4, BTN_RIGHT=8, BTN_B=16, BTN_C=32, BTN_A=64, BTN_START=128 };
extern volatile u16 vbl_count;
extern void (*vblank_cb)(void);
void vdp_init(void);                                  /* 320x224, plane A $C000, plane B $E000, font loaded at tile 1 */
void vdp_reg(u16 reg,u16 value);
void vram_write(u16 addr,const void *src,u16 bytes);
void pal_set(u16 index,const u16 *colors,u16 count);
void text(u16 x,u16 y,const char *s,u16 palette);     /* draws on plane A */
void sprite(u16 n,s16 x,s16 y,u16 size,u16 tile);     /* n 0-79 */
void sprites_update(u16 count);
void wait_vblank(void);
u16  pad(void);
#endif
