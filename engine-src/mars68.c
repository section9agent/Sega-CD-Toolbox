/* 32X link: start-up, commands and data transfers from the 68000 side. */
#define MR(o) R16(0xA15100UL+(o))
enum { M_DATA=1, M_PKT, M_SHOW, M_RESET, M_PAUSE, M_RESUME, M_FX, M_PAL, M_ART, M_FADE, M_OFF, M_VIDEO, M_AUDIO, M_VOL, M_TICK, M_UI, M_UICLR, M_FREEZE };
static u8 mseq; static u16 mq; static u8 mvid,mup; static u16 mtickf; static u8 mfirst, psent, pshown;
static void mcmd(u16 c,u16 a,u16 b){ u16 v,n; if(!++mseq) mseq=1; v=((u16)mseq<<8)|c; MR(0x24)=a; MR(0x26)=b; MR(0x20)=v; if(c==M_PKT||c>=M_FX&&c<=M_OFF||c>=M_UICLR) mq++;
	for(;;){ MR(2)=1; for(n=0;n<4000;n++) if(MR(0x22)==v) return; } }
static void msync_(void){ while(MR(0x2E)!=mq); }
/* what: 0/1 packet buffers, 2 picture, 3 texture, 4 cover art, 6 picture + 64 KB, 7 palette and parameters */
static void mdata(u16 what,u32 off,const void*src,u16 words){ const u16*s=src; volatile u16*f=(volatile u16*)0xA15112UL; u16 g; words=(words+3)&~3; if(!words) return; mcmd(M_DATA,(what<<12)|(u16)(off>>4),words); MR(0x10)=words; R8(0xA15107)=4; g=(words>>2)-1;
	__asm__ volatile("1: .rept 4\n2: tst.b (%3)\n\tbmi.s 2b\n\tmove.w (%0)+,(%1)\n\t.endr\n\tdbra %2,1b":"+a"(s),"+a"(f),"+d"(g):"a"(0xA15107UL):"memory","cc");
	{ u16 n=0; while((R8(0xA15107)&4)&&++n<60000); } }
static u8 mabuf, msnd;
static void mars_audio(u16 words){ mabuf^=1; mdata(mabuf,0,(const void*)(BANK+0x2000),words); mcmd(M_AUDIO,mabuf,0); msnd=1; }
static void mars_reset(void){ if(!xo) msync_(); mcmd(M_RESET,0,0); mtickf=0xFFFF; mfirst=1; msnd=0; psent=pshown=0; MR(0x28)=MR(0x2A)=MR(0x2C)=0; }
static void mars_pause(u16 r){ mcmd(r?M_RESUME:M_PAUSE,0,0); }
/* once a field: levels for the visuals, and the time for 32X sound */
static u16 mtick0;
static void tick(u16 f,u16 delay){ if(f==mtickf&&!mfirst) return; if(mfirst) mtick0=f; mtickf=f; mcmd(M_TICK,(delay<<1)|mfirst,f-mtick0); mfirst=0; }
static u16 fxlba,fxn; static u8 fxgone; /* the effects program; movies use its memory */
static void vu_send(void);
static void mars_tick(void){ const volatile u8*m=meta_now; u8 a,b; if(!music_on||mpaused){ MR(0x28)=MR(0x2A)=MR(0x2C)=0; return; }
	#define MX(i,j) (m[i]>m[j]?m[i]:m[j])
	MR(0x28)=((u16)m[10]<<8)|m[9]; a=MX(0,1); b=MX(2,3); MR(0x2A)=((u16)a<<8)|b; a=MX(4,5); b=MX(6,7); MR(0x2C)=((u16)a<<8)|b; vu_send();
	if(msnd&&started) tick((u16)mframe,0); }
static void mars_show(void){ if(mup&&!mvid){ mvid=1; mcmd(M_FADE,32,0); } }
static void wait_ticks(u16 n){ u16 t=vticks; while((u16)(vticks-t)<n); }
static void mars_boot(void){ u32 lba=toc->rsv1; u16 n=toc->rsv0,i,x; fxlba=toc->rsv1+toc->rsv0; fxn=toc->rsv2-toc->rsv0; fxgone=1; volatile u16*f=(volatile u16*)0x840000UL; const u16*s;
	if(R32(0xA130EC)!=0x4D415253UL){ fade=0; uipal(); for(i=0;i<48;i++) cram[i]=0; pal_push(); disp(1); ctext(9,"THIS DISC NEEDS A SEGA 32X",0,40); ctext(13,"ADD THE 32X TO YOUR CONSOLE",0,40); ctext(14,"AND SWITCH IT ON AGAIN",0,40); for(;;) vsync(); }
	load_wait(lba,n); R8(0xA15101)=1; wait_ticks(3); R8(0xA15100)=0; wait_ticks(1); MR(0x80)=0; for(i=0;i<8;i++) MR(0x20+i*2)=0;
	/* the file starts with the 56-byte header that the 32X boot ROM looks for in the picture memory */
	s=(const u16*)FILEP; for(x=0;x<(u16)(n<<10);x++) f[x]=s[x];
	file_done(); R8(0xA15101)=3; wait_ticks(4); MR(0x22)=0x445F; MR(0x20)=0x5F43;
	for(i=vticks;;){ if(MR(0x20)==0x4D5F&&MR(0x22)==0x4F4B&&MR(0x24)==0x535F&&MR(0x26)==0x4F4B) break; if((u16)(vticks-i)>240){ MR(0x22)=0x445F; MR(0x20)=0x5F43; i=vticks; } }
	wait_ticks(2); MR(0x22)=0; MR(0x20)=0; while(MR(0x22)!=1); mq=0; mup=1; }
/* sends a picture file ("SC32"): 2 KB header, texture, picture */
static void mars_fx(void){ u16 k=fxn; const u8*p=(const u8*)FILEP; if(!fxgone) return; load_wait(fxlba,k); mcmd(M_OFF,0,0); msync_(); mdata(11,0,p,(u16)((k>8?8:k)<<10)); if(k>8) mdata(11,16384,p+16384,(u16)((k-8)<<10)); file_done(); fxgone=0; }
static u8 vu_on;
static void mars_scr(u32 lba,u16 n){ u16 k,fl,first=1; u16 sp=1; static u16 h[16]; static u8 pic,logo; u32 to=0; u16 texleft=0; mars_fx();
	while(n){ const u8*p=(const u8*)FILEP; u32 left; k=n>16?16:n; load_wait(lba,k); left=(u32)k<<11; lba+=k; n-=k;
		if(first){ first=0; vu_on=0; fade_to(14); disp(0); mcmd(M_OFF,0,0); msync_(); cells_reset(0); for(fl=0;fl<8;fl++){ h[fl]=((const u16*)p)[2+fl]; h[8+fl]=((const u16*)p)[12+fl]; } sp=h[1]; fl=((const u16*)p)[10]; if(fl&2) texleft=16384; pic=fl&1; logo=fl&4; if(logo) sp|=0x8000; copy_long(parm,p+576,8); mdata(7,0,p+64,256); mcmd(M_PAL,0,256); mdata(7,512,h,16); p+=2048; left-=2048; }
		if(texleft&&left){ u16 c=left>texleft?texleft:(u16)left; mdata(3,16384-texleft,p,c>>1); texleft-=c; p+=c; left-=c; }
		while((pic||logo)&&left){ u32 c=left; if(to<65536&&to+c>65536) c=65536-to; if(to+c>71680) c=71680-to; if(!c) break; mdata(to>=65536?6:2,to>=65536?to-65536:to,p,(u16)(c>>1)); to+=c; p+=c; left-=c; }
		file_done(); }
	mcmd(M_FX,sp,1); msync_(); }
static void mars_art(u32 lba,u16 n,u16 x,u16 y){ if(!lba) return; load_wait(lba,n); mcmd(M_ART,0,0); msync_(); mdata(4,0,(const void*)(FILEP+2048),8192); mdata(7,0,(const void*)(FILEP+8),96); mcmd(M_PAL,160,96); file_done(); mcmd(M_ART,((x>>1)<<8)|y,128); }
