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
#define ARING ((u32*)0x06016000)
#define ARINGN 4096
#define CB1 ((u32*)0x0601A000)
#define CB4 ((u32*)0x0601C000)
#define REF ((u16*)0x0601E000)   /* 128000 bytes: video picture, or menu data below */
#define BGIMG ((u8*)0x0601E000)  /* 320x224 picture, 71680 bytes */
#define TEX ((u8*)0x0602F800)    /* 128x128 texture, 16384 bytes */
#define ART ((u8*)0x06033800)    /* 128x128 cover art, 16384 bytes */
#define WORK ((u8*)0x06037800)   /* effect tables, 24 KB */
void set_sr(u32); void copy16(void*,const void*,u32);
static inline void purge(void){ CCR=0x11; }
/* commands from the 68000: COMM0 = seq<<8|cmd, COMM2.. = parameters, answered in COMM1 */
enum { M_DATA=1, M_PKT, M_SHOW, M_RESET, M_PAUSE, M_RESUME, M_FX, M_PAL, M_ART, M_FADE, M_OFF, M_VIDEO, M_AUDIO, M_VOL, M_TICK };
/* state shared by both processors, always used uncached */
typedef struct { u32 vsync; u32 a_req, a_done, a_pb[4]; u32 a_run, a_reset, a_w, a_r, a_under; u32 job, jobdone, jobarg[6]; s32 cyc, cycadj; u32 vol; u32 frame_r0; } Shared;
extern Shared shared_; 
#define SH ((volatile Shared*)THRU(&shared_))
/* effects */
typedef struct { u16 id,speed,p[6]; u8 box[4][4]; } FxParm;
void fx_init(const FxParm*); void fx_frame(u32 t); void fx_boxes(int y0,int y1); void fx_part(u32 t,int y0,int y1); 
extern u8 vu[8]; extern const s8 sintab[256]; extern u16 fxid;
#endif
