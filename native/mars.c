/* Sega 32X for the disc preview: two SH-2s, frame buffers, palette, PWM sound, DREQ FIFO. Written for Sega CD Toolbox.
   Only what a CD 32X disc can reach is here: there is no cartridge. AGPL-3.0 like the rest of the app. */
#include <string.h>
#include <stdint.h>
#include "mars.h"
typedef uint32_t U32; typedef int32_t S32; typedef uint16_t U16; typedef int16_t S16; typedef uint8_t U8; typedef int8_t S8;
#ifdef MARS_CACHE
#define CACHE 1
#else
#define CACHE 0
#endif
typedef struct { U32 r[16],pc,pr,gbr,vbr,mach,macl,sr; S32 left; U32 delay; U8 boot,sleep,dslot,irqwait; U32 lp_pc,lp_sum; U32 writes,lp_writes;
	U32 io[128]; U16 frc; U32 frcacc; U8 ccr; U16 mask, pend; int id; U32 cycles;
#if CACHE
	U32 tag[64][4]; U8 lru[64][4]; U32 line[64][4][4];
#else
	U32 da[1024];
#endif
	} Sh2;
static Sh2 cpu[2]; static U32 sdram[65536]; static U32 fbuf[2][32768]; static U16 pal[256]; int mars_on, mars_present;
static U16 sys[24]; /* 68K side control: adapter, etc */ static U16 comm[8]; static U16 vdpr[8]; static int fs,fs_next,vbl; static U16 dreqlen; static U32 dreqsrc,dreqdst; static U8 dreqctl; static U16 fifo[8]; static int fifon; static U16 hcount;
static U16 pwmctl,pwmcyc; static U16 pq[2][3]; static int pn[2]; static S32 pwmacc; static U16 pcur[2]; static int pwmtm; short mars_pcm[4096*2]; int mars_pcmn; static U32 pcmacc; static long psum[2]; static int pcnt;
int mars_stat[8]; static double master_acc;
#define FM (sys[0]&0x8000)
static void run_dma(Sh2*,int);
static void irq(int c,int lvl){ cpu[c].pend|=1<<(lvl>>1); }
/* ---- memory ---- */
static U32 vdp_status(void){ return (vbl?0x8000:0)|0x2000|(fs?1:0)|(vbl?0x4000:0); }
static U32 reg_read(Sh2*s,U32 a){ /* 16 bit, a = 0x4000.. */
	if(a>=0x4200&&a<0x4400) return pal[(a-0x4200)>>1];
	switch(a){ case 0x4000: return (sys[0]&0x8000)|0x0200|0x0100|(s->mask&15); case 0x4002: return 0; case 0x4004: return hcount;
	case 0x4006: return (fifon>=8?0x8000:0)|(fifon==0?0x4000:0)|(dreqctl&7); case 0x4008: return dreqsrc>>16; case 0x400A: return dreqsrc; case 0x400C: return dreqdst>>16; case 0x400E: return dreqdst; case 0x4010: return dreqlen;
	case 0x4012: { U16 v=fifo[0]; if(fifon){ int i; for(i=1;i<8;i++) fifo[i-1]=fifo[i]; fifon--; } return v; }
	case 0x4030: return pwmctl; case 0x4032: return pwmcyc; case 0x4034: case 0x4036: { int c=(a-0x4034)>>1; return (pn[c]>=3?0x8000:0)|(pn[c]==0?0x4000:0); } case 0x4038: return (pn[0]>=3||pn[1]>=3?0x8000:0)|(pn[0]==0&&pn[1]==0?0x4000:0);
	case 0x4100: return vdpr[0]|0x8000*0+0x8000; case 0x4102: return vdpr[1]; case 0x4104: return vdpr[2]; case 0x4106: return vdpr[3]; case 0x4108: return vdpr[4]; case 0x410A: return vdp_status(); }
	if(a>=0x4020&&a<0x4030) return comm[(a-0x4020)>>1]; return 0; }
static void ppush(int c,U16 v){ if(pn[c]<3) pq[c][pn[c]++]=v; else { pq[c][0]=pq[c][1]; pq[c][1]=pq[c][2]; pq[c][2]=v; mars_stat[3]++; } }
static void vdpw(int i,U16 v){ if(i==0) vdpr[0]=v&0x00C3; else if(i==5){ fs_next=v&1; if(vbl||!(vdpr[0]&3)) fs=fs_next; } else if(i==4){ int n=vdpr[2]&255,k; U32 a=vdpr[3]; vdpr[4]=v; for(k=0;k<=n;k++){ ((U16*)fbuf[fs^1])[a^1]=v; a=(a&0xFF00)|((a+1)&255); } vdpr[3]=a; } else vdpr[i]=v; }
static void pwmw(int i,U16 v){ if(i==0) pwmctl=v; else if(i==1) pwmcyc=v&0xFFF; else if(i==2) ppush(0,v&0xFFF); else if(i==3) ppush(1,v&0xFFF); else { ppush(0,v&0xFFF); ppush(1,v&0xFFF); } }
static void reg_write(Sh2*s,U32 a,U16 v,U16 m){ s->writes++; if(a>=0x4200&&a<0x4400){ if(FM) pal[(a-0x4200)>>1]=v; return; }
	if(a>=0x4100&&a<0x410C){ int i=(a-0x4100)>>1; if(!FM){ mars_stat[4]++; return; } if(m!=0xFFFF) v=(v&m)|(vdpr[i]&~m); vdpw(i,v); return; }
	if(a>=0x4020&&a<0x4030){ comm[(a-0x4020)>>1]=(comm[(a-0x4020)>>1]&~m)|(v&m); return; } if(a>=0x4030&&a<0x403A){ pwmw((a-0x4030)>>1,v); return; }
	switch(a){ case 0x4000: if(m&0x8000) sys[0]=(sys[0]&0x7FFF)|(v&0x8000); if(m&0xFF) s->mask=v&0x8F; break; case 0x4014: s->pend&=~(1<<7); break; case 0x4016: s->pend&=~(1<<6); break; case 0x4018: s->pend&=~(1<<5); break; case 0x401A: s->pend&=~(1<<4); sys[1]&=~(1<<s->id); break; case 0x401C: s->pend&=~(1<<3); break; case 0x4004: hcount=v; break; } }
static void cost(Sh2*s,int n){ s->left-=n; }
static U32 bus32(Sh2*s,U32 a){ /* reads 4 aligned bytes from the outside */
	U32 k=(a>>24)&0x1F; if(k==6||k==7) return sdram[(a&0x3FFFF)>>2]; if(k==4||k==5){ if(!FM){ mars_stat[4]++; return 0; } return fbuf[fs^1][(a&0x1FFFF)>>2]; }
	if(k==0){ a&=0x7FFFFF; if(a>=0x4000) return reg_read(s,a&0x7FFE)<<16|(reg_read(s,(a&0x7FFE)+2)&0xFFFF); return 0; } return 0xFFFFFFFF; }
static U32 bus16(Sh2*s,U32 a){ if(((a>>24)&0x1F)==0){ a&=0x7FFFFF; return a>=0x4000?reg_read(s,a&0x7FFE)&0xFFFF:0; } { U32 v=bus32(s,a&~3u); return a&2?v&0xFFFF:v>>16; } }
static int waits(U32 a,int bytes){ U32 k=(a>>24)&0x1F; if(k>=6) return 11; if(k==4) return bytes==4?14:7; return bytes==4?10:5; }
static int wwaits(U32 a,int bytes){ U32 k=(a>>24)&0x1F; if(k>=6) return bytes==4?3:2; if(k==4) return bytes==4?6:3; return bytes==4?8:4; }
#if CACHE
static U32* cline(Sh2*s,U32 a,int fill){ U32 set=(a>>4)&63,t=(a&0x1FFFFC00)|1; int w,b=0,i; for(w=0;w<4;w++) if(s->tag[set][w]==t){ U8 o=s->lru[set][w]; for(i=0;i<4;i++) if(s->lru[set][i]<o) s->lru[set][i]++; s->lru[set][w]=0; return s->line[set][w]; } if(!fill) return 0;
	for(w=0;w<4;w++) if(!(s->tag[set][w]&1)){ b=w; goto got; } for(w=1;w<4;w++) if(s->lru[set][w]>s->lru[set][b]) b=w; got: for(i=0;i<4;i++){ s->line[set][b][i]=bus32(s,(a&~15u)+i*4); if(s->lru[set][i]<4) s->lru[set][i]++; } s->tag[set][b]=t; s->lru[set][b]=0; cost(s,waits(a,4)*(((a>>24)&0x1F)>=6?1:4)); return s->line[set][b]; }
#endif
static U32 io_read(Sh2*s,U32 a,int sz);
static void io_write(Sh2*s,U32 a,U32 v,int sz);
static U32 rd(Sh2*s,U32 a,int sz){ U32 top=a>>29,v;
	if(top==7) return io_read(s,a,sz);
	if(top==6){
#if CACHE
	v=s->line[(a>>4)&63][(a>>10)&3][(a>>2)&3];
#else
	v=s->da[(a&0xFFF)>>2];
#endif
	} else if(top==2||top==3) return 0;
	else if(top==0&&(s->ccr&1)&&((a>>24)&0x1F)>=4){
#if CACHE
	v=cline(s,a,1)[(a>>2)&3];
#else
	v=bus32(s,a&~3u); if(((a>>24)&0x1F)>=6){ static U8 t; if(!(++t&15)) cost(s,11); } else cost(s,3);
#endif
	} else { cost(s,waits(a,sz)); if(((a>>24)&0x1F)==0){ if(sz==4) return bus32(s,a); v=bus16(s,a&~1u); return sz==2?v:(a&1?v&255:v>>8); } v=bus32(s,a&~3u); }
	if(sz==4) return v; if(sz==2) return a&2?v&0xFFFF:v>>16; return (v>>((3-(a&3))*8))&255; }
static void wr(Sh2*s,U32 a,U32 v,int sz){ U32 top=a>>29,k; int over;
	if(top==7){ io_write(s,a,v,sz); return; }
	if(top==2){
#if CACHE
	{ int w; U32 set=(a>>4)&63; for(w=0;w<4;w++) if((s->tag[set][w]&0x1FFFFC01)==((a&0x1FFFFC00)|1)) s->tag[set][w]=0; }
#endif
	return; } if(top==3) return;
	if(top==6){ U32*p;
#if CACHE
	p=&s->line[(a>>4)&63][(a>>10)&3][(a>>2)&3];
#else
	p=&s->da[(a&0xFFF)>>2];
#endif
	if(sz==4)*p=v; else { int sh=sz==2?(a&2?0:16):(3-(a&3))*8; U32 m=(sz==2?0xFFFFu:255u)<<sh; *p=(*p&~m)|((v<<sh)&m); } return; }
	k=(a>>24)&0x1F; cost(s,wwaits(a,sz));
	if(k>=6){ U32*p=&sdram[(a&0x3FFFF)>>2]; if(sz==4){ s->writes+=*p!=v; *p=v; } else { int sh=sz==2?(a&2?0:16):(3-(a&3))*8; U32 m=(sz==2?0xFFFFu:255u)<<sh,n=(*p&~m)|((v<<sh)&m); s->writes+=n!=*p; *p=n; } }
	else if(k==4||k==5){ U32*p=&fbuf[fs^1][(a&0x1FFFF)>>2]; s->writes++; if(!FM){ mars_stat[4]++; return; } over=(a>>17)&1; if(sz==4&&!over) *p=v; else { int sh=sz==4?0:sz==2?(a&2?0:16):(3-(a&3))*8; U32 m=sz==4?0xFFFFFFFFu:(sz==2?0xFFFFu:255u)<<sh,x=(v<<sh)&m; if(over||sz==1){ int i; for(i=0;i<4;i++) if(!(x>>(i*8)&255)) m&=~(255u<<(i*8)); } *p=(*p&~m)|(x&m); } }
	else if(k==0){ U32 r=a&0x7FFFFF; if(r<0x4000) return; if(sz==4){ reg_write(s,r&0x7FFE,v>>16,0xFFFF); reg_write(s,(r&0x7FFE)+2,v,0xFFFF); } else if(sz==2) reg_write(s,r&0x7FFE,v,0xFFFF); else reg_write(s,r&0x7FFE,(U16)(v<<8|(v&255)),r&1?0xFF:0xFF00); }
#if CACHE
	if(top==0&&(s->ccr&1)){ U32*l=cline(s,a,0); if(l){ U32*p=&l[(a>>2)&3]; if(sz==4)*p=v; else { int sh=sz==2?(a&2?0:16):(3-(a&3))*8; U32 m=(sz==2?0xFFFFu:255u)<<sh; *p=(*p&~m)|((v<<sh)&m); } } }
#endif
	(void)over; }
/* ---- on-chip peripherals ---- */
#define IOI(a) (((a)&0x1FF)>>2)
static U32 io_read(Sh2*s,U32 a,int sz){ U32 o=a&0x1FF,v; if(o==0x92&&sz==1) return s->ccr; if(o==0x12&&sz==1) return s->frc>>8; if(o==0x13&&sz==1) return s->frc&255; if((o&~3u)==0x10&&sz>=2) return sz==2?(o&2?s->frc:0):s->frc; v=s->io[o>>2]; if(sz==4) return v; if(sz==2) return o&2?v&0xFFFF:v>>16; return (v>>((3-(o&3))*8))&255; }
static void divide(Sh2*s,int wide){ int64_t n=wide?(int64_t)((uint64_t)s->io[0x110>>2]<<32|s->io[0x114>>2]):(int64_t)(S32)s->io[0x104>>2],q; S32 d=(S32)s->io[0x100>>2]; if(!d){ s->io[0x104>>2]=s->io[0x114>>2]=n<0?0x80000000u:0x7FFFFFFF; return; } q=n/d; s->io[0x110>>2]=(U32)(n%d); if(q>2147483647LL)q=2147483647LL; if(q<-2147483648LL)q=-2147483648LL; s->io[0x114>>2]=s->io[0x104>>2]=(U32)q; s->io[0x11C>>2]=(U32)q; s->io[0x118>>2]=s->io[0x110>>2]; cost(s,38); }
static void io_write(Sh2*s,U32 a,U32 v,int sz){ U32 o=a&0x1FF,*p=&s->io[o>>2],old=*p; s->writes++; if(o==0x92&&sz==1){ s->ccr=v&~0x10;
#if CACHE
	if(v&0x10) memset(s->tag,0,sizeof s->tag);
#endif
	return; } if(o==0x12&&sz==1){ s->frc=(s->frc&255)|(v&255)<<8; return; } if(o==0x13&&sz==1){ s->frc=(s->frc&0xFF00)|(v&255); return; }
	if(sz==4)*p=v; else { int sh=sz==2?(o&2?0:16):(3-(o&3))*8; U32 m=(sz==2?0xFFFFu:255u)<<sh; *p=(*p&~m)|((v<<sh)&m); }
	if(o==0x104) { s->io[0x114>>2]=v; divide(s,0); } else if(o==0x114) divide(s,1);
	else if(o==0x18C||o==0x19C){ if((old&2)&&!(v&2)) {} else if(!(old&2)) *p&=~2u; else *p|=2; if(v&1) run_dma(s,o==0x19C); }
	else if(o==0x1B0){ run_dma(s,0); run_dma(s,1); } }
static void run_dma(Sh2*s,int ch){ U32*r=&s->io[(0x180+ch*16)>>2]; U32 c=r[3]; int sz=(c>>10)&3,b=sz==3?16:1<<sz,sm=(c>>12)&3,dm=(c>>14)&3; U32 n; if((c&3)!=1||!(s->io[0x1B0>>2]&1)) return; n=r[2]&0xFFFFFF; if(!n) n=1<<24;
	#define STEP { if(sz==3){ int i; for(i=0;i<4;i++){ wr(s,(r[1]+(dm?i*4:0))|0x20000000,bus32(s,r[0]+(sm?i*4:0)),4); } cost(s,6); } else { U32 v=b==4?bus32(s,r[0]):b==2?bus16(s,r[0]):(bus16(s,r[0]&~1u)>>(r[0]&1?0:8))&255; wr(s,(r[1]>>29)<2?(r[1]|0x20000000):r[1],v,b); cost(s,2); } r[0]+=sm==1?b:sm==2?-b:0; r[1]+=dm==1?b:dm==2?-b:0; n-=sz==3?4:1; }
	if(c&0x200){ while((S32)n>0) STEP n=0; }
	else if(ch==0){ if(dreqctl&4) while(n&&fifon>=4){ int q; for(q=0;q<4&&n;q++) STEP } }
	else return;
	r[2]=n; if(!n){ r[3]|=2; if(ch==0) dreqctl&=~4; } }
/* ---- processor ---- */
#define T (s->sr&1)
#define SETT(c) (s->sr=(s->sr&~1u)|((c)?1:0))
#define Rn s->r[(op>>8)&15]
#define Rm s->r[(op>>4)&15]
static void exc(Sh2*s,int vec,int lvl){ s->r[15]-=4; wr(s,s->r[15],s->sr,4); s->r[15]-=4; wr(s,s->r[15],s->pc,4); if(lvl>=0) s->sr=(s->sr&~0xF0u)|(lvl<<4); s->pc=rd(s,s->vbr+vec*4,4); cost(s,10); s->sleep=0; }
static U16 fetch(Sh2*s,U32 a){ if((a>>29)==0&&((a>>24)&0x1F)>=6){
#if CACHE
	U32 v=(s->ccr&1)?cline(s,a,1)[(a>>2)&3]:sdram[(a&0x3FFFF)>>2]; if(!(s->ccr&1)) cost(s,3);
#else
	U32 v=sdram[(a&0x3FFFF)>>2];
#endif
	return a&2?v:v>>16; } return rd(s,a,2); }
static void exec(Sh2*s,U16 op);
static void branch(Sh2*s,U32 to,int d){ if(d){ U16 o=fetch(s,s->pc); s->pc+=2; s->dslot=1; exec(s,o); s->dslot=0; s->left--; }
	if(to<s->pc&&s->pc-to<24){ U32 h=s->sr; int i; for(i=0;i<16;i++) h=h*31+s->r[i]; if(s->lp_pc==to&&s->lp_sum==h&&s->lp_writes==s->writes){ if(s->left>0) s->left=0; } s->lp_pc=to; s->lp_sum=h; s->lp_writes=s->writes; }
	s->pc=to; s->left--; }
static void exec(Sh2*s,U16 op){ U32 a,b; int64_t q; S32 d=(S8)op;
	switch(op>>12){
	case 0: switch(op&15){
		case 2: Rn=(op>>4&3)==0?s->sr:(op>>4&3)==1?s->gbr:s->vbr; break;
		case 3: if(op&0x20) branch(s,s->pc+2+Rn,1); else { s->pr=s->pc+2; branch(s,s->pc+2+Rn,1); } break;
		case 4: wr(s,Rn+s->r[0],Rm,1); break; case 5: wr(s,Rn+s->r[0],Rm,2); break; case 6: wr(s,Rn+s->r[0],Rm,4); break;
		case 7: s->macl=Rn*Rm; cost(s,1); break;
		case 8: switch(op>>4&3){ case 0: SETT(0); break; case 1: SETT(1); break; case 2: s->mach=s->macl=0; break; } break;
		case 9: if((op>>4&3)==1) s->sr&=~0x301u; else if((op>>4&3)==2) Rn=T; break;
		case 10: Rn=(op>>4&3)==0?s->mach:(op>>4&3)==1?s->macl:s->pr; break;
		case 11: if((op>>4&3)==0) branch(s,s->pr,1); else if((op>>4&3)==1){ s->sleep=1; s->left=0; } else { U32 pc=rd(s,s->r[15],4); s->r[15]+=4; b=rd(s,s->r[15],4); s->r[15]+=4; { U16 o=fetch(s,s->pc); s->pc+=2; s->dslot=1; s->sr=b&0x3F3; exec(s,o); s->dslot=0; } s->pc=pc; cost(s,2); } break;
		case 12: Rn=(S8)rd(s,Rm+s->r[0],1); break; case 13: Rn=(S16)rd(s,Rm+s->r[0],2); break; case 14: Rn=rd(s,Rm+s->r[0],4); break;
		case 15: a=rd(s,Rn,4); Rn+=4; b=rd(s,Rm,4); Rm+=4; q=(int64_t)((uint64_t)s->mach<<32|s->macl)+(int64_t)(S32)a*(S32)b; s->mach=(U32)(q>>32); s->macl=(U32)q; cost(s,2); break;
		} break;
	case 1: wr(s,Rn+(op&15)*4,Rm,4); break;
	case 2: switch(op&15){ case 0: wr(s,Rn,Rm,1); break; case 1: wr(s,Rn,Rm,2); break; case 2: wr(s,Rn,Rm,4); break;
		case 4: a=Rm; Rn-=1; wr(s,Rn,a,1); break; case 5: a=Rm; Rn-=2; wr(s,Rn,a,2); break; case 6: a=Rm; Rn-=4; wr(s,Rn,a,4); break;
		case 7: a=Rn>>31; b=Rm>>31; s->sr=(s->sr&~0x301u)|(a<<8)|(b<<9)|(a^b); break;
		case 8: SETT((Rn&Rm)==0); break; case 9: Rn&=Rm; break; case 10: Rn^=Rm; break; case 11: Rn|=Rm; break;
		case 12: a=Rn^Rm; SETT(!(a>>24)||!(a>>16&255)||!(a>>8&255)||!(a&255)); break; case 13: Rn=(Rm<<16)|(Rn>>16); break;
		case 14: s->macl=(U32)(U16)Rn*(U16)Rm; break; case 15: s->macl=(U32)((S32)(S16)Rn*(S16)Rm); break; } break;
	case 3: switch(op&15){ case 0: SETT(Rn==Rm); break; case 2: SETT(Rn>=Rm); break; case 3: SETT((S32)Rn>=(S32)Rm); break; case 6: SETT(Rn>Rm); break; case 7: SETT((S32)Rn>(S32)Rm); break;
		case 4: { U32 oq=s->sr>>8&1,m=s->sr>>9&1,nq=Rn>>31,t0,t1; Rn=(Rn<<1)|T; t0=Rn; if(oq==m){ Rn-=Rm; t1=Rn>t0; } else { Rn+=Rm; t1=Rn<t0; } nq=nq^t1^m; s->sr=(s->sr&~0x101u)|(nq<<8)|(nq==m); break; }
		case 5: { uint64_t p=(uint64_t)Rn*Rm; s->mach=p>>32; s->macl=(U32)p; cost(s,1); break; } case 13: q=(int64_t)(S32)Rn*(S32)Rm; s->mach=(U32)(q>>32); s->macl=(U32)q; cost(s,1); break;
		case 8: Rn-=Rm; break; case 12: Rn+=Rm; break;
		case 10: a=Rn; b=a-Rm; { U32 t=b-T; int c=(a<b)||(b<t); Rn=t; SETT(c); } break; case 14: a=Rn; b=a+Rm; { U32 t=b+T; int c=(b<a)||(t<b); Rn=t; SETT(c); } break;
		case 11: a=Rn; b=a-Rm; SETT(((a^Rm)&(a^b))>>31); Rn=b; break; case 15: a=Rn; b=a+Rm; SETT((~(a^Rm)&(a^b))>>31); Rn=b; break; } break;
	case 4: switch(op&255){
		case 0x00: case 0x20: SETT(Rn>>31); Rn<<=1; break; case 0x01: SETT(Rn&1); Rn>>=1; break; case 0x21: SETT(Rn&1); Rn=(S32)Rn>>1; break;
		case 0x04: SETT(Rn>>31); Rn=(Rn<<1)|(Rn>>31); break; case 0x05: SETT(Rn&1); Rn=(Rn>>1)|(Rn<<31); break; case 0x24: a=Rn>>31; Rn=(Rn<<1)|T; SETT(a); break; case 0x25: a=Rn&1; Rn=(Rn>>1)|(T<<31); SETT(a); break;
		case 0x08: Rn<<=2; break; case 0x18: Rn<<=8; break; case 0x28: Rn<<=16; break; case 0x09: Rn>>=2; break; case 0x19: Rn>>=8; break; case 0x29: Rn>>=16; break;
		case 0x10: Rn--; SETT(Rn==0); break; case 0x11: SETT((S32)Rn>=0); break; case 0x15: SETT((S32)Rn>0); break;
		case 0x02: Rn-=4; wr(s,Rn,s->mach,4); break; case 0x12: Rn-=4; wr(s,Rn,s->macl,4); break; case 0x22: Rn-=4; wr(s,Rn,s->pr,4); break; case 0x03: Rn-=4; wr(s,Rn,s->sr,4); break; case 0x13: Rn-=4; wr(s,Rn,s->gbr,4); break; case 0x23: Rn-=4; wr(s,Rn,s->vbr,4); break;
		case 0x06: s->mach=rd(s,Rn,4); Rn+=4; break; case 0x16: s->macl=rd(s,Rn,4); Rn+=4; break; case 0x26: s->pr=rd(s,Rn,4); Rn+=4; break; case 0x07: s->sr=rd(s,Rn,4)&0x3F3; Rn+=4; s->irqwait=1; break; case 0x17: s->gbr=rd(s,Rn,4); Rn+=4; break; case 0x27: s->vbr=rd(s,Rn,4); Rn+=4; break;
		case 0x0A: s->mach=Rn; break; case 0x1A: s->macl=Rn; break; case 0x2A: s->pr=Rn; break; case 0x0E: s->sr=Rn&0x3F3; s->irqwait=1; break; case 0x1E: s->gbr=Rn; break; case 0x2E: s->vbr=Rn; break;
		case 0x0B: a=Rn; s->pr=s->pc+2; branch(s,a,1); break; case 0x2B: a=Rn; branch(s,a,1); break; case 0x1B: a=rd(s,Rn|0x20000000,1); SETT(!a); wr(s,Rn|0x20000000,a|0x80,1); break;
		default: if((op&15)==15){ a=rd(s,Rn,2); Rn+=2; b=rd(s,Rm,2); Rm+=2; q=(int64_t)((uint64_t)s->mach<<32|s->macl)+(S32)(S16)a*(S32)(S16)b; s->mach=(U32)(q>>32); s->macl=(U32)q; cost(s,2); } else mars_stat[5]=op; } break;
	case 5: Rn=rd(s,Rm+(op&15)*4,4); break;
	case 6: switch(op&15){ case 0: Rn=(S8)rd(s,Rm,1); break; case 1: Rn=(S16)rd(s,Rm,2); break; case 2: Rn=rd(s,Rm,4); break; case 3: Rn=Rm; break;
		case 4: a=(S8)rd(s,Rm,1); Rm+=1; Rn=a; break; case 5: a=(S16)rd(s,Rm,2); Rm+=2; Rn=a; break; case 6: a=rd(s,Rm,4); Rm+=4; Rn=a; break; case 7: Rn=~Rm; break;
		case 8: Rn=(Rm&0xFFFF0000)|(Rm>>8&255)|(Rm&255)<<8; break; case 9: Rn=Rm>>16|Rm<<16; break; case 10: a=Rm; b=0-a; { U32 t=b-T; int c=(0<b)||(b<t); Rn=t; SETT(c); } break; case 11: Rn=0-Rm; break; case 12: Rn=(U8)Rm; break; case 13: Rn=(U16)Rm; break; case 14: Rn=(S8)Rm; break; case 15: Rn=(S16)Rm; break; } break;
	case 7: Rn+=d; break;
	case 8: switch(op>>8&15){ case 0: wr(s,Rm+(op&15),s->r[0],1); break; case 1: wr(s,Rm+(op&15)*2,s->r[0],2); break; case 4: s->r[0]=(S8)rd(s,Rm+(op&15),1); break; case 5: s->r[0]=(S16)rd(s,Rm+(op&15)*2,2); break; case 8: SETT(s->r[0]==(U32)d); break;
		case 9: if(T) branch(s,s->pc+2+d*2,0); break; case 11: if(!T) branch(s,s->pc+2+d*2,0); break; case 13: if(T) branch(s,s->pc+2+d*2,1); break; case 15: if(!T) branch(s,s->pc+2+d*2,1); break; default: mars_stat[5]=op; } break;
	case 9: Rn=(S16)rd(s,s->pc+2+(op&255)*2,2); break;
	case 10: branch(s,s->pc+2+((S32)(op<<20)>>19),1); break; case 11: s->pr=s->pc+2; branch(s,s->pc+2+((S32)(op<<20)>>19),1); break;
	case 12: switch(op>>8&15){ case 0: wr(s,s->gbr+(op&255),s->r[0],1); break; case 1: wr(s,s->gbr+(op&255)*2,s->r[0],2); break; case 2: wr(s,s->gbr+(op&255)*4,s->r[0],4); break; case 3: exc(s,op&255,-1); break;
		case 4: s->r[0]=(S8)rd(s,s->gbr+(op&255),1); break; case 5: s->r[0]=(S16)rd(s,s->gbr+(op&255)*2,2); break; case 6: s->r[0]=rd(s,s->gbr+(op&255)*4,4); break; case 7: s->r[0]=((s->pc+2)&~3u)+(op&255)*4; break;
		case 8: SETT(!(s->r[0]&(op&255))); break; case 9: s->r[0]&=op&255; break; case 10: s->r[0]^=op&255; break; case 11: s->r[0]|=op&255; break;
		case 12: SETT(!(rd(s,s->gbr+s->r[0],1)&(op&255))); break; case 13: a=s->gbr+s->r[0]; wr(s,a,rd(s,a,1)&op&255,1); break; case 14: a=s->gbr+s->r[0]; wr(s,a,rd(s,a,1)^(op&255),1); break; case 15: a=s->gbr+s->r[0]; wr(s,a,rd(s,a,1)|(op&255),1); break; } break;
	case 13: Rn=rd(s,((s->pc+2)&~3u)+(op&255)*4,4); break;
	case 14: Rn=d; break;
	default: mars_stat[5]=op; } }
#undef T
static void boot(Sh2*s){ /* what the SH-2 boot ROMs do on a CD system */
	Sh2*m=&cpu[0]; const U32*h=fbuf[fs^1]; if(s->id==0){ if(((U32)comm[0]<<16|comm[1])==0x5F43445F){ U32 dst=h[6],len=h[7],i; sys[0]|=0x8000; for(i=0;i<len/4&&i<0x7FF8;i++) sdram[((dst&0x3FFFF)>>2)+i]=h[14+i]; s->pc=h[8]; s->vbr=h[10]; s->r[15]=0x06040000; s->boot=0; comm[0]=0x4D5F; comm[1]=0x4F4B; cpu[1].pc=h[9]; cpu[1].vbr=h[11]; mars_stat[0]=1; } }
	else if(!m->boot){ s->r[15]=0x0603F800; s->boot=0; comm[2]=0x535F; comm[3]=0x4F4B; } s->left=0; }
static void run(Sh2*s){ static const U8 frcdiv[4]={3,5,7,3}; S32 start=s->left; if(s->boot){ boot(s); return; }
	while(s->left>0){ U16 p=s->pend&((s->mask&8?1<<6:0)|(s->mask&4?1<<5:0)|(s->mask&2?1<<4:0)|(s->mask&1?1<<3:0)|(1<<7)); if(p&&!s->irqwait){ int l; for(l=7;!(p>>l&1);l--); if(l*2>(int)(s->sr>>4&15)) exc(s,64+l,l*2); } s->irqwait=0; if(s->sleep){ s->left=0; break; }
		{ U16 op=fetch(s,s->pc); s->pc+=2; s->left--; exec(s,op); } }
	s->frcacc+=start-s->left; { int k=frcdiv[(s->io[0x14>>2]>>8)&3]; s->frc+=s->frcacc>>k; s->frcacc&=(1u<<k)-1; } s->cycles+=start-s->left; }
static void pwm(int cyc){ int c; U32 per=pwmcyc?((pwmcyc-1)&0xFFF):0; if(per<16){ per=0; }
	pwmacc+=cyc; if(per) while(pwmacc>=(S32)per){ int tm=pwmctl>>8&15; pwmacc-=per; for(c=0;c<2;c++){ if(pn[c]){ pcur[c]=pq[c][0]; pq[c][0]=pq[c][1]; pq[c][1]=pq[c][2]; pn[c]--; } else mars_stat[2]++; } if(--pwmtm<=0){ pwmtm=tm?tm:16; for(c=0;c<2;c++) if(cpu[c].mask&1) irq(c,6); } }
	pcmacc+=cyc; while(pcmacc>=522){ pcmacc-=522; if(mars_pcmn<4096){ for(c=0;c<2;c++) mars_pcm[mars_pcmn*2+c]=per&&(pwmctl&(c?12:3))?(short)(((S32)pcur[c]-(S32)per/2)*28000/(S32)(per/2+1)):0; mars_pcmn++; } } }
void mars_sync(uint32_t mdclk){ /* advance by this many Mega Drive master clocks */
	int n; if(!mars_on||!(sys[0]&2)) return; master_acc+=mdclk*3.0/7.0; n=(int)master_acc; master_acc-=n;
	while(n>0){ int k=n>48?48:n; n-=k; pwm(k); cpu[0].left+=k; run(&cpu[0]); cpu[1].left+=k; run(&cpu[1]); } }
void mars_vblank(int on){ int c; vbl=on; if(on){ fs=fs_next; if(mars_on) for(c=0;c<2;c++) if(cpu[c].mask&8) irq(c,12); } }
void mars_reset(int present){ int i; mars_present=present; mars_on=0; memset(cpu,0,sizeof cpu); memset(sdram,0,sizeof sdram); memset(fbuf,0,sizeof fbuf); memset(pal,0,sizeof pal); memset(sys,0,sizeof sys); memset(comm,0,sizeof comm); memset(vdpr,0,sizeof vdpr); memset(mars_stat,0,sizeof mars_stat); fs=fs_next=fifon=dreqctl=pn[0]=pn[1]=0; pwmctl=pwmcyc=0; pcur[0]=pcur[1]=0; mars_pcmn=0; for(i=0;i<2;i++){ cpu[i].id=i; cpu[i].boot=1; } sys[0]=0x82; }
static void sh_reset(void){ int i; for(i=0;i<2;i++){ memset(&cpu[i],0,sizeof cpu[i]); cpu[i].id=i; cpu[i].boot=1; cpu[i].gbr=0x20004000; cpu[i].sr=0xF0; } }
/* ---- 68000 side ---- */
int mars_read(uint32_t a,unsigned*v){ if(!mars_present) return 0; if(a==0xA130EC){ *v=0x4D41; return 1; } if(a==0xA130EE){ *v=0x5253; return 1; }
	if(a>=0xA15100&&a<0xA15400){ U32 o=a-0xA15100; if(o==0) *v=sys[0]; else if(o==2) *v=sys[1]; else if(o==6) *v=(dreqctl&7)|(fifon>=8?0x80:0); else if(o==0x10) *v=dreqlen; else if(o>=0x20&&o<0x30) *v=comm[(o-0x20)>>1]; else if(o==0x30) *v=pwmctl; else if(o==0x32) *v=pwmcyc; else if(o==0x8A) *v=vdp_status(); else if(o>=0x80&&o<0x8C) *v=vdpr[(o-0x80)>>1]; else if(o>=0x200) *v=pal[(o-0x200)>>1]; else *v=0; return 1; }
	if(a>=0x840000&&a<0x880000){ *v=FM||!mars_on?0:((U16*)fbuf[fs^1])[((a&0x1FFFF)>>1)^1]; return 1; } return 0; }
int mars_write(uint32_t a,unsigned v,unsigned m){ if(!mars_present) return 0;
	if(a>=0xA15100&&a<0xA15400){ U32 o=a-0xA15100; if(o==0){ U16 old=sys[0]; sys[0]=(sys[0]&~m)|(v&m); sys[0]=(sys[0]&0x8003)|0x80; if((sys[0]&1)&&!mars_on){ mars_on=1; sh_reset(); } if(!(sys[0]&2)||(!(old&2)&&(sys[0]&2))) sh_reset(); }
		else if(o==2){ sys[1]|=v&m&3; if(v&m&1) irq(0,8); if(v&m&2) irq(1,8); } else if(o==6){ if(m&255){ dreqctl=v&7; if(!(v&4)) fifon=0; } } else if(o==0x10) dreqlen=v&0xFFFC; else if(o==0x12){ if(!(dreqctl&4)){ mars_stat[6]++; return 1; } if(fifon<8) fifo[fifon++]=v; else mars_stat[6]++; run_dma(&cpu[0],0); } else if(o>=0x20&&o<0x30) comm[(o-0x20)>>1]=(comm[(o-0x20)>>1]&~m)|(v&m); else if(o>=0x30&&o<0x3A) pwmw((o-0x30)>>1,v); else if(o>=0x80&&o<0x8C){ if(!FM) vdpw((o-0x80)>>1,v); } else if(o>=0x200&&!FM) pal[(o-0x200)>>1]=v; return 1; }
	if(a>=0x840000&&a<0x880000){ U16*p=&((U16*)fbuf[fs^1])[((a&0x1FFFF)>>1)^1]; if(!FM&&mars_on){ if(a>=0x860000){ if(!(v&0xFF00)) m&=0xFF; if(!(v&0xFF)) m&=0xFF00; } *p=(*p&~m)|(v&m); } return 1; } return 0; }
/* ---- picture ---- */
static U32 rgb(U16 c){ U32 r=c&31,g=c>>5&31,b=c>>10&31; r=r<<3|r>>2; g=g<<3|g>>2; b=b<<3|b>>2; return r|g<<8|b<<16|0xFF000000u; }
void mars_line(int y,uint32_t*d,const unsigned char*md,int w){ int md0=vdpr[0]&3,x; const U16*f=(const U16*)fbuf[fs]; U32 p; int pri=vdpr[0]&0x80; if(!mars_on||!md0||w!=320||y>=((vdpr[0]&0x40)?240:224)) return; p=f[y^1];
	#define PUT(x,c) { U16 q=(c); int thr=!!(q&0x8000)!=!!pri; if(thr||(md[x]&15)==0) d[x]=rgb(q); }
	if(md0==1){ int sh=vdpr[1]&1; for(x=0;x<320;x++){ U32 k=p*2+x+sh; U8 c=((const U8*)f)[(k&0x1FFFF)^3]; PUT(x,pal[c]) } }
	else if(md0==2) for(x=0;x<320;x++){ U16 c=f[((p+x)&0xFFFF)^1]; PUT(x,c) }
	else { for(x=0;x<320;){ U16 r=f[(p++&0xFFFF)^1]; int n=(r>>8)+1; while(n--&&x<320){ PUT(x,pal[r&255]) x++; } } } }
unsigned mars_comm(int i){ return comm[i&7]; } unsigned mars_pc(int i){ return cpu[i&1].pc; } unsigned mars_cycles(int i){ return cpu[i&1].cycles; } unsigned mars_mem(unsigned a){ return sdram[(a&0x3FFFF)>>2]; }
/* ---- runs the 32X program by itself, for previews in the app: writes a program or data, sends commands, draws fields ---- */
static U16 hostq;
void mars_host_start(const unsigned char*prog,int n){ int i; mars_reset(1); hostq=0; mars_write(0xA15100,1,0xFF); for(i=0;i+1<n;i+=2) mars_write(0x840000+i,prog[i]<<8|prog[i+1],0xFFFF); mars_write(0xA15100,3,0xFF); mars_write(0xA15122,0x445F,0xFFFF); mars_write(0xA15120,0x5F43,0xFFFF); mars_sync(200000); mars_write(0xA15122,0,0xFFFF); mars_write(0xA15120,0,0xFFFF); mars_sync(900000); }
int mars_host_idle(void){ return comm[7]==hostq; }
int mars_host_cmd(unsigned c,unsigned a,unsigned b){ static int q; int i; if(c==2||(c>=7&&c<=11)||c>=17) hostq++; unsigned v=(++q&255)<<8|c; mars_write(0xA15124,a,0xFFFF); mars_write(0xA15126,b,0xFFFF); mars_write(0xA15120,v,0xFFFF); mars_write(0xA15102,1,0xFFFF); for(i=0;i<20000&&comm[1]!=v;i++) mars_sync(200); return comm[1]==v; }
void mars_host_data(unsigned what,unsigned off,const unsigned char*p,unsigned words){ unsigned i; mars_host_cmd(1,what<<12|off>>4,words); mars_write(0xA15110,words,0xFFFF); mars_write(0xA15106,4,0xFF); for(i=0;i<words;i++){ int g=0; while(fifon>=8&&g++<1000) mars_sync(50); mars_write(0xA15112,p[i*2]<<8|p[i*2+1],0xFFFF); } }
void mars_host_field(uint32_t*fb,const unsigned char*vu){ static const unsigned char none[320]; int y; if(vu) for(y=0;y<3;y++) comm[4+y]=vu[y*2]<<8|vu[y*2+1]; mars_vblank(0); for(y=0;y<224;y++){ mars_sync(3420); if(fb){ int x; for(x=0;x<320;x++) fb[y*320+x]=0xFF000000u; mars_line(y,fb+y*320,none,320); } } mars_vblank(1); mars_sync(3420*38); mars_pcmn=0; }
