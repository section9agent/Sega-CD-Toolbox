/* 32X player: video decoder, PWM sound, menu and visualiser graphics. Runs on both SH-2s. */
#include "sh.h"
Shared shared_ __attribute__((aligned(16)));
/* ---------------- slave: sound ---------------- */
static s32 a_err[2]; static u32 shown_n;
static void unpack(const s8*p,u16*out,u32 n,int c){ /* square-law delta sound to PWM widths; what the PWM cannot show is carried to the next sample */
	s32 v=*(const s16*)p,e=a_err[c],half=(SH->cyc-1)>>1,g; if(half<16) half=16; g=(half-8)*(s32)SH->vol>>8; p+=4; out+=c; half++;
	while(n--){ s32 x=*p++,d=x*(x<0?-x:x)*2,o; if(x&1) v+=d; else v=d; e+=v*g; o=e>>15; e-=o<<15; *out=(u16)(o+half); out+=2; } a_err[c]=e; }
void on_pwm(void){ volatile Shared*s=SH; u32 r=s->a_r,w=s->a_w,k; R16(0x2000401C)=0; R16(0x2000401C);
	for(k=0;k<3&&!(PWMMONO&0x8000);k++){ if(s->a_run&&r!=w){ PWMST=((u32*)THRU(ARING))[r&(ARINGN-1)]; r++; } else { u32 h=((u32)s->cyc>>1)+1; PWMST=h<<16|h; if(s->a_run) s->a_under++; } } s->a_r=r; }
static u32 silent;
static void slave_audio(void){ volatile Shared*s=SH; if(s->a_reset){ s->a_run=0; s->a_w=s->a_r=0; a_err[0]=a_err[1]=0; s->a_done=s->a_req; s->a_reset=0; return; }
	if(s->a_done!=s->a_req){ const u8*p=(const u8*)THRU(s->a_pb[s->a_done&3]); u32 n=*(const u16*)(p+2),fl=*(const u16*)(p+4),w=s->a_w,at=w&(ARINGN-1); u32*const tmp=STMP; u32 i; const u32*q; u32*d;
		if(n>1536) n=1536; purge(); if(s->a_w-s->a_r+n>ARINGN) return; /* wait for room */ p=(const u8*)s->a_pb[s->a_done&3];
		unpack((const s8*)p+16,(u16*)tmp,n,0); if(fl&2) unpack((const s8*)p+16+4+n,(u16*)tmp,n,1); else for(i=0;i<n;i++) ((u16*)tmp)[i*2+1]=((u16*)tmp)[i*2];
		q=tmp; d=ARING; for(i=0;i<n;i++){ d[at]=q[i]; at=(at+1)&(ARINGN-1); } s->a_w=w+n; s->a_done++; } (void)silent; }
void on_vint_s(void){ R16(0x20004016)=0; R16(0x20004016); }
void on_cmd_s(void){ R16(0x2000401A)=0; R16(0x2000401A); } void on_pwm_m(void){ R16(0x2000401C)=0; R16(0x2000401C); } void on_hint(void){ R16(0x20004018)=0; R16(0x20004018); } void on_vres(void){ R16(0x20004014)=0; for(;;); }
/* jobs the master hands over: 1 copy picture lines, 2 effect lines */
static void copy_rows(int y0,int y1,int x,int w,int top){ int y; const u16*s=REF+y0*w; for(y=y0;y<y1;y++){ copy16(FB+256+(y*320)+x,s,w>>3); s+=w; } (void)top; }
static u16 lbS[160] __attribute__((aligned(16))),lbM[160] __attribute__((aligned(16)));
static void run_job(void){ volatile Shared*s=SH; u32 j=s->job; if(j==s->jobdone) return; if((j&3)==1){ purge(); copy_rows(s->jobarg[0],s->jobarg[1],s->jobarg[2],s->jobarg[3],0); } else if((j&3)==2){ purge(); if(fxid) fx_part(s->jobarg[2],s->jobarg[0],s->jobarg[1],lbS); else pic_part(s->jobarg[0],s->jobarg[1],lbS); } else if((j&3)==3){ purge(); fx_post(s->jobarg[0],s->jobarg[1],lbS); } s->jobdone=j; }
void slave(void){ int i; CCR=0x10; CCR=0x01; while(COMM[0]);
	PWMCYC=1044; PWMCTL=0x0205; for(i=0;i<3;i++) PWMMONO=522;
	R8(0x20004001)=1; set_sr(0x20); for(;;){ slave_audio(); run_job(); } }
/* ---------------- master ---------------- */
extern u16 fxid; static volatile struct { u16 cmd,a,b,c; } q[16]; static volatile u32 qh,qt; static volatile u32 dma_busy; static volatile u32 pend_frames; static volatile u8 ui_new; static volatile u8 rst,show_req,show_first,cur_cmd; static u16 palbuf[256+16] __attribute__((aligned(16)));
#define CHCR0 R32(0xFFFFFF8C)
static u32 dst_addr(u32 what,u32 off){ switch(what){ case 0: return (u32)PKT(0)+off; case 1: return (u32)PKT(1)+off; case 2: return (u32)BGIMG+off; case 3: return (u32)TEX+off; case 4: return (u32)ART+off; case 6: return (u32)BGIMG+65536+off; case 5: return (u32)wid_in+off; case 7: return (u32)palbuf+off; case 9: return (u32)vubuf+off; case 10: return (u32)PKT(0)+0x1000+off; case 11: return FXCODE+off; default: return (u32)WORK+off; } }
/* keeps the sound in step with the disc clock by bending the sample rate a hair (under 0.4%) */
static s32 ef; static u16 tick_l; static u8 tick_n;
static void audio_sync(u32 a,u16 frame){ volatile Shared*s=SH; s32 at,adj; /* a: bit 0 start, rest = wanted delay in samples */
	if(a&1){ s->a_run=1; ef=0; shown_n=0; tick_l=0; } shown_n+=(u16)(frame-tick_l); tick_l=frame; at=(s32)(shown_n*s->frame_r0)-(s32)(a>>1); if(at<0) return;
	at-=(s32)s->a_r; if(at<3000&&at>-3000) ef+=(at*16-ef)>>5; adj=-(ef>>9); if(adj>4)adj=4; if(adj<-4)adj=-4; if(++tick_n>=24||(adj-s->cycadj)*(adj-s->cycadj)>4){ tick_n=0; if(adj!=s->cycadj){ s->cycadj=adj; PWMCYC=s->cyc+adj; } } }
void on_cmd(void){ u16 c=COMM[0],k=c&255; R16(0x2000401A)=0; R16(0x2000401A); if(COMM[1]==c) return;
	if(k==M_DATA){ /* what, offset/16, words */ u32 to=dst_addr(COMM[2]>>12,(u32)(COMM[2]&0xFFF)<<4); (void)CHCR0; CHCR0=0x44E0; R32(0xFFFFFF80)=FIFO; R32(0xFFFFFF84)=to|0x20000000; R32(0xFFFFFF88)=COMM[3]; R32(0xFFFFFFB0)=1; CHCR0=0x44E1; }
	else { if(k==M_RESET){ qh=qt; SH->a_reset=1; pend_frames=0; rst=1; show_req=0; COMM[7]=qt; COMM[1]=c; return; }
		if(k==M_TICK){ COMM[1]=c; audio_sync(COMM[2],COMM[3]); return; }
		if(k==M_SHOW){ show_req=1; if(COMM[2]) show_first=1; COMM[1]=c; return; }
		if(k==M_PAUSE) SH->a_run=0; else if(k==M_RESUME) SH->a_run=1; else if(k==M_VOL) SH->vol=COMM[2]; else if(k==M_UI){ wdirty[COMM[2]>>5]|=1u<<(COMM[2]&31); ui_new=1; }
		else { if(k==M_PKT||k==M_AUDIO){ SH->a_pb[SH->a_req&3]=(u32)PKT(COMM[2]&1); SH->a_req++; if(k==M_AUDIO){ volatile Shared*s=SH; const u16*p=(const u16*)THRU(PKT(COMM[2]&1)); s->frame_r0=p[1]; if(p[0]!=s->cyc){ s->cyc=p[0]; s->cycadj=0; PWMCYC=p[0]; } COMM[1]=c; return; } pend_frames++; } q[qt&15].cmd=k; q[qt&15].a=COMM[2]; q[qt&15].b=COMM[3]; qt++; } }
	COMM[1]=c; }
static volatile u32 vt; u8 vu[8]; static u16 pal_tgt[256]; static u16 fade_cur=0,fade_to=32; static u8 pal_dirty;
static u16 cur_fs; void on_vint_m(void){ R16(0x20004016)=0; R16(0x20004016); vt++; }
static void wait_v(void){ u32 t=vt; while(vt==t); }
static void wait_flip(void){ while((FBCTL&1)!=cur_fs); }
static void flip(void){ cur_fs^=1; FBCTL=cur_fs; }
static void linetab(int first,int n,int stride){ int y; u16 a=first; volatile u16*f=FB; for(y=0;y<256;y++){ f[y]=(y<n)?a:0; a+=stride; } }
static void fill(u32 v,int words){ u32*p=(u32*)FB+128; words>>=1; while(words--) *p++=v; }
/* direct colour screen, h lines of w pixels centred; black lines use a blank line kept after the picture */
static int vw,vh;
static void video_mode(int w,int h){ int k; vw=w; vh=h; DISPMODE=0; for(k=0;k<2;k++){ volatile u16*f; int y,top=(224-h)>>1; wait_flip(); fill(0,65280-0); f=FB; for(y=0;y<256;y++) f[y]=(y>=top&&y<top+h)?256+(y-top)*320:256+h*320; flip(); wait_flip(); } }
static void show_mode(u16 m){ wait_v(); DISPMODE=m; }
/* colour conversion for the code books */
static u8 clip5[1536]; static s16 rv[256],gu[256],gv[256],bu[256];
static const u8 dith[16]={0,4,1,5, 6,2,7,3, 1,5,0,4, 7,3,6,2};
static void tables(void){ int i; for(i=0;i<1536;i++){ int v=i-512; clip5[i]=v<0?0:v>255?31:v>>3; } for(i=0;i<256;i++){ int c=i-128; rv[i]=(c*359)>>8; gu[i]=(-c*88)>>8; gv[i]=(-c*183)>>8; bu[i]=(c*454)>>8; } }
static const u8* load_cb(const u8*p,int big){ const u8*map=p; int i,j; p+=32;
	for(i=0;i<256;i++) if(map[i>>3]&(0x80>>(i&7))){ s32 y0=p[0],y1=p[1],y2=p[2],y3=p[3]; const u8*r=clip5+512+rv[p[5]],*g=clip5+512+gu[p[4]]+gv[p[5]],*b=clip5+512+bu[p[4]];
		#define PX(y,d) ({ s32 _y=(y)+(d); (u32)((b[_y]<<10)|(g[_y]<<5)|r[_y]); })
		if(!big){ u32*o=CB4+i*2; o[0]=PX(y0,2)<<16|PX(y1,5); o[1]=PX(y2,6)<<16|PX(y3,1); }
		else { u32*o=CB1+i*8; /* bilinear patch through the four quarter averages */ s32 l=5*y0-y2,rr=5*y1-y3,dl=2*(y2-y0),dr=2*(y3-y1); const u8*dt=dith; for(j=0;j<4;j++){ s32 a=5*l-rr+8,dd=2*(rr-l); s32 p0=a>>4,p1=(a+dd)>>4,p2=(a+2*dd)>>4,p3=(a+3*dd)>>4; if(p0<-200)p0=-200; if(p3<-200)p3=-200; if(p0>450)p0=450; if(p3>450)p3=450; *o++=PX(p0,dt[0])<<16|PX(p1,dt[1]); *o++=PX(p2,dt[2])<<16|PX(p3,dt[3]); dt+=4; l+=dl; rr+=dr; } }
		p+=6; }
	return p; }
#define ROW (640/4)
static void decode(const u8*pk){ const u16*h=(const u16*)pk; int bw=h[3]>>8,bh=h[3]&255,x,y,n=h[1]; u32 st=bw*4; const u8*p=pk+16+((h[2]&2)?2:1)*(4+n),*modes; u32 mb=0; int mc=0; u16*ref=REF; int w=bw*8;
	if(h[2]&4) p=load_cb(p,1); if(h[2]&8) p=load_cb(p,0); modes=p; p+=(bw*bh+3)>>2;
	for(y=0;y<bh;y++) for(x=0,ref=REF+y*w*8;x<bw;x++,ref+=8){ u32*d=(u32*)ref; u32 m; if(!mc){ mb=*modes++; mc=4; } m=mb>>6; mb=(mb<<2)&255; mc--;
		if(m==0) continue;
		if(m==1){ const u16*s=ref+(s8)p[0]+(s8)p[1]*w; int j,sw=w; u16*o=ref; if(s<ref){ s+=7*w; o+=7*w; sw=-w; } p+=2; /* last line first when moving down, so nothing is overwritten before it is read */
			if((u32)s&2) for(j=0;j<8;j++){ u16 a=s[0]; const u32*z=(const u32*)(s+1); u32 b=z[0],c=z[1],e=z[2]; u16 g=s[7]; o[0]=a; o[1]=b>>16; o[2]=b; o[3]=c>>16; o[4]=c; o[5]=e>>16; o[6]=e; o[7]=g; o+=sw; s+=sw; }
			else for(j=0;j<8;j++){ const u32*z=(const u32*)s; u32*y_=(u32*)o; u32 a=z[0],b=z[1],c=z[2],e=z[3]; y_[0]=a; y_[1]=b; y_[2]=c; y_[3]=e; o+=sw; s+=sw; } }
		else if(m==2){ const u32*c=CB1+(*p++<<3); int j; for(j=0;j<4;j++){ u32 a=c[0],b=c[1],t0=(a&0xFFFF0000)|(a>>16),t1=(a<<16)|(a&0xFFFF),t2=(b&0xFFFF0000)|(b>>16),t3=(b<<16)|(b&0xFFFF); c+=2; d[0]=t0;d[1]=t1;d[2]=t2;d[3]=t3; d+=st; d[0]=t0;d[1]=t1;d[2]=t2;d[3]=t3; d+=st; } }
		else { u32 sm=*p++; int k; for(k=0;k<4;k++,sm<<=2){ u32*o=d+(k&1)*2+(k>>1)*4*st; u32 t=(sm>>6)&3; if(!t) continue;
			if(t==1){ const u32*c=CB1+(*p++<<3); o[0]=c[0];o[1]=c[1];o+=st;o[0]=c[2];o[1]=c[3];o+=st;o[0]=c[4];o[1]=c[5];o+=st;o[0]=c[6];o[1]=c[7]; }
			else if(t==2){ const u32*a=CB4+(p[0]<<1),*b=CB4+(p[1]<<1); o[0]=a[0];o[1]=b[0];o+=st;o[0]=a[1];o[1]=b[1];o+=st; a=CB4+(p[2]<<1); b=CB4+(p[3]<<1); p+=4; o[0]=a[0];o[1]=b[0];o+=st;o[0]=a[1];o[1]=b[1]; }
			else { u32 v=*p++; u16*e=(u16*)o; const u16*s=e+(s32)(v>>4)-8+((s32)(v&15)-8)*w; int j,sw=w; if(s<e){ s+=3*w; e+=3*w; sw=-w; } for(j=0;j<4;j++){ u16 a=s[0],b=s[1],c=s[2],g=s[3]; e[0]=a;e[1]=b;e[2]=c;e[3]=g; e+=sw; s+=sw; } } } } } }
/* the dividing line between the two processors follows whoever finished first */
static int bal=112;
static void split(int kind,int y0,int y1,int a2,int a3){ volatile Shared*s=SH; int mid=kind==2?bal:(y0+y1)>>1; s->jobarg[0]=mid; s->jobarg[1]=y1; s->jobarg[2]=a2; s->jobarg[3]=a3; s->job=((s->job>>2)+1)<<2|kind; if(kind==1) copy_rows(y0,mid,a2,a3,0); else if(kind==3) fx_post(y0,mid,lbM); else { if(fxid) fx_part(a2,y0,mid,lbM); else pic_part(y0,mid,lbM); if(s->jobdone!=s->job){ if(bal<200) bal+=4; } else if(bal>28) bal-=2; } while(s->jobdone!=s->job); }
static u8 ready,mode,art_new;
static void pal_send(void){ int i; if(FBCTL&0x2000||1){ for(i=0;i<256;i++){ u32 c=pal_tgt[i]; if(fade_cur<32){ u32 r=((c&31)*fade_cur)>>5,g=(((c>>5)&31)*fade_cur)>>5,b=(((c>>10)&31)*fade_cur)>>5; c=(c&0x8000)|b<<10|g<<5|r; } PAL[i]=c; } } }
static u16 art_on,art_x,art_y; static u8 skipshow,vui; static u32 lastpk;

static void draw_art(void){ int y,x; const u8*a=ART; static u8 sh; if(!art_on) return; if(art_new){ art_new=0; sh=0; } if(sh<140) sh+=14;
	for(y=0;y<art_on;y++){ int yy=art_y+y; u8*f=PXL(yy)+art_x; const u8*s=a+y*128; if(yy>=224) break; if(sh<128){ /* a new cover opens from its middle row */ int d=y<64?63-y:y-64; if(d>(sh>>1)) continue; } copy16(f,s,8); if(y==0||y==art_on-1) for(x=0;x<128;x+=2) *(u16*)(f+x)=0x0E0E; else { f[0]=f[127]=14; } if(sh<128&&0) f[x]=15; } }
static u32 fxt,fxspeed;
/* a stopped movie becomes the backdrop for a menu: its last picture in shades of the theme colour */
static void freeze(void){ int x,y,l=(320-vw)>>1,top=(224-vh)>>1; const u16*s=REF; u8*d=BGIMG; static u8 ln[320]; int live=mode==2; DISPMODE=0; ready=0;
	/* the picture sits in the same memory, two bytes a dot: squeeze it to one byte in place first, then spread it out from the bottom */
	if(live){ for(y=0;y<vw*vh;y++){ u32 c=s[y]; int v=(c&31)*5+(c>>5&31)*9+(c>>10&31)*2; d[y]=16+(v>>3); } for(y=vh-1;y>=0;y--){ for(x=0;x<vw;x++) ln[x]=d[y*vw+x]; { u8*o=d+(y+top)*320; for(x=0;x<l;x++) o[x]=o[319-x]=16; for(x=0;x<vw;x++) o[l+x]=ln[x]; } } for(y=0;y<224;y++) if(y<top||y>=top+vh) for(x=0;x<320;x++) d[y*320+x]=16; }
	else for(y=0;y<17920;y++) ((u32*)d)[y]=0x10101010;
	{ int i; u32 a=pal_tgt[14],b=0x7FFF; for(i=0;i<80;i++){ u32 c=0; int k; for(k=0;k<15;k+=5){ int p=a>>k&31,q=b>>k&31,v; v=i<56?p*i/56:p+(q-p)*(i-56)/24; c|=(u32)v<<k; } if(i<64) pal_tgt[16+i]=c; if(!(i&1)&&i<56) pal_tgt[128+(i>>1)]=(c>>2)&0x1CE7; } pal_dirty=1; } }
static void page(void){ int k; if(mode!=1){ DISPMODE=0; for(k=0;k<2;k++){ wait_flip(); fill(0,36352); linetab(256,224,160); flip(); wait_flip(); } } mode=1; pal_dirty=1; }

static void done_cmd(void){ set_sr(0xF0); if(!rst) COMM[7]=qh; set_sr(0x20); }
extern u32 nframes;
void master(void){ u32 lastv=0; { extern u32 __bss[],__end[]; u32*b=__bss; while(b<__end) *b++=0; } CCR=0x10; CCR=0x01; SH->vol=256; SH->cyc=1044; tables(); ui_clear(); while(COMM[0]); COMM[2]=COMM[3]=COMM[7]=0; R8(0x20004000)=0x80; cur_fs=FBCTL&1; R8(0x20004001)=0x0A; set_sr(0x20); COMM[1]=1;
	for(;;){ u16 c=0,a=0,b=0;
		if(rst){ rst=0; ready=0; show_first=0; skipshow=0; }
		if(show_req&&skipshow){ show_req=0; skipshow--; continue; }
		if(ready&&show_req){ u8 f=show_first; show_req=0; show_first=0; flip(); ready=0; if((DISPMODE&3)!=2){ wait_flip(); show_mode(2); } (void)f; continue; }
		if(qh!=qt&&!(ready&&q[qh&15].cmd==M_PKT)){ /* a picture that has to wait must not keep closing the door on interrupts */ set_sr(0xF0); if(qh!=qt){ c=q[qh&15].cmd; a=q[qh&15].a; b=q[qh&15].b; if(c==M_PKT&&ready) c=0; else qh++; } set_sr(0x20); } /* interrupts stay open while idle: some emulators only look for them now and then */
		if(c){ switch(c){
			case M_PKT: { const u8*pk=PKT(a&1); const u16*h; purge(); h=(const u16*)pk; if(SH->cyc!=h[0]){ SH->cyc=h[0]; SH->cycadj=0; PWMCYC=h[0]; } SH->frame_r0=h[1];
				if(vw!=(h[3]>>8)*8||vh!=(h[3]&255)*8||mode!=2){ ov_on=0; video_mode((h[3]>>8)*8,(h[3]&255)*8); mode=2; }
				decode(pk); if(rst) break; if(ui_new){ ui_new=0; ui_update(); vui=1; } wait_flip(); split(1,0,vh,(320-vw)>>1,vw); ui_video(vw,vh,(320-vw)>>1,(224-vh)>>1,pal_tgt); lastpk=vt; while(!rst&&(s32)(SH->a_done-SH->a_req)<-1); if(!rst) ready=1; } break;
			case M_OFF: ov_on=0; DISPMODE=0; mode=0; art_on=0; ready=0; ui_clear(); break;
			case M_PAL: { int i; const u16*s=(const u16*)THRU(palbuf); for(i=0;i<b;i++) pal_tgt[a+i]=s[i]; pal_dirty=1; break; }
			case M_ART: art_x=a>>8; art_x*=2; art_y=a&255; art_on=b; art_new=1; break;
			case M_UICLR: ui_new=0; ui_clear(); art_on=0; break;
			case M_FREEZE: { int i; freeze(); ov=TEX; ov_on=1; ui_clear(); fxid=0; for(i=0;i<256;i++) dim[i]=i; for(i=16;i<80;i++) dim[i]=128+((i-16)>>2)*3/2; fxspeed=1; page(); fade_cur=fade_to=32; break; }
			case M_FADE: fade_to=a; if(b) fade_cur=a; pal_dirty=1; break;
			case M_FX: { wait_flip(); purge(); ov_on=1; ov=*(const u16*)THRU(palbuf+256)?(u8*)BGIMG:TEX; if(!(a&0x8000)) ui_clear(); else ui_logo(); a&=0x7FFF; fxid=*(const u16*)THRU(palbuf+256); if(fxid) fx_init((const FxParm*)THRU(palbuf+256)); else { int n=((const u16*)THRU(palbuf+256))[2]; /* a picture made for a menu brings a second, darkened set of its n colours */ for(int i=0;i<256;i++) dim[i]=i>=16&&i<16+n?i+n:i; } fxspeed=a?a:1; if(b) fxt=0; page(); purge(); break; }
			} done_cmd(); continue; }
		if(mode==2&&ui_new&&!show_req&&vt-lastpk>7&&(DISPMODE&3)==2){ ui_new=0; ui_update(); if(ready){ flip(); ready=0; skipshow=1; } wait_flip(); split(1,0,vh,(320-vw)>>1,vw); ui_video(vw,vh,(320-vw)>>1,(224-vh)>>1,pal_tgt); flip(); continue; }
		if(mode==1&&vt!=lastv){ u32 v=vt,dv=v-lastv; int i; lastv=v; if(dv>4)dv=4; vtime=v; if(ui_new){ ui_new=0; ui_update(); } if(ui_on) ui_frame(dv); for(i=0;i<6;i++) vu[i]=COMM[4+(i>>1)]>>((i&1)?0:8); vu[6]=(vu[0]+vu[1])>>1; vu[7]=(vu[2]+vu[3]+vu[4])/3;
			if(fade_cur!=fade_to){ int s=dv*2; if(fade_cur<fade_to){ fade_cur+=s; if(fade_cur>fade_to)fade_cur=fade_to; } else fade_cur=fade_cur>s+fade_to?fade_cur-s:fade_to; pal_dirty=1; }
			fxt+=dv*fxspeed; if(fxid) fx_frame(fxt); wait_flip(); split(2,0,224,fxt,0); if(fxid&&fx_two()&&ui_on) split(3,0,224,0,0); draw_art(); nframes++; if(pal_dirty){ if(DISPMODE&3) while(!(FBCTL&0x8000)); pal_send(); pal_dirty=0; } flip(); if((DISPMODE&3)!=1){ wait_flip(); show_mode(1); } }
	} }
u32 nframes;
void* memcpy(void*d,const void*s,unsigned n){ unsigned char*a=d; const unsigned char*b=s; while(n--) *a++=*b++; return d; }
