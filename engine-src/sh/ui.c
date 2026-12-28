/* Text, panels, highlight bar, meters and progress bar drawn by the 32X.
   Letters live in a 4-bit layer (`ov`) that goes on top of the moving scene through the frame buffer's overwrite area, where zero bytes leave the picture alone.
   Colours 1-15: 1 shadow, 2-4 text, 5-7 accent, 8-10 quiet, 11-13 highlight bar, 14 frame, 15 bright. 156-159: meter low, middle, high, off. */
#include "sh.h"
typedef struct { u16 o; u8 w,h; s8 l; u8 t,a; } Glyph;
#include "font.h"
static const Glyph*const FG[3]={fs_g,fb_g,ft_g}; static const u8*const FD[3]={fs_d,fb_d,ft_d}; static const u8 FH[3]={14,19,11};
Wid wid_in[NWID] __attribute__((aligned(16))); volatile u32 wdirty[2]; u8 vubuf[32] __attribute__((aligned(16))); u8 *ov=(u8*)BGIMG; u32 vtime; u8 ui_on,ov_on;
static Wid wid[NWID] __attribute__((aligned(16))); static u8 ovl[224]; static s16 mq_o[NWID],mq_w[NWID],mq_t[NWID]; static u8 list[12],nl; static s32 sely,selh; static u8 selset; static s16 rev; static u8 vl[12],vp[12]; static u8 blinkon; static s16 prog;
static void mark(int y0,int y1){ int y,i; if(!ov_on) return; if(y0<0)y0=0; if(y1>224)y1=224; for(y=y0;y<y1;y++){ const u32*p=(const u32*)(ov+y*160); u32 a=0; for(i=0;i<40;i++) a|=p[i]; ovl[y]=a!=0; } }
void ui_overinit(void){ int i; u32*p=(u32*)ov; if(!ov_on) return; for(i=0;i<8960;i++) p[i]=0; for(i=0;i<224;i++) ovl[i]=0; }
static void wclear(void){ int i; for(i=0;i<NWID;i++){ wid[i].type=0; mq_o[i]=0; } wdirty[0]=wdirty[1]=0; nl=0; selset=0; rev=0; ui_on=0; }
void ui_clear(void){ wclear(); ui_overinit(); }
static void wipe(int x,int y,int w,int h){ int i; if(!ov_on) return; if(x<0){ w+=x; x=0; } if(x+w>320) w=320-x; if(y<0){ h+=y; y=0; } if(y+h>224) h=224-y; for(;h>0;h--,y++){ u8*p=ov+y*160; int a=x,b=x+w; if(a&1){ p[a>>1]&=0xF0; a++; } if(b&1){ b--; p[b>>1]&=0x0F; } for(i=a>>1;i<b>>1;i++) p[i]=0; } }
static void dot(int x,int y,int c){ u8*p=ov+y*160+(x>>1); if(x&1) *p=(*p&0xF0)|c; else *p=(*p&0x0F)|c<<4; }
static void dot0(int x,int y){ u8*p=ov+y*160+(x>>1); if(x&1){ if(!(*p&0x0F)) *p|=1; } else if(!(*p&0xF0)) *p|=16; }
static const Glyph* gof(int f,int c){ if(c<32||c>127) c='?'; return &FG[f][c-32]; }
static void draw_(int k);
static int width(const Wid*w){ int n=0,f=w->font; const u8*s=(const u8*)w->s; for(;*s;s++) n+=(w->type==W_WIDE&&*s>=128)?16:gof(f,*s)->a; return n; }
/* one letter, twice: shadow first, so neighbouring letters are never covered by it */
static void letter(const u8*d,int bpr,int gw,int gh,int x,int y,int l,int r,int base,int pass){ int i,j; for(j=0;j<gh;j++,d+=bpr){ int yy=y+j+(pass?0:1); if(yy<0||yy>=224) continue; for(i=0;i<gw;i++){ int v=(d[i>>2]>>(6-(i&3)*2))&3,xx; if(!v) continue; xx=x+i+(pass?0:1); if(xx<l||xx>=r) continue; if(pass) dot(xx,yy,base+v-1); else if(v>1) dot0(xx,yy); } } }
static void draw(int k){ Wid*w=&wid[k]; if(!ov_on) return; draw_(k); }
static void draw_(int k){ Wid*w=&wid[k]; const u8*s; int x,pass,y=w->y,f=w->font,l=w->x,r=w->x+w->w,tw=mq_w[k],base=2+w->col*3,o; wipe(w->x,w->y,w->w,w->h+1);
	if(l<0)l=0; if(r>320)r=320; if(!(w->flags&WF_BLINK)||blinkon) for(pass=0;pass<2;pass++){ x=w->x-mq_o[k]; if(w->flags&WF_CENTER&&tw<w->w) x=w->x+((w->w-tw)>>1); else if(w->flags&WF_RIGHT) x=w->x+w->w-tw-1;
		for(o=0;o<2;o++){ for(s=(const u8*)w->s;*s;s++){ if(w->type==W_WIDE&&*s>=128){ if(x>-16&&x<r){ const u8*b=WIDE(k)+((*s&127)<<5); u8 g[4]; int j; for(j=0;j<16;j++){ u32 q=b[j*2]<<8|b[j*2+1],m; int i; for(i=0;i<4;i++){ m=(q>>(12-i*4))&15; g[i]=((m&8)?0xC0:0)|((m&4)?0x30:0)|((m&2)?0x0C:0)|((m&1)?3:0); } letter(g,4,16,1,x,y+j-1,l,r,base,pass); } } x+=16; }
				else { const Glyph*g=gof(f,*s); if(x>-24&&x<r&&g->h) letter(FD[f]+g->o,(g->w+3)>>2,g->w,g->h,x+g->l,y+g->t+(w->type==W_WIDE?2:0),l,r,base,pass); x+=g->a; } }
			if(!mq_o[k]||tw<=w->w) break; x+=40; /* the start of the name follows its end */ } }
	mark(w->y,w->y+w->h+1); }
/* takes over what the 68000 changed */
void ui_update(void){ int k; for(k=0;k<NWID;k++) if(wdirty[k>>5]>>(k&31)&1){ const u32*s=(const u32*)THRU(&wid_in[k]); u32*d=(u32*)&wid[k]; Wid old=wid[k]; int i; set_sr(0xF0); wdirty[k>>5]&=~(1u<<(k&31)); set_sr(0x20); for(i=0;i<20;i++) d[i]=s[i]; wid[k].s[63]=0; ui_on=1;
		if(old.type==W_TEXT||old.type==W_WIDE) if(old.x!=wid[k].x||old.y!=wid[k].y||old.w!=wid[k].w||old.h!=wid[k].h||wid[k].type!=old.type){ wipe(old.x,old.y,old.w,old.h+1); mark(old.y,old.y+old.h+1); }
		if(wid[k].type==W_TEXT||wid[k].type==W_WIDE){ if(!wid[k].h) wid[k].h=wid[k].type==W_WIDE?17:FH[wid[k].font]; for(i=0;i<64;i++) if(wid[k].s[i]!=old.s[i]||!old.s[i]) break; if((i<64&&wid[k].s[i]!=old.s[i])||!(wid[k].flags&WF_MARQ)||!(old.flags&WF_MARQ)){ mq_o[k]=0; mq_t[k]=0; } mq_w[k]=width(&wid[k]); draw(k); } }
	nl=0; for(k=0;k<NWID&&nl<12;k++) if(wid[k].type==W_PANEL) list[nl++]=k; for(k=0;k<NWID&&nl<12;k++) if(wid[k].type>W_PANEL&&wid[k].type!=W_ART) list[nl++]=k; }
/* once per picture: everything that moves by itself */
void ui_frame(u32 dv_){ int k,i; if(rev<120) rev+=dv_*9; i=(vtime>>5)&1; if(i!=blinkon){ blinkon=i; for(k=0;k<NWID;k++) if(wid[k].type==W_TEXT&&wid[k].flags&WF_BLINK) draw(k); }
	for(k=0;k<NWID;k++){ Wid*w=&wid[k]; if((w->type==W_TEXT||w->type==W_WIDE)&&w->flags&WF_MARQ&&mq_w[k]>w->w){ mq_t[k]+=dv_; if(mq_t[k]>70){ mq_o[k]+=dv_>1?dv_>>1:1; if(mq_o[k]>=mq_w[k]+40){ mq_o[k]=0; mq_t[k]=0; } draw(k); } }
		else if(w->type==W_SEL){ s32 ty=w->y<<8,th=w->h<<8; if(!selset||w->flags&WF_NOW){ sely=ty; selh=th; selset=1; } else for(i=0;i<(int)dv_;i++){ s32 d=ty-sely; sely+=d/4; if(d<200&&d>-200) sely=ty; selh+=(th-selh)/4; } }
		else if(w->type==W_PROG){ int t=w->val; prog=(t-prog<8&&t-prog>-8)?t:prog+(t-prog)/4; } }
	{ const u8*v=(const u8*)THRU(vubuf); for(i=0;i<11;i++){ int a=v[i]; if(a>vl[i]) vl[i]=(vl[i]+a*3)>>2; else vl[i]=vl[i]>a+4*dv_?vl[i]-4*dv_:a; vp[i]=v[12+i]; } } }
static const u8 ins[6]={5,3,2,1,1,0};
int ui_touch(int y){ int i; if(y<112-rev||y>112+rev) return 0; for(i=0;i<nl;i++){ const Wid*w=&wid[list[i]]; if(w->type==W_SEL){ int a=sely>>8; if(y>=a&&y<a+(selh>>8)) return 1; } else if(y>=w->y&&y<w->y+w->h) return 1; } return 0; }
u16 fxid; u8 dim[256];
#define SET(x,c) do{ int _x=(x); if(_x>=0&&_x<320) b[_x]=(c); }while(0)
int ui_line(int y,u8*b){ int i,x,n=0; if(y<112-rev||y>112+rev) return 0; for(i=0;i<nl;i++){ const Wid*w=&wid[list[i]]; int l=w->x,r=l+w->w,q=y-w->y,h=w->h;
	switch(w->type){
	case W_PANEL: { int e,k; const u8*t=dim; if(q<0||q>=h) break; n=1; e=q<h-1-q?q:h-1-q; k=e<6?ins[e]:0; l+=k; r-=k; if(l<0)l=0; if(r>320)r=320;
			if(w->val&1){ for(x=l;x<r;x++) if((x+y)&1) b[x]=1; } else { u16*o; x=l; if(x&1){ b[x]=t[b[x]]; x++; } o=(u16*)(b+x); for(;x+1<r;x+=2,o++){ u32 v=*o; *o=t[v>>8]<<8|t[v&255]; } if(x<r) b[x]=t[b[x]]; }
			if(q==0||q==h-1) for(x=l;x<r;x++) b[x]=14; else { int g=e<6?(e==1?3:e<4?2:1):1; for(k=0;k<g;k++){ SET(l+k,14); SET(r-1-k,14); } if(q==1&&!(w->val&2)) for(x=l+4;x<r-4;x++) if(x&1) b[x]=15; }
		break; }
	case W_SEL: { int a=sely>>8,hh=selh>>8,c; q=y-a; if(q<0||q>=hh) break; n=1; c=q==0?15:q<hh/3?13:q<hh-2?12:11; if(q==0||q==hh-1){ l+=2; r-=2; } else if(q==1||q==hh-2){ l++; r--; }
			for(x=l;x<r-48;x++) b[x]=c; if(x<l)x=l; for(;x<r;x++){ static const u8 bay[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5}; if((r-x)>bay[(y&3)<<2|(x&3)]*3) b[x]=c; } break; }
	case W_PROG: { int k=l+2+((w->w-4)*prog>>10); if(q<0||q>=h) break; n=1; if(q==0||q==h-1){ l++; r--; } for(x=l;x<r;x++) b[x]=(q==0||q==h-1||x==l||x==r-1)?14:x<k?(q<h/2?13:12):1; if(q>0&&q<h-1) for(x=k-1;x<=k+1;x++) if(x>l&&x<r-1) b[x]=15; break; }
	case W_VU: { int st=w->w/11,c; if(q<0||q>=h) break; q=h-1-q; n=1; if(q%3==2) break; for(i=i,c=0;c<11;c++){ int v=vl[c]*h>>7,p=vp[c]*h>>7,col=q<v?(q*8>h*6?158:q*8>h*4?157:156):159,a=l+c*st; u16*o; if(p>2&&q<=p&&q>p-3) col=15; a=(a+1)&~1; o=(u16*)(b+a); for(x=0;x<(st-3)>>1;x++) *o++=col<<8|col; } break; } } }
	return n; }
/* letters on top of a finished line */
void ui_over(int y){ const u32*p; volatile u16*f; int i; if(!ovl[y]||y<112-rev||y>112+rev) return; p=(const u32*)(ov+y*160); f=(volatile u16*)(PXL(y)+0x20000); for(i=0;i<40;i++,f+=4){ u32 v=*p++,t; if(!v) continue; t=v>>16; if(t){ f[0]=((t>>4)&0xF00)|((t>>8)&15); f[1]=((t<<4)&0xF00)|(t&15); } v&=0xFFFF; if(v){ f[2]=((v>>4)&0xF00)|((v>>8)&15); f[3]=((v<<4)&0xF00)|(v&15); } } }
/* ---- the same gadgets over a playing movie: 32,768 colours, real see-through ---- */
#define MIX(a,b) ((((a)^(b))&0x7BDE)>>1)+((a)&(b))
static void vletter(const Glyph*g,const u8*d,int x,int y,u16*f,int vw,int vh,int l,int r,u32 c){ int i,j,bpr=(g->w+3)>>2; d+=g->o; x+=g->l; y+=g->t; for(j=0;j<g->h;j++,d+=bpr){ u16*o; if(y+j<0||y+j>=vh-1) continue; o=f+(y+j)*320; for(i=0;i<g->w;i++){ int v=(d[i>>2]>>(6-(i&3)*2))&3,xx=x+i; u32 a; if(!v||xx<l||xx>=r) continue; a=o[xx]; o[xx]=v==3?c:v==2?MIX(MIX(a,c),c):MIX(a,c); } } }
void ui_video(int vw,int vh,int left,int top,const u16*pal){ int k,x,y; u16*f=FB+256; int pass; if(!ui_on) return; for(pass=0;pass<2;pass++) for(k=0;k<NWID;k++){ const Wid*w=&wid[k]; int wy=w->flags&WF_BOTTOM?vh+w->y:w->y-top,wx=w->x,ww=w->w; if(!w->type||(w->type==W_PANEL)==pass) continue; if(vw<320){ if(wx<left+6) { ww-=left+6-wx; wx=left+6; } if(wx+ww>left+vw-6) ww=left+vw-6-wx; }
	if(w->type==W_PANEL){ for(y=0;y<w->h;y++){ int e=y<w->h-1-y?y:w->h-1-y,in=e<6?ins[e]:0,a=wx+in,b=wx+ww-in; u16*o; if(wy+y<0||wy+y>=vh) continue; o=f+(wy+y)*320; if(!e) for(x=a;x<b;x++) o[x]=pal[14]; else { for(x=a;x<b;x++) o[x]=(o[x]>>1&0x3DEF)-((o[x]>>3)&0x0C63); o[a]=o[b-1]=pal[14]; } } }
	else if(w->type==W_PROG){ int e=wx+(ww*w->val>>10); for(y=0;y<w->h;y++){ u16*o; if(wy+y<0||wy+y>=vh) continue; o=f+(wy+y)*320; for(x=wx;x<wx+ww;x++) o[x]=x<e?pal[y<w->h/2?13:12]:pal[1]; } for(y=-1;y<=w->h;y++) if(wy+y>=0&&wy+y<vh){ f[(wy+y)*320+e]=f[(wy+y)*320+e-1]=pal[15]; } }
	else if(w->type==W_TEXT){ const u8*s=(const u8*)w->s; int tw=mq_w[k]; x=wx; if(w->flags&WF_CENTER&&tw<ww) x+=(ww-tw)>>1; else if(w->flags&WF_RIGHT) x+=ww-tw; for(;*s;s++){ const Glyph*g=gof(w->font,*s); vletter(g,FD[w->font],x,wy,f,vw,vh,wx,wx+ww,pal[4+w->col*3]); x+=g->a; } } } }
/* the letter layer already holds a ready-made picture (title lettering) */
void ui_logo(void){ wclear(); mark(0,224); ui_on=1; }
/* panels for scenes drawn straight on the screen */
void fx_post(int y0,int y1,u16*lb){ int y,i; if(!ui_on) return; for(y=y0;y<y1;y++){ if(ui_touch(y)){ const volatile u32*f=(const volatile u32*)PXL(y); u32*l=(u32*)lb; for(i=0;i<80;i++) *l++=*f++; ui_line(y,(u8*)lb); put320(PXL(y),lb); } ui_over(y); } }
/* a still picture as the background */
void pic_part(int y0,int y1,u16*lb){ int x,y; for(y=y0;y<y1;y++){ const u32*s=(const u32*)(BGIMG+y*320); if(ui_on&&ui_touch(y)){ u32*l=(u32*)lb; for(x=0;x<80;x++) *l++=*s++; ui_line(y,(u8*)lb); put320(PXL(y),lb); } else put320(PXL(y),s); if(ui_on) ui_over(y); } }
