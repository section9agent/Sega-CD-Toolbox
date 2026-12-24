/* Main-CPU: menus, video display, YM2612/PSG playback, visuals. */
#include "proto.h"
#include "assets.h"
#define R8(a) (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define CMD ((volatile u16*)0xA12010)
#define STAT ((volatile u16*)0xA12020)
#define VC R16(0xC00004)
#define VCL R32(0xC00004)
#define VD R16(0xC00000)
#define BANK 0x200000UL
#define FILEP 0x208000UL
void dma_vram(u32 src,u16 dst,u16 words); void copy_long(void*,const void*,u32); u16 sr_set(u32);
extern volatile u16 vticks; extern u16 vdp_disp; extern u32 toc_patch[2];
static inline u16 div16(u32 a,u16 b){ __asm__("divu.w %1,%0":"+d"(a):"dm"(b)); return (u16)a; }
static inline u16 mod16(u32 a,u16 b){ __asm__("divu.w %1,%0\n\tswap %0":"+d"(a):"dm"(b)); return (u16)a; }
static inline u32 mul16(u16 a,u16 b){ u32 r=a; __asm__("mulu.w %1,%0":"+d"(r):"dm"(b)); return r; }

/* ---- table of contents ---- */
#define AL __attribute__((aligned(4)))
typedef struct { char name[32]; u32 lba,nframes; u16 first,count; u32 art_lba; u16 art_n; u8 tw,th; char sub[12]; } Item;
typedef struct { char name[32]; u32 lba,nframes,loop; u8 nvar,var[4],pad; u16 album; char by[12]; } Track;
typedef struct { char name[24]; u32 frame; u32 pad; } Chapter;
typedef struct { u32 lba; u16 n,type; char name[16]; } Visual;
typedef struct { u8 magic[4]; u16 type,flags,nitems,splash_ticks; u32 splash_lba; u16 splash_n,rsv0; u32 title_lba; u16 title_n,rsv1; u32 menu_lba; u16 menu_n,rsv2;
	u32 bgm_lba; u16 uipal[16]; char title[40]; u16 lay[16]; u16 ntracks,nvis,o_items,o_tracks,o_chap,o_vis,o_vnames,rsv3; u16 defvis,loops; } Toc;
#define TOCMAX 22528
static u32 tocbuf[TOCMAX/4];
#define toc ((Toc*)tocbuf)
#define ITEMS ((Item*)((u8*)tocbuf+toc->o_items))
#define TRACKS ((Track*)((u8*)tocbuf+toc->o_tracks))
#define CHAPS ((Chapter*)((u8*)tocbuf+toc->o_chap))
#define VISS ((Visual*)((u8*)tocbuf+toc->o_vis))
#define VNAMES ((char(*)[24])((u8*)tocbuf+toc->o_vnames))
enum{ F_SPLASH=1,F_BGM=2,F_MULTI=4,F_TITLE=8 };
enum{ L_ARTX,L_ARTY,L_INFX,L_INFY,L_INFW,L_VUX,L_VUY,L_VUH,L_LSTX,L_LSTY,L_LSTW,L_LSTH,L_TIMX,L_TIMY,L_FLAGS,L_VUSTYLE };

/* ---- VRAM map ---- */
#define V_ART 0x8000
#define V_B0 0xA000
#define V_FONT 0xA800
#define V_A 0xC000
#define V_FONT2 0xD000
#define V_MISC 0xDC00
#define V_B1 0xE000
#define V_HS 0xF000
#define V_SAT 0xF400
#define V_SPR 0xF800
#define T(a) ((a)>>5)
#define BLANK T(V_FONT)
static u16 cram[64]; static u8 h40, fade; static u16 pw;
static void vreg(u16 r,u16 v){ VC=0x8000|(r<<8)|v; }
static void vaddr(u16 a){ VCL=0x40000000UL|((u32)(a&0x3FFF)<<16)|(a>>14); }
static void vint_wait(void);
static void pal_push(void){ u16 i; VCL=0xC0000000UL; for(i=0;i<64;i++){ u16 c=cram[i]; if(fade){ s16 r=(c&14)-fade,g=((c>>4)&14)-fade,b=((c>>8)&14)-fade; if(r<0)r=0; if(g<0)g=0; if(b<0)b=0; c=(b<<8)|(g<<4)|r; c&=0xEEE; } VD=c; } }
static void vfill(u16 a,u16 v,u16 n){ vaddr(a); while(n--) VD=v; }
static void disp(u16 on){ vdp_disp=on?0x60:0x20; vreg(1,0x14|vdp_disp); }
static void mode(u16 wide){
	h40=wide; pw=wide?64:32; vreg(0,0x04); disp(0); vreg(2,V_A>>10); vreg(3,0); vreg(4,V_B1>>13); vreg(5,V_SAT>>9); vreg(6,0); vreg(7,0); vreg(10,21); vreg(11,0);
	vreg(12,wide?0x81:0); vreg(13,V_HS>>10); vreg(15,2); vreg(16,wide?1:0); vreg(17,0); vreg(18,0);
	vfill(V_A,BLANK,2048); vfill(V_B1,BLANK,2048); vfill(V_HS,0,512); vfill(V_SAT,0,320); if(!wide) vfill(V_B0,BLANK,1024);
	VCL=0x40000010UL; for(wide=0;wide<40;wide++) VD=0;
}
static void load_font(void){
	u16 s,c,y,x; for(s=0;s<3;s++){ vaddr(s==2?V_FONT2:V_FONT+s*3072);
		for(c=0;c<96;c++) for(y=0;y<8;y++){ u8 r=font1[c][y],sh=y?font1[c][y-1]>>1:0; u32 l=0; u8 f=y<4?1:2; 
			for(x=0;x<8;x++){ u8 p=s==0?0:s==1?4:5; if(r&0x80)p=s==2?6:f; else if((sh&0x80)&&s==0)p=3; l=(l<<4)|p; r<<=1; sh<<=1; }
			VD=(u16)(l>>16); VD=(u16)l; } }
	/* misc: 9 LED tiles = 3 colours x (0,1,2 segments lit) */
	vaddr(V_MISC); for(c=0;c<3;c++) for(s=0;s<3;s++) for(y=0;y<8;y++){ u8 seg=y<4?1:0; u32 l; if((y&3)==3) l=0; else l=(s>seg)?0x01111110UL*(7+c):0x04444440UL; VD=(u16)(l>>16); VD=(u16)l; }
	vaddr(V_SPR); for(c=0;c<NSPR*8;c++){ VD=(u16)(sprtiles[c]>>16); VD=(u16)sprtiles[c]; }
}
static u16 slen(const char*s,u16 m){ u16 n=0; while(n<m&&s[n])n++; return n; }
/* text on plane A, palette line 3; pads with spaces to width w (0 = natural) */
static void text(u16 x,u16 y,const char*s,u16 st,u16 w,u16 max){
	u16 base=0xE000|(st==2?T(V_FONT2):T(V_FONT)+st*96); u16 n=slen(s,max); u16 i; if(w&&n>w)n=w;
	vaddr(V_A+((y*pw+x)<<1)); for(i=0;i<n;i++){ u8 c=s[i]; if(c<32||c>127)c='?'; VD=base+c-32; } for(;i<w;i++) VD=st?base:BLANK;
}
static void ctext(u16 y,const char*s,u16 st,u16 max){ u16 n=slen(s,max),w=h40?40:32; if(n>w)n=w; text((w-n)>>1,y,s,st,0,max); }
static void clr(u16 x,u16 y,u16 w,u16 h){ while(h--){ u16 i; vaddr(V_A+((y*pw+x)<<1)); for(i=0;i<w;i++)VD=BLANK; y++; } }
static void panel(u16 x,u16 y,u16 w,u16 h){ while(h--) text(x,y++,"",1,w,0); }
static char nb[12];
static char* num(u16 v,u16 digs){ s16 i; for(i=digs-1;i>=0;i--){ nb[i]='0'+mod16(v,10); v=div16(v,10); } nb[digs]=0; return nb; }
static u16 f2s(u32 f){ return (u16)((f*1094UL)>>14); }
static char tb[12];
static char* tstr(u16 s){ u16 h=div16(s,3600); u16 m; s=mod16(s,3600); m=div16(s,60); s=mod16(s,60); { char*p=tb; if(h)*p++='0'+h,*p++=':'; *p++='0'+div16(m,10);*p++='0'+mod16(m,10);*p++=':';*p++='0'+div16(s,10);*p++='0'+mod16(s,10);*p=0; } return tb; }

/* ---- pad ---- */
enum{ P_U=1,P_D=2,P_L=4,P_R=8,P_B=16,P_C=32,P_A=64,P_S=128 };
static u8 held,edge,rep; static u8 rept;
static void pad(void){ u8 a,b,n; R8(0xA10003)=0x40; __asm__ volatile("nop\n\tnop\n\tnop"); a=R8(0xA10003); R8(0xA10003)=0; __asm__ volatile("nop\n\tnop\n\tnop"); b=R8(0xA10003); R8(0xA10003)=0x40;
	n=~((a&0x3F)|((b&0x30)<<2)); edge=n&~held; if(n!=held) rept=18; held=n; rep=edge; if(held&15){ if(!--rept){ rept=5; rep|=held&15; } } }

/* ---- sub CPU ---- */
static u8 seq, epoch; static u16 acked;
static void cmd(u16 c){ if(!++seq)seq=1; CMD[0]=((u16)seq<<8)|c; while(STAT[0]!=(((u16)seq<<8)|c)); }
static void sub_load(u32 lba,u16 n){ CMD[1]=lba>>16; CMD[2]=(u16)lba; CMD[3]=n; cmd(C_LOAD); }
static void sub_play(u32 lba,u32 f,u16 paused){ CMD[1]=lba>>16; CMD[2]=(u16)lba; CMD[3]=f>>16; CMD[4]=(u16)f; CMD[5]=paused; epoch=seq+1; if(!epoch)epoch=1; cmd(C_PLAY); }
#define DEL ((volatile Deliver*)BANK)
static u16 fresh(void){ return STAT[1]!=acked; }
static void ack(void){ acked=STAT[1]; CMD[7]=acked; }

/* ---- music engine ---- */
volatile u8 music_on; static u8 mpaused; static u8 evb[2][5376] AL; static volatile u8 evfull[2]; static u8 evcur,evw; static u32 evframe[2]; static u8 evmeta[2][96] AL; static u16 evsnap[2];
static const u8 *evp; static u16 evwait, slots_left; static u16 lacc; static u8 slotno; static u8 file_ready; volatile u8 *meta_now; static u8 zeros[24]; static u32 mframe; static u8 kick;
static u8 fm_tl[6][4], fm_alg[6], psg_vol[4], mfade; static u8 started;
static inline void ym(u16 port,u8 r,u8 v){ volatile u8*p=(volatile u8*)0xA04000+port; while(R8(0xA04000)&0x80); p[0]=r; __asm__ volatile("nop"); while(R8(0xA04000)&0x80); p[1]=v; }
static const u8 carr[8]={8,8,8,8,12,14,14,15};  /* bit = op slot order 1,3,2,4 as register order 0,1,2,3 */
static u8 tlf(u16 ch,u16 o){ u8 t=fm_tl[ch][o]; if(mfade&&((carr[fm_alg[ch]]>>o)&1)){ u16 n=t+mfade; t=n>127?127:n; } return t; }
static void fmw(u16 port,u8 r,u8 v){ u16 h=r&0xF0,c=r&3; if(c<3){ u16 ch=c+(port?3:0); if(h==0x40){ u16 o=(r>>2)&3; fm_tl[ch][o]=v; v=tlf(ch,o); } else if((r&0xFC)==0xB0){ fm_alg[ch]=v&7; } } ym(port,r,v); }
static void psgw(u8 v){ if((v&0x90)==0x90){ u16 c=(v>>5)&3; u16 a=v&15; psg_vol[c]=a; a+=mfade>>2; if(a>15)a=15; v=(v&0xF0)|a; } R8(0xC00011)=v; }
static void set_fade(u8 f){ u16 c,o; if(f>127)f=127; mfade=f; for(c=0;c<6;c++) for(o=0;o<4;o++) if((carr[fm_alg[c]]>>o)&1) ym(c>2?2:0,0x40+(o<<2)+(c>2?c-3:c),tlf(c,o)); for(c=0;c<4;c++){ u16 a=psg_vol[c]+(f>>2); if(a>15)a=15; R8(0xC00011)=0x90|(c<<5)|a; } CMD[6]=(CMD[6]&0xFF)|((u16)(f>=127?255:f<<1)<<8); }
static void ym_reset(void){ u16 c; for(c=0;c<7;c++) if(c!=3) ym(0,0x28,c); for(c=0;c<3;c++){ u16 o; for(o=0;o<4;o++){ ym(0,0x40+c+(o<<2),127); ym(2,0x40+c+(o<<2),127); ym(0,0x80+c+(o<<2),0xFF); ym(2,0x80+c+(o<<2),0xFF);} } ym(0,0x2B,0); ym(0,0x22,0); ym(0,0x27,0); R8(0xC00011)=0x9F; R8(0xC00011)=0xBF; R8(0xC00011)=0xDF; R8(0xC00011)=0xFF; for(c=0;c<24;c++)((u8*)fm_tl)[c]=127; for(c=0;c<4;c++)psg_vol[c]=15; }
static void run_list(const u8*p,u16 snap){ /* 0 end | 1 n wait n slots | 2 cnt (r v)* port0 | 3 cnt (r v)* port1 | 4 v psg */
	for(;;){ switch(*p++){ case 0: evp=snap?evp:0; return; case 1: evwait=*p++; evp=p; return;
		case 2:{ u16 n=*p++; while(n--){ fmw(0,p[0],p[1]); p+=2; } break; } case 3:{ u16 n=*p++; while(n--){ fmw(2,p[0],p[1]); p+=2; } break; }
		case 4: psgw(*p++); break; default: evp=0; return; } } }
static void slot(void){
	s16 d;
	if(!slots_left){ u8 n=evcur^1; if(!evfull[n]) return; d=(s16)((u16)(evframe[n]<<2)-STAT[2]); if(d>(started?1:0) || (!started && (STAT[3]&ST_BUFFER))) return;
		evfull[evcur]=0; evcur=n; mframe=evframe[n]; slots_left=48; slotno=0; evwait=0; meta_now=evmeta[n]; started=1;
		if(evsnap[n]) run_list(evb[n],1); evp=evb[n]+1024; }
	if(evp){ if(evwait) evwait--; if(!evwait) run_list(evp,0); }
	slots_left--; if(++slotno==12){ slotno=0; meta_now+=24; if(!slots_left) meta_now-=24; }
}
static volatile u8 busy;
static void adv(u16 lines12){ if(mpaused) return; __asm__ volatile("add.w %1,%0":"+m"(lacc):"d"(lines12)); if(busy) return; busy=1; /* V-int may arrive while H-int is still sending notes */
	while(*(volatile u16*)&lacc>=262){ __asm__ volatile("sub.w #262,%0":"+m"(lacc)); slot(); if(slots_left&&(s16)((u16)(mframe<<2)+4-(div16(slots_left+11,12))-STAT[2])<-3) slot(); if(*(volatile u16*)&lacc>1400) lacc=0; } busy=0; }
void music_hint(void){ adv(264); }
void music_vint(void){ adv((VC&1)?(313-220)*12:504); }
/* take deliveries from the sub CPU; file payloads stay until file_done() */
static void service(void){
	if(file_ready || !fresh()) return;
	if(DEL->type==2 && DEL->epoch==epoch && music_on){ u8 w=evcur^1; const u16*l=(const u16*)(BANK+0x80); if(evfull[w]) return; 
		evframe[w]=DEL->frame; copy_long(evmeta[w],(void*)(BANK+0x20),24); evsnap[w]=(DEL->flags&1)?l[0]:0; if(evsnap[w]) copy_long(evb[w],(void*)(BANK+0x84),(l[0]+3)>>2); copy_long(evb[w]+1024,(void*)(BANK+0x484),(l[1]+3)>>2); evfull[w]=1; }
	if(DEL->flags&2){ file_ready=1; return; }
	ack();
}
static void file_done(void){ file_ready=0; ack(); }
static void vsync(void){ u16 t=vticks; while(vticks==t) service(); service(); pad(); }
static void load_wait(u32 lba,u16 n){ sub_load(lba,n); while(!file_ready) vsync(); }
static void music_stop(void){ music_on=0; vreg(0,0x04); cmd(C_STOP); ym_reset(); meta_now=zeros; started=0; }
static void music_play(u32 lba,u32 f){ music_stop(); if(file_ready) file_done(); evfull[0]=evfull[1]=0; slots_left=0; evp=0; evcur=0; mfade=0; CMD[6]&=0xFF; mpaused=0; mframe=f; sub_play(lba,f,0); music_on=1; vreg(0,0x14); }
static void music_pause(u8 p){ u16 s=sr_set(0x2700); mpaused=p; if(p){ u8 k=mfade; set_fade(127); mfade=k; cmd(C_PAUSE); } else { cmd(C_RESUME); set_fade(mfade); } sr_set(s); }

/* ---- screens: "SCRN" u16 ntiles,flags; pal[64]; parm[32]; map 40x28; tiles ---- */
static u8 parm[32] AL;
static void fade_to(u8 to){ while(fade!=to){ if(fade<to)fade+=2; else fade-=2; vsync(); pal_push(); } }
static void show_scr(u32 lba,u16 n,u16 keepui){
	u16 i,y; const u16*p; u32 t; load_wait(lba,n); fade_to(14); disp(0);
	p=(const u16*)(FILEP+8); for(i=0;i<(keepui?48:64);i++) cram[i]=p[i]; copy_long(parm,(void*)(FILEP+136),8);
	p=(const u16*)(FILEP+168); for(y=0;y<28;y++){ vaddr(V_B1+(y<<7)); for(i=0;i<40;i++) VD=*p++; service(); }
	n=R16(FILEP+4); t=FILEP+2432; for(i=0;i<n;i+=64){ u16 k=n-i; if(k>64)k=64; dma_vram(t+((u32)i<<5),i<<5,k<<4); }
	file_done();
}
static void uipal(void){ u16 i; for(i=0;i<16;i++) cram[48+i]=toc->uipal[i]; }
static void show_art(u32 lba,u16 n,u16 x,u16 y){ u16 i,j; const u16*p; if(!lba){ return; } load_wait(lba,n); p=(const u16*)(FILEP+8); for(i=0;i<16;i++) cram[32+i]=p[i]; for(i=0;i<4;i++){ { u16 t=vticks; while(vticks==t); dma_vram(FILEP+64+((u32)i<<11),V_ART+(i<<11),1024); } } file_done(); pal_push(); for(j=0;j<16;j++){ vaddr(V_A+(((y+j)*pw+x)<<1)); for(i=0;i<16;i++) VD=0xC000|(T(V_ART)+(j<<4)+i); } }

#include "video.c"
#include "music.c"

static void splash(void){ u16 t; show_scr(toc->splash_lba,toc->splash_n,0); disp(1); fade_to(0); t=vticks; while((u16)(vticks-t)<toc->splash_ticks){ vsync(); if(edge&(P_S|P_A)) break; } fade_to(14); disp(0); }
void cmain(void){
	u16 i; vdp_disp=0x20; R8(0xA10009)=0x40; R16(0xA11100)=0x100; R16(0xA11200)=0x100; while(R8(0xA11100)&1); meta_now=zeros;
	acked=STAT[1]; seq=0; fade=14; mode(1); load_font(); pal_push(); ym_reset(); sr_set(0x2000);
	load_wait(toc_patch[0],(u16)toc_patch[1]); i=(u16)toc_patch[1]; copy_long(tocbuf,(void*)FILEP,(i>TOCMAX/2048?TOCMAX/2048UL:i)<<9); file_done();
	if(toc->flags&F_SPLASH) splash();
	if(toc->type==1) video_main(); else music_main();
	for(;;);
}
