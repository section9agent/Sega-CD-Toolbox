/* Sub-CPU: CD streaming, PCM audio clock, video tile decoding. */
#include "proto.h"
#define R8(a) (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define CMD ((volatile u16*)0xFF8010)
#define STAT ((volatile u16*)0xFF8020)
#define WRAM 0xC0000UL
#define CACHE 0x10000UL
#define RING 0x20000UL
#define RING_BYTES 0x60000UL
static inline u16 div16(u32 a,u16 b){ __asm__("divu.w %1,%0":"+d"(a):"dm"(b)); return (u16)a; }
extern volatile u16 ticks; volatile u16 ticks;
extern struct { u8 magic[4]; u32 main_lba, main_n, toc_lba, toc_n; } patch;
int bios(int,const void*); int cdc_read(u32*); int cdc_trn(void*,u32*); u16 bios_status(void);
void copy_long(void*,const void*,u32); void pcm_copy(u8*,const u8*,u32);
const u8 *decode_row(u8*,const u8*,const u8*,u32);
u32 tab_mask[256]; u16 tab_xor[256], tab_b[256];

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

/* ---------- stream state ---------- */
static StreamHdr sh; static u8 hdrbuf[2048] __attribute__((aligned(4))); static u32 hdr_lba;
static u8 streaming, paused, ended, stalled, epoch, first_out;
static u32 fbytes; static u16 ringn; static u32 wr, vn, an, base, clk; static u16 wsec, wslot;
static u16 lastslot; static u8 clk_q; static u8 pcmvol=255; static u8 slotvar[32], prevvar, needsnap;
static u16 deliver, parity, slots;
static u8 *slot_addr(u32 f){ u16 b=(u16)(wr-f); s16 s=(s16)wslot-(s16)b; if(s<0) s+=ringn; return (u8*)(RING+(u32)s*fbytes); }
static u32 phys(u32 f){ if(f<sh.nframes) return f; if(sh.loop==0xFFFFFFFFUL) return f; { u32 l=sh.nframes-sh.loop; f-=sh.loop; while(f>=l) f-=l; return f+sh.loop; } }
static u16 beyond(u32 f){ return sh.loop==0xFFFFFFFFUL && f>=sh.nframes; }
static u16 buffered(void){ u32 lo=vn<an?vn:an; return (u16)(wr-lo); }

/* ---------- PCM ---------- */
static void pcm_delay(void){ volatile u16 i; for(i=0;i<3;i++); }
#define PCM(r,v) do{ R8(0xFF0001+(r)*2)=(v); pcm_delay(); }while(0)
/* sh.rsv&1: each side plays on two channels in step, for twice the level */
static u8 pcm_fresh; static u8 pcm_on(void){ return sh.rsv&1?(sh.ch==2?0xF0:0xFA):(sh.ch==2?0xFC:0xFE); }
static void pcm_rate(u16 fd,u8 vol){ u16 c,n=sh.rsv&1?4:2; for(c=0;c<n;c++){ PCM(7,0xC0|c); PCM(0,vol); PCM(2,fd&255); PCM(3,fd>>8); } }
static void pcm_fill(u8 v){ u16 b,i; for(b=0;b<16;b++){ volatile u8*p=(volatile u8*)0xFF2001; PCM(7,b); for(i=0;i<4096;i++){ *p=v; p+=2; } } }
static void pcm_setup(void){
	static u16 om; u16 c,m=slots*sh.samples; PCM(8,0xFF); if(om&&om!=m){ PCM(7,(om>>12)&15); R8(0xFF2001+2*(om&0xFFF))=0; PCM(7,8+((om>>12)&7)); R8(0xFF2001+2*(om&0xFFF))=0; } om=m; 
	PCM(7,((slots*sh.samples)>>12)&15); R8(0xFF2001+2*((slots*sh.samples)&0xFFF))=0xFF;
	PCM(7,8+(((slots*sh.samples)>>12)&7)); R8(0xFF2001+2*((slots*sh.samples)&0xFFF))=0xFF;
	for(c=0;c<(sh.rsv&1?4:2);c++){ PCM(7,0xC0|c); PCM(0,0); PCM(1,sh.ch==2?(c&1?0xF0:0x0F):0xFF); PCM(2,0); PCM(3,0); PCM(4,0); PCM(5,c&1?0x80:0); PCM(6,c&1?0x80:0); }
	PCM(7,0xC0); PCM(8,pcm_on()); pcm_fresh=1;
}
static void pcm_write(u16 addr,const u8 *s,u16 n){ while(n){ u16 k=0x1000-(addr&0xFFF); if(k>n)k=n; PCM(7,0x80|(addr>>12)); pcm_copy((u8*)(0xFF2001UL+((u32)(addr&0xFFF)<<1)),s,k>>2); s+=k; addr+=k; n-=k; } PCM(7,0xC0); }
static u16 pcm_pos(void){ u8 h,l,h2; do{ h=R8(0xFF0023); l=R8(0xFF0021); h2=R8(0xFF0023); }while(h!=h2); return ((u16)h<<8)|l; }

static void publish(void){ u16 s=0; if(streaming)s|=ST_STREAM; if(stalled)s|=ST_BUFFER; if(ended)s|=ST_ENDED; if(paused)s|=ST_PAUSED;
	STAT[2]=(u16)(clk<<2)|clk_q; STAT[4]=(u16)(clk>>16); STAT[5]=(u16)clk; STAT[6]=buffered(); STAT[3]=s; }

static void clock_service(void){
	u16 p,s; if(!streaming) return;
	if(!stalled && !paused){
		p=pcm_pos(); s=div16(p,sh.samples); if(s>=slots) s=slots-1;
		if(s!=lastslot){ s16 d=(s16)s-(s16)lastslot; if(d<0)d+=slots; if(d<(s16)(slots-2)){ clk+=d; lastslot=s; } }
		clk_q=(u8)div16((u32)(u16)(p-s*sh.samples)<<2,sh.samples)&3;
		if(clk>=an){ if(beyond(clk)){ ended=1; streaming=0; rd_stop(); job=0; } else stalled=1; pcm_rate(0,0); }
	} else if(stalled && !paused){
		if(first_out && (wr>=clk+(sh.type&1?13:16) || beyond(wr)) && (an>=clk+3 || beyond(an))){ stalled=0; if(pcm_fresh && (sh.rsv&1)){ PCM(8,0xFF); pcm_rate(sh.fd,pcmvol); PCM(8,pcm_on()); } else pcm_rate(sh.fd,pcmvol); pcm_fresh=0; }
	}
	publish();
}
static void audio_feed(void){
	const u8*f; u16 at; u32 lim=sh.type==2?5:slots-3;
	if(!streaming || an>=wr || an>=clk+lim) return;
	f=slot_addr(an); at=(u16)((an-base)%slots)*sh.samples;
	if(sh.type==3){ static u8 quiet[1460] __attribute__((aligned(4))); pcm_write(at,quiet,sh.samples); }
	else if(sh.type==1){ const u8*a=f+fbytes-sh.samples*sh.ch; pcm_write(at,a,sh.samples); if(sh.ch==2) pcm_write(0x8000+at,a+sh.samples,sh.samples); }
	else { static u8 cv; u8 v=(u8)CMD[6]&3; if(v>=sh.nvar) v=0; if(an==base||((const MusHdr*)f)->v[v].snaplen) cv=v; v=cv; slotvar[an&31]=v; f+=((const MusHdr*)f)->v[v].pcm; pcm_write(at,f,sh.samples); if(sh.ch==2) pcm_write(0x8000+at,f+sh.samples,sh.samples); }
	an++;
}
static void cd_service(void){
	if(job==2){ if(rd_poll(dst)){ dst+=2048; if(rd_lba==rd_end){ rd_stop(); job=0; file_pending=0; file_ready=1; } } return; }
	if(file_pending && !file_ready && (!streaming || beyond(wr) || (sh.type&1) || buffered()>=20)){ rd_stop(); dst=(u8*)CACHE; job=2; rd_begin(file_lba,file_n); return; }
	if(!streaming){ return; }
	if(job==1 && reading){
		if(rd_poll((u8*)(RING+(u32)wslot*fbytes)+((u32)wsec<<11))){
			if(++wsec==sh.spf){ wsec=0; wr++; if(++wslot==ringn) wslot=0;
				if(beyond(wr) || buffered()>=ringn-1 || rd_lba>=rd_end){ rd_stop(); job=0; } }
		}
	} else if(!beyond(wr) && (buffered()<(ringn>>1) || buffered()+(sh.spf==5?10:ringn>>1)<ringn)){
		u32 p=phys(wr); wsec=0; job=1; rd_begin(sh.data_lba+p*sh.spf,(sh.nframes-p)*sh.spf);
	}
}
static void service(void){ cd_service(); clock_service(); audio_feed(); }

/* ---------- delivery to the main CPU via 1M/1M word-RAM bank swap ---------- */
static void swap(void){ u8 r=(R8(0xFF8003)&1)^1; u16 i; R8(0xFF8003)=(u8)(4|r); for(i=0;i<20000 && (R8(0xFF8003)&3)!=r;i++); STAT[1]=++deliver; }
#define BANK ((Deliver*)WRAM)
static u8 prepared;
static void attach_file(void){ if(file_ready){ copy_long((void*)(WRAM+FILE_OFF),(void*)CACHE,(u32)file_n<<9); BANK->flags|=2; file_ready=0; } }
static void prep_video(void){
	const u8*f=slot_addr(vn),*src,*at; u16*nt=(u16*)(WRAM+0x100); u8*d=(u8*)(WRAM+0x800); u16 y,x,i,idx=0; u16 bias;
	BANK->type=1; BANK->flags=0; BANK->frame=vn; BANK->epoch=epoch; parity^=1; BANK->parity=parity;
	copy_long((void*)(WRAM+0x20),f+16,24);
	at=f+112; src=at+((sh.tw*sh.th+1)>>1); bias=parity?640:0;
	if(((u32)src)&1) src++;
	for(y=0;y<sh.th;y++){
		for(x=0;x<sh.tw;x+=2){ u8 a=*at++; i=(a>>4)&3; *nt++=(u16)(i<<13)|(bias+idx++); i=a&3; *nt++=(u16)(i<<13)|(bias+idx++); }
		at-=sh.tw>>1; src=decode_row(d,src,at,sh.tw); at+=sh.tw>>1; d+=(u32)sh.tw<<5;
		service(); if(!streaming) break;
	}
	prepared=1;
}
/* 32X movies: groups of 30 pictures of any size; the first sector of a group lists where each one is */
static u32 grp=0xFFFFFFFFUL; static u32 gtab[60];
static void prep_32x(void){ u16 k=0; u32 g=vn,off,len,end; const u8*p; { u32 r=vn; while(r>=30*2184UL) r-=30*2184UL; k=(u16)r-div16(r,30)*30; g=vn-k; }
	if(g!=grp){ if(k||wr<=g) { if(k) grp=0xFFFFFFFFUL; return; } copy_long(gtab,slot_addr(g)+16,60); grp=g; }
	off=gtab[k*2]; len=gtab[k*2+1]; { u32 n=g+div16(off+len+10239,10240); if(wr<n && !beyond(wr)) return; }
	p=slot_addr(g)+off; end=RING+(u32)ringn*fbytes; if((u32)p>=end) p-=(u32)ringn*fbytes;
	BANK->type=3; BANK->flags=0; BANK->frame=vn; BANK->epoch=epoch; BANK->parity=0; BANK->rsv[0]=(u16)(len>>1);
	if((u32)p+len>end){ u32 a=end-(u32)p; copy_long((void*)(WRAM+0x100),p,a>>2); copy_long((void*)(WRAM+0x100+a),(void*)RING,(len-a+3)>>2); } else copy_long((void*)(WRAM+0x100),p,(len+3)>>2);
	prepared=1; }
static void prep_music(void){
	const u8*f=slot_addr(vn); const MusHdr*m=(const MusHdr*)f; u8 v=slotvar[vn&31]; u16*len=(u16*)(WRAM+0x80);
	if(vn>=an) return;
	BANK->type=2; BANK->flags=0; BANK->frame=vn; BANK->epoch=epoch; BANK->parity=v;
	if(v!=prevvar){ needsnap=1; prevvar=v; }
	copy_long((void*)(WRAM+0x20),f+m->v[v].meta,24);
	len[0]=0; len[1]=m->v[v].evtlen;
	if(needsnap && m->v[v].snaplen){ len[0]=m->v[v].snaplen; copy_long((void*)(WRAM+0x84),f+m->v[v].snap,(len[0]+3)>>2); BANK->flags|=1; needsnap=0; }
	copy_long((void*)(WRAM+0x484),f+m->v[v].evt,(len[1]+3)>>2);
	BANK->rsv[0]=0; if(m->flags){ u16 w=*(const u16*)(f+m->flags+14); BANK->rsv[0]=w; copy_long((void*)(WRAM+0x2000),f+m->flags,(w+1)>>1); }
	prepared=1;
}
static void out_service(void){
	u16 can=CMD[7]==deliver;
	if(streaming && !prepared && vn<wr){
		if(sh.type==1){ if(!stalled && vn<clk) { vn=clk; if(vn>=wr) vn=wr-1; } prep_video(); if(!streaming){prepared=0;return;} }
		else if(sh.type==3) prep_32x();
		else prep_music();
	}
	can=CMD[7]==deliver;
	if(!can) return;
	if(prepared){ attach_file(); prepared=0; vn++; swap(); first_out=1; }
	else if(file_ready && (!streaming || vn>=wr)){ BANK->type=0; BANK->flags=0; BANK->epoch=epoch; attach_file(); swap(); }
}

static u32 cl(u16 i){ return ((u32)CMD[i]<<16)|CMD[i+1]; }
static void stop(void){ rd_stop(); streaming=ended=paused=0; stalled=0; prepared=0; if(job==1) job=0; pcm_rate(0,0); PCM(8,0xFF); publish(); }
static void play(u8 seq){
	u32 h=cl(1); stop(); file_pending=file_ready=0; job=0; epoch=seq;
	if(h!=hdr_lba){ rd_begin(h,1); while(!rd_poll(hdrbuf)); rd_stop(); hdr_lba=h; { u16 i; for(i=0;i<sizeof sh;i++) ((u8*)&sh)[i]=hdrbuf[i]; } sh.data_lba=h+1; }
	fbytes=(u32)sh.spf<<11; ringn=(u16)(RING_BYTES/fbytes); slots=div16(32000,sh.samples); if(slots>30) slots=30;
	base=clk=wr=vn=an=cl(3); wsec=0; grp=0xFFFFFFFFUL; wslot=(u16)0; lastslot=0; clk_q=0; ended=0; paused=CMD[5]&1; stalled=1; first_out=0; needsnap=1; prevvar=255;
	pcm_setup(); pcm_rate(0,0); streaming=1; publish();
}
/* disc swap: close the tray, wait for the new disc, read its ID sector. STAT[7]: 1 read, 2 no disc, 3 unreadable */
static const u16 drvparm[2]={0x01FF,0};
static u16 disc_check(u32 lba){
	u16 t,e,st; stop(); job=0; file_pending=file_ready=0; hdr_lba=0xFFFFFFFFUL;
	bios(0x10,drvparm); t=ticks; while(bios(0x80,0) && (u16)(ticks-t)<120);
	for(t=ticks;;){ e=ticks-t; st=bios_status(); if(e>40 && !(st&0xF000)) break; if(e>420 && (st&0x1000)) return 2; if(e>1200) return st&0x5000?2:3; }
	rd_begin(lba,1); t=ticks; while(!rd_poll((u8*)CACHE)) if((u16)(ticks-t)>600){ rd_stop(); return 3; }
	rd_stop(); file_n=1; file_ready=1; return 1; }
static void commands(void){
	static u16 last; u16 c=CMD[0]; if(c==last) return; if(CMD[0]!=c) return; last=c;
	switch(c&255){
	case C_LOAD: file_lba=cl(1); file_n=CMD[3]; file_ready=0; file_pending=1; break;
	case C_PLAY: play((u8)(c>>8)); break;
	case C_PAUSE: if(streaming){ paused=1; pcm_rate(0,0); publish(); } break;
	case C_RESUME: if(streaming){ paused=0; if(!stalled) pcm_rate(sh.fd,pcmvol); publish(); } break;
	case C_STOP: stop(); break;
	case C_DISC: STAT[7]=disc_check(cl(1)); break;
	case C_EJECT: stop(); bios(0x0A,0); break; /* DRVOPEN */
	}
	STAT[0]=c;
}
void submain(void){
	static const u16 drv[2]={0x01FF,0}; u16 i; static const u16 rep[16]={0x0000,0x1111,0x2222,0x3333,0x4444,0x5555,0x6666,0x7777,0x8888,0x9999,0xAAAA,0xBBBB,0xCCCC,0xDDDD,0xEEEE,0xFFFF};
	for(i=0;i<256;i++){ u32 m=0; u16 b; for(b=0;b<8;b++) if(i&(0x80>>b)) m|=0xF0000000UL>>(b*4); tab_mask[i]=m; tab_b[i]=rep[i&15]; tab_xor[i]=rep[i>>4]^rep[i&15]; }
	for(i=0;i<8;i++) STAT[i]=0;
	bios(0x10,drv);
	i=ticks; while((bios_status()&0xF000) && (u16)(ticks-i)<900);
	R8(0xFF8003)=4; for(i=0;i<1000;i++) R8(0xFF8003);
	PCM(8,0xFF); PCM(7,0); pcm_fill(0);
	if(patch.toc_n){ /* glyphs for Asian text: keep a copy in both word-RAM banks */ u8*q=(u8*)RING; rd_begin(patch.toc_lba,patch.toc_n); while(rd_lba!=rd_end) if(rd_poll(q)) q+=2048; rd_stop();
		for(i=0;i<2;i++){ u8 r=(R8(0xFF8003)&1)^1; copy_long((void*)(WRAM+0x18000),(void*)RING,patch.toc_n<<9); if(!i){ R8(0xFF8003)=(u8)(4|r); while((R8(0xFF8003)&3)!=r); } } }
	file_lba=patch.main_lba; file_n=(u16)patch.main_n; file_pending=1; hdr_lba=0xFFFFFFFFUL;
	for(;;){ commands(); service(); out_service();
		if(pcmvol!=(u8)(255-(CMD[6]>>8))){ pcmvol=(u8)(255-(CMD[6]>>8)); if(streaming&&!stalled&&!paused) pcm_rate(sh.fd,pcmvol); }
	}
}
