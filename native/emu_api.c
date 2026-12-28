/* Thin wrapper around ClownMDEmu-core (AGPLv3) used for the disc preview and tests. */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "clownmdemu.h"
#include "mars.h"
#define EXPORT __attribute__((visibility("default")))
static ClownMDEmu emu; static ClownMDEmu_InitialConfiguration cfg; static ClownMDEmu_Callbacks cb;
static unsigned char *disc; static unsigned disc_len; static unsigned cur_sector; static int sector_size, sector_off;
unsigned char fb[320*240*4]; int fb_w=320, fb_h=224; static unsigned pal[256]; static unsigned pad;
static short fmb[4096*2], psgb[8192], pcmb[4096*2], cddab[2048*2]; static size_t fmn, psgn, pcmn, cddan;
short audio_out[2048*2]; int audio_n; int mute_mask;
#ifdef __wasm__
__attribute__((import_module("env"),import_name("js_read"))) void js_read(unsigned lba, unsigned char *dst);
__attribute__((import_module("env"),import_name("js_track"))) int js_track(int track,int mode); /* mode 0 play on, 1 once, 2 repeat */
__attribute__((import_module("env"),import_name("js_cdda"))) int js_cdda(short *dst,int n);
#endif
void (*sector_hook)(unsigned lba, unsigned char *dst);
static void colour(void*u,cc_u16f i,cc_u16f c){ unsigned r=(c&15)*17,g=((c>>4)&15)*17,b=((c>>8)&15)*17; pal[i&255]=r|g<<8|b<<16|0xff000000u; }
static void line(void*u,cc_u16f y,const cc_u8l*p,cc_u16f l,cc_u16f r,cc_u16f w,cc_u16f h){ unsigned *d; cc_u16f x; if(y>=240||w>320)return; fb_w=w; fb_h=h; d=(unsigned*)fb+y*320; for(x=0;x<w;x++) d[x]=(x>=l&&x<r)?pal[p[x]]:0xff000000u; if(mars_on) mars_line(y,d,p,w); }
static cc_bool input(void*u,cc_u8f pl,ClownMDEmu_Button b){ return pl==0 && ((pad>>b)&1); }
static void fm(void*u,ClownMDEmu*e,size_t n,void(*g)(ClownMDEmu*,cc_s16l*,size_t)){ if(fmn+n>4096)n=4096-fmn; g(e,fmb+fmn*2,n); fmn+=n; }
static void psg(void*u,ClownMDEmu*e,size_t n,void(*g)(ClownMDEmu*,cc_s16l*,size_t)){ if(psgn+n>8192)n=8192-psgn; g(e,psgb+psgn,n); psgn+=n; }
static void pcm(void*u,ClownMDEmu*e,size_t n,void(*g)(ClownMDEmu*,cc_s16l*,size_t)){ if(pcmn+n>4096)n=4096-pcmn; g(e,pcmb+pcmn*2,n); pcmn+=n; }
static void cdda(void*u,ClownMDEmu*e,size_t n,void(*g)(ClownMDEmu*,cc_s16l*,size_t)){ if(cddan+n>2048)n=2048-cddan; if(!n)return; memset(cddab+cddan*2,0,n*4); g(e,cddab+cddan*2,n); cddan+=n; }
static void seeked(void*u,cc_u32f s){ cur_sector=s; }
static void secread(void*u,cc_u16l*b){ unsigned char t[2048]; int i; unsigned long o=(unsigned long)cur_sector*sector_size+sector_off; memset(t,0,2048);
  
#ifdef __wasm__
  js_read(cur_sector,t); (void)o;
#else
  if(sector_hook) sector_hook(cur_sector,t); else if(o+2048<=disc_len) memcpy(t,disc+o,2048);
#endif
  cur_sector++; for(i=0;i<1024;i++) b[i]=t[i*2]<<8|t[i*2+1]; }
#ifdef __wasm__
static cc_bool trk(void*u,cc_u16f t,ClownMDEmu_CDDAMode m){return js_track(t,(int)m)?cc_true:cc_false;}
static size_t aud(void*u,cc_s16l*b,size_t n){ int k=js_cdda(b,(int)n); return k<0?0:k; }
#else
static cc_bool trk(void*u,cc_u16f t,ClownMDEmu_CDDAMode m){return cc_false;}
static size_t aud(void*u,cc_s16l*b,size_t n){ return 0; }
#endif
static cc_bool no1(void*u,const char*f){return cc_false;} static cc_s16f no2(void*u){return -1;} static void no3(void*u,cc_u8f b){} static void no4(void*u){} static cc_bool no5(void*u,const char*f,size_t*s){return cc_false;}
EXPORT unsigned char* emu_alloc(unsigned n){ free(disc); disc=malloc(n); disc_len=n; return disc; }
EXPORT unsigned char* emu_fb(void){return fb;} EXPORT int emu_w(void){return fb_w;} EXPORT int emu_h(void){return fb_h;}
EXPORT short* emu_audio(void){return audio_out;} EXPORT int emu_audio_n(void){return audio_n;} EXPORT void emu_mute(int m){mute_mask=m;}
static int want_mars; EXPORT void emu_mars(int on){ want_mars=on; }
EXPORT void emu_boot(int pal_tv,int japan){
  static const unsigned char sync[12]={0,255,255,255,255,255,255,255,255,255,255,0}; static int once;
  memset(&cfg,0,sizeof cfg); cfg.general.region=japan?CLOWNMDEMU_REGION_DOMESTIC:CLOWNMDEMU_REGION_OVERSEAS; cfg.general.tv_standard=pal_tv?CLOWNMDEMU_TV_STANDARD_PAL:CLOWNMDEMU_TV_STANDARD_NTSC; cfg.general.cd_add_on_enabled=cc_true;
  sector_size=2048; sector_off=0; if(disc&&disc_len>16&&!memcmp(disc,sync,12)){sector_size=2352;sector_off=16;}
  memset(&cb,0,sizeof cb); cb.colour_updated=colour; cb.scanline_rendered=line; cb.input_requested=input; cb.fm_audio_to_be_generated=fm; cb.psg_audio_to_be_generated=psg; cb.pcm_audio_to_be_generated=pcm; cb.cdda_audio_to_be_generated=cdda;
  cb.cd_seeked=seeked; cb.cd_sector_read=secread; cb.cd_track_seeked=trk; cb.cd_audio_read=(void*)aud; cb.save_file_opened_for_reading=no1; cb.save_file_read=no2; cb.save_file_opened_for_writing=no1; cb.save_file_written=no3; cb.save_file_closed=no4; cb.save_file_removed=no1; cb.save_file_size_obtained=no5;
  if(!once){ClownMDEmu_Constant_Initialise();once=1;} ClownMDEmu_Initialise(&emu,&cfg,&cb); ClownMDEmu_SetCartridge(&emu,NULL,0); ClownMDEmu_HardReset(&emu,cc_false,cc_true); mars_reset(want_mars); }
static int avg(short*b,size_t n,int ch,int c,int i,int out){ size_t a=(size_t)i*n/out,e=(size_t)(i+1)*n/out; long s=0; size_t k; if(!n)return 0; if(e<=a)e=a+1; if(e>n){e=n;a=n-1;} for(k=a;k<e;k++)s+=b[k*ch+c]; return s/(long)(e-a); }
EXPORT void emu_frame(unsigned buttons){ int i,c; pad=buttons; fmn=psgn=pcmn=cddan=0; mars_pcmn=0; memset(fmb,0,sizeof fmb);memset(psgb,0,sizeof psgb);memset(pcmb,0,sizeof pcmb);
  ClownMDEmu_Iterate(&emu); audio_n=cfg.general.tv_standard==CLOWNMDEMU_TV_STANDARD_PAL?882:735;
  for(i=0;i<audio_n;i++)for(c=0;c<2;c++){ int v=0; if(!(mute_mask&1))v+=avg(fmb,fmn,2,c,i,audio_n); if(!(mute_mask&2))v+=avg(psgb,psgn,1,0,i,audio_n)/8; if(!(mute_mask&4))v+=avg(pcmb,pcmn,2,c,i,audio_n)/4; if(mars_on&&!(mute_mask&8)) v+=avg(mars_pcm,mars_pcmn,2,c,i,audio_n)/2; v=v*3/2; if(cddan&&!(mute_mask&16)) v+=avg(cddab,cddan,2,c,i,audio_n); if(v>32767)v=32767;if(v<-32768)v=-32768; audio_out[i*2+c]=v; } }
EXPORT ClownMDEmu* emu_state(void){return &emu;}
EXPORT unsigned emu_status(int i){ return emu.state.mega_cd.communication.status[i&7]; }
/* previews of 32X screens without a disc */
void mars_host_start(const unsigned char*,int); int mars_host_cmd(unsigned,unsigned,unsigned); void mars_host_data(unsigned,unsigned,const unsigned char*,unsigned); void mars_host_field(unsigned*,const unsigned char*);
static unsigned char xfer[262144]; EXPORT unsigned char* m32_buf(void){ return xfer; }
EXPORT void m32_start(int n){ mars_host_start(xfer,n); } EXPORT int m32_cmd(int c,int a,int b){ return mars_host_cmd(c,a,b); } int mars_host_idle(void); EXPORT int m32_idle(void){ return mars_host_idle(); }
EXPORT void m32_data(int what,int off,int at,int words){ mars_host_data(what,off,xfer+at,words); } EXPORT void m32_field(int draw,int vu){ mars_host_field(draw?(unsigned*)fb:0,vu>=0?xfer+vu:0); fb_w=320; fb_h=224; }
