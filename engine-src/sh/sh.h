#ifndef SH_H
#define SH_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef signed char s8; typedef short s16; typedef int s32;
#define R8(a) (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define THRU(p) ((void*)((u32)(p)|0x20000000))
#define INTMSK R16(0x20004000)
#define DREQCTL R16(0x20004006)
#define FIFO 0x20004012
#define COMM ((volatile u16*)0x20004020)
#define PWMCTL R16(0x20004030)
#define PWMCYC R16(0x20004032)
#define PWMST R32(0x20004034)
#define PWMMONO R16(0x20004038)
#define DISPMODE R16(0x20004100)
#define FBCTL R16(0x2000410A)
#define PAL ((volatile u16*)0x20004200)
#define FB ((u16*)0x24000000)
#define CCR R8(0xFFFFFE92)
#define PKT(i) ((u8*)(0x0600C000+(i)*0x5000))
#define ARING ((u32*)0x0601A000)
#define ARINGN 4096
#define CB1 ((u32*)0x06016000)
#define CB4 ((u32*)0x06018000)
#define FXCODE 0x06012000        /* menus and visuals: the effects program (fx.c) sits over packet 2 and the code books, reloaded from disc after a movie */
#define REF ((u16*)0x0601E000)   /* 128000 bytes: video picture, or menu data below */
#define BGIMG ((u8*)0x0601E000)  /* 320x224 picture, 71680 bytes */
#define TEX2 ((u8*)0x06026C00)   /* 35840 bytes, free whenever there is no picture */
#define ART ((u8*)0x0602F800)    /* 128x128 cover art, 16384 bytes */
#define TEX ((u8*)0x06033800)    /* 128x128 texture, 16384 bytes */
#define WORK ((u8*)0x06037800)   /* effect tables, 24 KB */
#define STMP ((u32*)0x0603D800)  /* slave: sound being unpacked, 6 KB */
#define WIDE(k) ((u8*)0x0600D000+(k)*800) /* 16x16 letters of a line with Asian text (menus only) */
void set_sr(u32); void copy16(void*,const void*,u32); void put320(void*,const void*);
static inline void purge(void){ CCR=0x11; }
/* commands from the 68000: COMM0 = seq<<8|cmd, COMM2.. = parameters, answered in COMM1 */
enum { M_DATA=1, M_PKT, M_SHOW, M_RESET, M_PAUSE, M_RESUME, M_FX, M_PAL, M_ART, M_FADE, M_OFF, M_VIDEO, M_AUDIO, M_VOL, M_TICK, M_UI, M_UICLR, M_FREEZE };
/* state shared by both processors, always used uncached */
typedef struct { u32 vsync; u32 a_req, a_done, a_pb[4]; u32 a_run, a_reset, a_w, a_r, a_under; u32 job, jobdone, jobarg[6]; s32 cyc, cycadj; u32 vol; u32 frame_r0; } Shared;
extern Shared shared_; 
#define SH ((volatile Shared*)THRU(&shared_))
/* text and gadgets the 68000 puts on screen; the 32X keeps and draws them */
typedef struct { u8 type,font,col,flags; s16 x,y,w,h; s16 val,val2; char s[64]; } Wid;
enum { W_NONE, W_TEXT, W_WIDE, W_PANEL, W_SEL, W_PROG, W_VU, W_ART };
enum { WF_MARQ=1, WF_CENTER=2, WF_RIGHT=4, WF_BOTTOM=8, WF_BLINK=16, WF_NOW=32 };
#define NWID 40
extern Wid wid_in[NWID]; extern volatile u32 wdirty[2]; extern u8 vubuf[32]; extern u8 *ov; extern u32 vtime; extern u8 ui_on; extern u8 ov_on; /* 0 while a movie owns the letter layer's memory */
void ui_clear(void); void ui_logo(void); void ui_update(void); void ui_frame(u32 dv); int ui_line(int y,u8*b); void ui_over(int y); void ui_overinit(void); int ui_touch(int y); void ui_video(int vw,int vh,int l,int top,const u16*pal);
/* effects */
typedef struct { u16 id,speed,p[6]; u8 box[4][4]; } FxParm;
void fx_init(const FxParm*); void fx_frame(u32 t); void fx_part(u32 t,int y0,int y1,u16*lb); void fx_post(int y0,int y1,u16*lb); int fx_two(void);
extern u8 vu[8]; void pic_part(int y0,int y1,u16*lb); extern const s8 sintab[256]; extern u16 fxid; extern u8 dim[256];
#define PXL(y) ((u8*)(FB+256)+(y)*320)
static inline s32 dv(s32 n,s32 d){ R32(0xFFFFFF00)=d; R32(0xFFFFFF04)=n; return R32(0xFFFFFF04); }
#endif
