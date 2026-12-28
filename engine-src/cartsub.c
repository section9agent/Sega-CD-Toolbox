/* Converted cartridge games: loads GAME.BIN into word RAM, then answers MD+ / MSU-MD music commands with the disc's audio tracks.
   Main side: $A12010 command, $A12011 argument, $A1201F goes up by one per command. $A12020: 0 ready, 1 starting, 2 busy. */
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

/* filled in by the disc builder: where each of the patch's tracks is on the disc, and for songs with an intro the second part that repeats.
   start = place on the disc in 1/75 seconds, ticks = whole length in fields, from = where the repeat begins in fields */
struct Trk { u8 disc,loop; u16 ticks; u32 start; u16 from,pad; };
__attribute__((used)) volatile struct { u8 magic[4]; struct Trk t[100]; } TRK={{'T','R','K','S'},{{0,0,0,0,0,0}}};
#define CMDW (*(volatile u16*)0xFF8010)
#define ARG32 (*(volatile u32*)0xFF8012)
#define COLD 0x8000UL
#define CLOCK R8(0xFF801F)
static u16 vol=0x400, askt; static u8 askl; static u16 fade_t; static u8 fading;
/* the song: on=there is one, run=the drive plays it, held=paused by the game, away=stopped because the drive had to read, el=fields played so far */
static u8 song, looping, on, run, held, away, asked; static u16 song_t, el, end_at, quiet_t, seq_done;
#define PGPAGE (*(volatile u16*)0xFF8018)
#define PGSLOT (*(volatile u16*)0xFF801A)
#define PGSEQ (*(volatile u16*)0xFF801C)
static void biosd1(u16 fn,u32 v){ register u32 d0 __asm__("d0")=fn; register u32 d1 __asm__("d1")=v; __asm__ volatile("jsr 0x5F22":"+d"(d0),"+d"(d1)::"a0","a1","cc","memory"); }
static void setvol(u16 v){ biosd1(0x85,v); }
static u32 bcd(u16 v){ u16 t=div16(v,10); return (u32)(t<<4|(u16)(v-t*10)); }
static void start_at(void){ static u16 tr; static u32 tc; const volatile struct Trk*t=&TRK.t[song]; u16 total=t->ticks,span,s; u32 f; away=0; run=0; asked=1; setvol(vol);
	if(looping&&el>=total&&total>t->from){ span=total-t->from; el-=t->from; while(el>=span) el-=span; el+=t->from; }
	if(!el){ tr=t->disc; end_at=!looping?total+20:t->loop?total:0xFFFF; bios(looping?(t->loop?0x11:0x13):0x12,&tr); return; }
	if(!looping&&el+30>=total){ on=0; return; }
	f=t->start+(((u32)el*5)>>2); s=div16(f,75); f-=(u32)s*75; { u16 m=div16(s,60); tc=bcd(m)<<24|bcd(s-m*60)<<16|bcd((u16)f)<<8; } end_at=total; bios(0x14,&tc); }
static void play(u16 t,u16 loop){ if(!t||t>98||!TRK.t[t].disc) return; if(on&&song==t&&askl==loop&&(u16)(ticks-askt)<8&&!fading){ askt=ticks; return; } askt=ticks; askl=loop; fading=0; held=0; song=t; looping=loop; on=1; el=0; if(away) return; start_at(); }
/* called all the time: counts, and steers songs that began in the middle or have an intro */
static void playing(void){ static u16 tr; if(!on||held||away) return; if(!run){ if((bios_status()&0xFF00)==0x100){ run=1; song_t=ticks; } return; } { u16 d=ticks-song_t; song_t+=d; el+=d; } if(el>=end_at){ const volatile struct Trk*t=&TRK.t[song]; if(looping){ el=t->from; if(t->loop||end_at!=0xFFFF){ tr=t->loop?t->loop:t->disc; end_at=0xFFFF; run=0; bios(0x13,&tr); } } else { on=0; bios(3,0); } }
	if(end_at==0xFFFF&&el>=TRK.t[song].ticks) el=TRK.t[song].from; }
static void pause(void){ if(on&&!held){ playing(); held=1; } if(!away) bios(3,0); }
static void command(u16 c){ u8 a=c&255; u32 f;
	switch(c>>8){ case 0x11: play(a,0); break; case 0x12: case 0x1A: play(a,1); break;
	case 0x13: if(!a) pause(); else { u16 n=div16((u32)a*4,5); if(!n)n=1; f=div16(vol,n)+1; if(!away) biosd1(0x86,f); fade_t=ticks+n; fading=1; } break;
	case 0x14: fading=0; if(held){ held=0; song_t=ticks; if(!away){ setvol(vol); if(asked) bios(4,0); else start_at(); } } break;
	case 0x15: vol=(u16)a<<2; if(a==255) vol=0x400; if(!fading&&!away) setvol(vol); break; } }
/* recordings on the sample chip, for games whose sound processor used to fetch them from the cartridge */
struct Vo { u8 prio,kind; u16 at,len,fd,time; };
__attribute__((used)) volatile struct { u8 magic[4]; u32 lba; u16 landing,on; struct Vo v[64]; } VOX={{'V','O','I','C'},0,0,0,{{0,0,0,0,0,0}}};
#define VOICEW (*(volatile u16*)0xFF8016)
#define VMEM 0x78000UL
static void pcm_wait(void){ volatile u16 i; for(i=0;i<4;i++); }
#define PCM(r,x) do{ R8(0xFF0001+(r)*2)=(x); pcm_wait(); }while(0)
static u16 vend; static u8 vprio,vlast;
static void chip_put(u16 to,const u8*s,u16 n){ while(n){ u16 k=0x1000-(to&0xFFF),i; volatile u8*p=(volatile u8*)(0xFF2001UL+((u32)(to&0xFFF)<<1)); if(k>n)k=n; PCM(7,0x80|(to>>12)); for(i=k>>2;i;i--){ *p=*s++; p[2]=*s++; p[4]=*s++; p[6]=*s++; p+=8; } for(i=k&3;i;i--){ *p=*s++; p+=2; } to+=k; n-=k; } PCM(7,0xC0); }
static void voice(void){ u16 w=VOICEW; const volatile struct Vo*v=&VOX.v[w&63]; u16 at; vlast=w>>8; if(!v->kind) return; if(vprio&&(s16)(ticks-vend)<0&&v->prio<vprio) return;
	PCM(8,0xFF); at=v->at; if(v->kind==2){ static const u8 end[2]={255,255}; at=VOX.landing; chip_put(at,(const u8*)(VMEM+((u32)v->at<<2)),v->len); chip_put(at+v->len,end,2); }
	PCM(7,0xC0); PCM(0,0xD0); PCM(1,0xFF); PCM(2,v->fd&255); PCM(3,v->fd>>8); PCM(4,0); PCM(5,0xFF); PCM(6,at>>8); PCM(8,0xFE); vprio=v->prio; vend=ticks+v->time; }
static void voices(void){ if(!VOX.on) return; if((VOICEW>>8)!=vlast) voice(); else if(vprio&&(s16)(ticks-vend)>=0){ vprio=0; PCM(8,0xFF); } }
static void voices_in(void){ u16 k,to=0; u8*b=(u8*)VMEM; PCM(8,0xFF); rd_begin(VOX.lba,48); for(k=0;k<32;){ if(rd_poll(b)){ chip_put(to,b,2048); to+=2048; k++; } } for(;k<48;) if(rd_poll(b)){ b+=2048; k++; } rd_stop(); vlast=VOICEW>>8; }
/* a page of the sleeping half: the drive leaves the song, reads, and goes back once nothing more is asked for a moment */
static void page(void){ u32 lba=patch.toc_lba+((u32)(PGPAGE-2)<<3); u16 q=PGSEQ; if(!away){ playing(); away=1; asked=0; } dst=(u8*)((u32)PGSLOT<<14); rd_begin(lba,8); while(rd_lba!=rd_end) if(rd_poll(dst)) dst+=2048; rd_stop(); seq_done=q; STAT[4]=q; quiet_t=ticks; }
void submain(void){ static const u16 drv[2]={0x01FF,0}; u16 i; u8 last; R8(0xFF8020)=1; bios(0x10,drv); i=ticks; while((bios_status()&0xF000)&&(u16)(ticks-i)<900);
	R8(0xFF8003)=0; while(!(R8(0xFF8003)&2)); dst=(u8*)0x80000UL; rd_begin(patch.main_lba,patch.main_n); while(rd_lba!=rd_end) if(rd_poll(dst)) dst+=2048; rd_stop();
	if(patch.toc_n){ dst=(u8*)COLD; rd_begin(patch.toc_lba,patch.toc_n); while(rd_lba!=rd_end) if(rd_poll(dst)) dst+=2048; rd_stop(); }		/* the sleeping half, as much as fits our own memory */
	if(VOX.on) voices_in();
	last=CLOCK; seq_done=PGSEQ; STAT[4]=seq_done; biosd1(0x85,0x8400); setvol(vol); STAT[1]=1; R8(0xFF8003)=1; R8(0xFF8020)=0;
	for(;;){ voices(); if(PGSEQ!=seq_done){ page(); continue; } if(CLOCK!=last){ u16 c; R8(0xFF8020)=2; last=CLOCK; c=CMDW; command(c); R8(0xFF8020)=0; }
		if(fading&&(s16)(ticks-fade_t)>=0){ fading=0; pause(); if(!away) setvol(vol); }
		if(away&&(u16)(ticks-quiet_t)>=12){ if(on&&!held) start_at(); else { away=0; } } else playing(); } }
