/* Loader for rebuilt Genesis programs: reads GAME.BIN into 2M word RAM and hands it to the main CPU. */
#include "proto.h"
#define R8(a) (*(volatile u8*)(a))
#define STAT ((volatile u16*)0xFF8020)
static inline u16 div16(u32 a,u16 b){ __asm__("divu.w %1,%0":"+d"(a):"dm"(b)); return (u16)a; }
extern volatile u16 ticks; volatile u16 ticks;
extern struct { u8 magic[4]; u32 main_lba, main_n, toc_lba, toc_n; } patch;
int bios(int,const void*); int cdc_read(u32*); int cdc_trn(void*,u32*); u16 bios_status(void);
u32 tab_mask[1]; u16 tab_xor[1], tab_b[1];
/* ---------- CD reader: one job at a time (stream or file) ---------- */
static struct { u32 lba,n; } rd;
static u8 reading, job;          /* job 0 none 1 stream 2 file */
static u8 want_bcd; static u16 rd_timer; static u32 rd_lba, rd_end;
static u32 file_lba; static u16 file_n, file_pending, file_ready;
static u8 *dst;
static u8 bcd75(u32 lba){ u16 f=lba%75UL; return (u8)((div16(f,10)<<4)|(f-div16(f,10)*10)); }
static void rd_begin(u32 lba,u32 n){ bios(0x89,0); R8(0xFF8004)=3; rd.lba=lba; rd.n=n; bios(0x20,&rd); reading=1; rd_lba=lba; rd_end=lba+n; want_bcd=bcd75(lba); rd_timer=ticks; }
static void rd_stop(void){ if(reading){ bios(0x89,0); reading=0; } }
/* returns 1 when one sector was stored */
static u16 rd_poll(u8 *to){
	u32 h; u16 i;
	if(bios(0x8A,0)){ if((u16)(ticks-rd_timer)>180) rd_begin(rd_lba,rd_end-rd_lba); return 0; }
	if(cdc_read(&h)) return 0;
	for(i=0;i<0x800 && !(R8(0xFF8004)&0x40);i++);
	if(cdc_trn(to,&h)){ bios(0x8D,0); rd_begin(rd_lba,rd_end-rd_lba); return 0; }
	bios(0x8D,0);
	if((u8)(h>>8)!=want_bcd){ /* lost our place: go back and re-read */ rd_begin(rd_lba,rd_end-rd_lba); return 0; }
	rd_lba++; rd_timer=ticks;
	if((want_bcd&15)==9) want_bcd+=7; else want_bcd++;
	if(want_bcd==0x75) want_bcd=0;
	return 1;
}

void submain(void){ static const u16 drv[2]={0x01FF,0}; u16 i; bios(0x10,drv); i=ticks; while((bios_status()&0xF000)&&(u16)(ticks-i)<900);
	R8(0xFF8003)=0; while(!(R8(0xFF8003)&2)); dst=(u8*)0x80000UL; rd_begin(patch.main_lba,patch.main_n); while(rd_lba!=rd_end) if(rd_poll(dst)) dst+=2048; rd_stop();
	STAT[1]=1; R8(0xFF8003)=1; for(;;); }
