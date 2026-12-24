/* ---- video disc ---- */
#ifndef MARS
static u8 up_pending;
#define VBLACK() do{ vfill(V_B0,BLANK,1024); vfill(V_B1,BLANK,1024); }while(0)
#define VSTEP 1
#define VOFF()
#else
#define VOFF() mcmd(M_OFF,0,0)
#define VBLACK() VOFF()
#define VSTEP 30
#endif
static u8 up_part,shown_par; static u32 up_frame,cur_frame; static u16 vpal[48]; static u16 v_tw,v_th,osd_t; static u8 v_paused; static const Seg*cs; static u16 cur_disc=1;
static u16 lines_v(void){ return R8(0xC00008); }
#ifdef MARS
#define up_pending (psent!=pshown)
#define UP_CLR mars_reset()
#define VDELAY 330 /* pictures reach the screen about this many samples after the disc clock asks for them */
static u32 pfr[2]; static u16 pq[2];
static void pump(void){
	if(fresh()){ if(DEL->type==3 && DEL->epoch==epoch){ if((u8)(psent-pshown)<2){ u8 b=psent&1; pfr[b]=DEL->frame; mdata(b,0,(const void*)(BANK+0x100),DEL->rsv[0]); mcmd(M_PKT,b,0); pq[b]=mq; psent++; ack(); } } else ack(); }
	if(psent!=pshown){ u8 b=pshown&1; if((s16)(MR(0x2E)-pq[b])>=0 && (s16)((u16)(pfr[b]<<2)-STAT[2])<=0){ mcmd(M_SHOW,0,0); cur_frame=cs->start+pfr[b]; pshown++; } }
	if(!(STAT[3]&(ST_BUFFER|ST_PAUSED|ST_ENDED))&&(STAT[3]&ST_STREAM)&&pshown) tick(STAT[2]>>2,VDELAY); }
static void field(void){ u16 t=vticks; while(vticks==t) pump(); pad(); if(osd_t && !--osd_t) clr(0,18,32,4); }
#else
#define UP_CLR (up_pending=0)
/* one TV field: waits for the letterbox/vblank window (line 192 -> 30), moves tile data there, flips when the audio clock says so */
static void field(void){
	u16 l; while(lines_v()<192); /* line counter only: the VDP's vblank flag also reads 1 whenever the display is off */
	disp(0);
	if(up_pending==2 && (s16)((u16)(up_frame<<2)-STAT[2])<=0){ u16 i; cur_frame=cs->start+up_frame; vreg(4,DEL->parity?V_B1>>13:V_B0>>13); for(i=0;i<48;i++) cram[i]=vpal[i]; VCL=0xC0000000UL; for(i=0;i<48;i++) VD=vpal[i]; UP_CLR; ack(); }
	if(!up_pending && fresh()){
		if(DEL->type==1 && DEL->epoch==epoch){ up_pending=1; up_part=0; up_frame=DEL->frame; copy_long(vpal,(void*)(BANK+0x20),24); } else ack(); }
	if(up_pending==1){
		u16 total=(u16)mul16(v_tw,v_th)<<4, off=up_part?5120:0, n=total-off; u16 d=DEL->parity?0x5000:0;
		if(!up_part){ u16 y,x=(32-v_tw)>>1,nt=(DEL->parity?V_B1:V_B0)+((((28-v_th)>>1)*32+x)<<1); for(y=0;y<v_th;y++) dma_vram(BANK+0x100+((u32)mul16(y,v_tw)<<1),nt+(y<<6),v_tw); }
		if(n>5120)n=5120; dma_vram(BANK+0x800+((u32)off<<1),d+(off<<1),n); up_part++; if(off+n>=total) up_pending=2;
	}
	pad();
	do l=lines_v(); while(l<30||l>=192); disp(1);
	if(osd_t && !--osd_t) clr(0,18,32,4);
}
#endif
static void osd(const char*s,u32 f,u32 total,u16 t){ static char b[72]; char*p=b; const char*q; *p++=' '; clr(0,18,32,4);
	if(tall){ u16 n=lcells(s,36); if(n>28)n=28; ltext(4,19,s,1,n,36); } else { while(*s)*p++=*s++; *p++=' '; }
	for(q=tstr(f2s(f));*q;)*p++=*q++; *p++=' ';*p++='/';*p++=' '; for(q=tstr(f2s(total));*q;)*p++=*q++; *p++=' '; *p=0; text(4,21,b,1,0,28); osd_t=t; }
/* ---- movies that continue on another disc ---- */
static u8 tray(void){ /* the console's BIOS header holds "...-1.10" on front-loading (model 1) units, "-2.00" on lid units: 1 tray, 0 lid, 2 can't tell */
	const volatile u8*p=(const volatile u8*)0x180; u16 i; for(i=0;i<46;i++) if(p[i]=='-'&&p[i+2]=='.') return p[i+1]=='1'?1:p[i+1]=='2'?0:2; return 2; }
static u16 read_id(void){ /* disc number, or 0 when it is not one of ours */ u16 d=0; const u16*p=(const u16*)FILEP; while(!file_ready) vsync(); if(R32(FILEP)==0x53435350UL && R32(FILEP+4)==toc->setid) d=p[4]; file_done(); return d; }
static void line(u16 y,const char*s,u16 st){ clr(0,y,32,1); ctext(y,s,st,32); }
static u16 disc_prompt(u16 want){ /* 1 when the wanted disc is in, 0 to go back to the title */
	static char ins[]="INSERT DISC 00"; u16 i,got,quit; u8 tr=tray(); const char*err="";
	cmd(C_STOP); UP_CLR; if(fresh()) ack(); osd_t=0; for(i=0;i<48;i++) cram[i]=0; fade=0; disp(0); pal_push(); VBLACK(); clr(0,0,32,28); disp(1);
	num(want,2); if(nb[0]=='0'){ ins[12]=nb[1]; ins[13]=0; } else { ins[12]=nb[0]; ins[13]=nb[1]; }
	if(tr) cmd(C_EJECT);
	for(;;){
		panel(3,7,26,3); ctext(8,ins,1,20); line(12,tr==1?"OPENING THE DISC TRAY":tr?"IF THE TRAY STAYS SHUT":"OPEN THE LID AND",0); line(14,tr==1?"SWAP THE DISC":tr?"OPEN THE LID AND SWAP DISCS":"SWAP THE DISC",0);
		line(17,"PRESS A TO KEEP WATCHING",0); line(19,"PRESS B FOR THE TITLE SCREEN",0); line(22,err,0);
		do vsync(); while(!(edge&(P_A|P_B))); quit=edge&P_B;
		line(22,"READING DISC...",0); CMD[1]=toc->span_lba>>16; CMD[2]=(u16)toc->span_lba; cmd(C_DISC); i=STAT[7];
		if(i==1){ got=read_id(); if(got){ cur_disc=got; if(quit||got==want){ clr(0,0,32,28); return !quit; } err="THAT IS A DIFFERENT DISC"; } else err="NOT A DISC FROM THIS SET"; }
		else err=i==2?"NO DISC FOUND":"COULD NOT READ THE DISC";
		if(i==1&&tr) cmd(C_EJECT);
	}
}
#ifdef MARS
static u16 lmod30(u32 v){ return mod16((u32)mod16(v>>16,30)*65536UL+(u16)v,30); }
#endif
static u16 vplay_at(const Item*it,u32 f,u16 paused){ const Seg*s=SEGS+it->seg0; u16 k=it->nseg-1; if(f>=it->nframes) f=it->nframes?it->nframes-1:0;
#ifdef MARS
	f-=lmod30(f);
#endif
	 while(k&&s[k].start>f) k--; s+=k;
	if(s->disc!=cur_disc && !disc_prompt(s->disc)) return 0; cs=s; UP_CLR; sub_play(s->lba,f-s->start,paused); cur_frame=f; v_paused=paused; return 1; }
#define GO(f,p) do{ if(!vplay_at(it,f,p)){ r=0; goto out; } }while(0)
static void vpause(u16 p){ if(p==v_paused) return; v_paused=p; cmd(p?C_PAUSE:C_RESUME);
#ifdef MARS
	mcmd(p?M_PAUSE:M_RESUME,0,0);
#endif
}
static s16 chap_at(const Item*it,u32 f){ s16 i,r=-1; for(i=0;i<(s16)it->count;i++) if(CHAPS[it->first+i].frame<=f) r=i; return r; }
/* help overlay: returns 1 to quit to title */
static u16 help(void){
	static const char*const L[10]={"UP      FAST FORWARD","DOWN    REWIND","LEFT    PREVIOUS","RIGHT   NEXT","A       PLAY / PAUSE","B       STOP","C       CHAPTER MENU","START   CLOSE HELP"};
	u16 i,q=0,r=0; clr(0,18,32,4); panel(3,5,26,18); text(12,6,"CONTROLS",1,0,20); for(i=0;i<8;i++) text(5,8+i,L[i],1,0,24);
	for(;;){ text(7,18,q?"  RESUME          ":"\x7f RESUME          ",q?1:2,18,18); text(7,20,q?"\x7f QUIT TO TITLE   ":"  QUIT TO TITLE   ",q?2:1,18,18);
		field(); if(edge&P_S) break; if(edge&(P_U|P_D)) q^=1; if(edge&P_A){ r=q; break; } if(edge&P_B) break; }
	clr(0,4,32,20); return r;
}
static s16 chapters(const Item*it){
	s16 n=it->count,sel=chap_at(it,cur_frame),top=0,i,r=-1,pg=tall?6:12; u16 th=TH; if(sel<0)sel=0; mq_p=0; panel(2,5,28,18); text(12,6,"CHAPTERS",1,0,20);
	if(!n){ text(8,12,"NO CHAPTERS SET",1,0,20); do field(); while(!(edge&(P_A|P_B|P_C|P_S))); clr(0,4,32,20); return -1; }
	for(;;){ if(sel<top)top=sel; if(sel>=top+pg)top=sel-pg+1;
		for(i=0;i<pg;i++){ u16 y=8+i*th; if(top+i<n){ const Chapter*c=&CHAPS[it->first+top+i]; u16 st=(top+i==sel)?2:1; if(tall) text(3,y,"",st,26,0); text(3,y+th-1,num(top+i+1,2),st,3,2); ltext(6,y,c->name,st,16,36); text(22,y+th-1,tstr(f2s(c->frame)),st,7,7); } else { text(3,y,"",1,26,0); if(tall) text(3,y+1,"",1,26,0); } if(i==(pg>>1)) field(); }
		text(26,21,top+pg<n?"MORE":"",1,4,4);
		do{ field(); marquee(6,8+(sel-top)*th,CHAPS[it->first+sel].name,16,36); }while(!rep); 
		if(rep&P_U){ if(--sel<0)sel=n-1; } if(rep&P_D){ if(++sel>=n)sel=0; } if(rep&P_L){ sel-=pg; if(sel<0)sel=0; } if(rep&P_R){ sel+=pg; if(sel>=n)sel=n-1; }
		if(edge&P_A){ r=sel; break; } if(edge&(P_B|P_C|P_S)) break; }
	clr(0,4,32,20); return r;
}
/* returns: 0 back to title, 1 finished, 2 next video, 3 previous video */
static u16 video_play(u16 idx,u16 nitems){
	const Item*it=&ITEMS[idx]; u16 r=0,i,stopped=0; u32 total=it->nframes; s16 c;
	
#ifdef MARS
	mode(1); xo=4;
#else
	mode(0);
#endif
	for(i=0;i<48;i++) cram[i]=0; uipal(); fade=0; pal_push();
#ifdef MARS
	disp(1);
#endif
	v_tw=it->tw; v_th=it->th; osd_t=0; UP_CLR; edge=0;
	GO(0,0); osd(it->count?CHAPS[it->first].name:"PLAY",0,total,150);
	for(;;){
		field();
		if(!stopped && (STAT[3]&ST_ENDED) && !up_pending){ if(cs->start+cs->n>=total){ r=1; break; } GO(cs->start+cs->n,0); osd("PLAY",cur_frame,total,120); continue; }
		if(edge&P_S){ u16 was=v_paused; vpause(1); if(help()){ r=0; break; } if(!was&&!stopped) vpause(0); continue; }
		if(edge&P_A){ if(stopped){ stopped=0; clr(0,4,32,20); GO(0,0); osd("PLAY",0,total,120); } else { vpause(!v_paused); osd(v_paused?"PAUSE":"PLAY",cur_frame,total,v_paused?0:120); } }
		if((edge&P_B)&&!stopped){ stopped=1; cmd(C_STOP); UP_CLR; if(fresh())ack(); v_paused=1; clr(0,18,32,4); disp(0); VOFF(); for(i=0;i<48;i++)cram[i]=0; pal_push(); VBLACK(); cur_frame=0; text(13,13," STOP ",1,0,6); text(8,16,"A  PLAY FROM START",0,0,20); disp(1); }
		if(edge&P_C){ u16 was=v_paused; if(!stopped) vpause(1); c=chapters(it); if(c>=0){ stopped=0; clr(0,4,32,20); GO(CHAPS[it->first+c].frame,0); osd(CHAPS[it->first+c].name,cur_frame,total,120); } else if(stopped){ text(13,13," STOP ",1,0,6); text(8,16,"A  PLAY FROM START",0,0,20);} else if(!was) vpause(0); }
		if(stopped) continue;
		if(edge&P_R){ c=chap_at(it,cur_frame)+1; if(c<(s16)it->count){ GO(CHAPS[it->first+c].frame,0); osd(CHAPS[it->first+c].name,cur_frame,total,120); } else if(idx+1<nitems){ r=2; break; } else osd("LAST",cur_frame,total,90); }
		if(edge&P_L){ c=chap_at(it,cur_frame); if(c>=0 && cur_frame-CHAPS[it->first+c].frame<45) c--; if(c<0 && cur_frame<45 && idx){ r=3; break; } { u32 f=c<0?0:CHAPS[it->first+c].frame; GO(f,0); osd(c<0?"START":CHAPS[it->first+c].name,f,total,120); } }
		if(held&(P_U|P_D)){ /* picture search: hop through the disc showing stills until released */
			u32 f=cur_frame; u16 step=60,k=0; u8 dir=held&P_U; 
			while(held&(P_U|P_D)){ u16 t; u32 lo=cs->start,hi=lo+cs->n; if(dir){ f+=step; if(f+8>=hi) f=cs->n>8?hi-8:lo; } else f=f>lo+step?f-step:lo; /* stay on this disc */ GO(f,1); f=cur_frame; field(); osd(dir?"\x7f\x7f FF":"<< REW",f,total,0);
				t=vticks; while((held&(P_U|P_D)) && (u16)(vticks-t)<90 && cur_frame==f && !(up_pending==0 && STAT[1]!=0 && !fresh() && (u16)(vticks-t)>40)) field(); if(++k==4)step=150; if(k==10)step=300; }
			GO(f,0); osd("PLAY",f,total,120); }
	}
out:	cmd(C_STOP); UP_CLR; if(fresh())ack(); 
#ifdef MARS
	VOFF(); msync_(); xo=0; mvid=0; mcmd(M_FADE,0,1);
#endif
	fade=14; disp(0); mode(1); return r;
}
static void blink(u16 y,const char*s,u16 t){ if(t&32) clr(0,y,40,1); else ctext(y,s,0,40); }
static void bgm(void){ if((toc->flags&F_BGM)&&!music_on) music_play(toc->bgm_lba,0); }
static s16 vid_menu(void){
	s16 sel=0,top=0,i,n=toc->nitems; static s16 keep; const u16*L=toc->lay; u16 h=ROWS(L[L_LSTH]),th=TH; sel=keep; mq_p=0;
	show_scr(toc->menu_lba,toc->menu_n,1); uipal(); disp(1); show_art(ITEMS[sel].art_lba,ITEMS[sel].art_n,L[L_ARTX],L[L_ARTY]);
	lctext(1,toc->title,0,40); fade_to(0);
	for(;;){ if(sel<top)top=sel; if(sel>=top+(s16)h)top=sel-h+1;
		for(i=0;i<(s16)h;i++) if(top+i<n) ltext(L[L_LSTX],L[L_LSTY]+i*th,ITEMS[top+i].name,top+i==sel?2:0,L[L_LSTW],48);
		text(L[L_INFX],L[L_INFY],tstr(f2s(ITEMS[sel].nframes)),0,8,8); ctext(26,"A PLAY   B BACK",0,40);
		do{ vsync(); marquee(L[L_LSTX],L[L_LSTY]+(sel-top)*th,ITEMS[sel].name,L[L_LSTW],48); }while(!rep);
		i=sel; if(rep&(P_U|P_L)) if(--sel<0)sel=n-1; if(rep&(P_D|P_R)) if(++sel>=n)sel=0;
		if(edge&(P_A|P_S)){ keep=sel; fade_to(14); return sel; } if(edge&P_B){ keep=sel; fade_to(14); return -1; }
		if(i!=sel) show_art(ITEMS[sel].art_lba,ITEMS[sel].art_n,L[L_ARTX],L[L_ARTY]); }
}
static void video_main(void){
	if(toc->ndiscs>1){ sub_load(toc->span_lba,1); cur_disc=read_id(); if(!cur_disc) cur_disc=1; }
	for(;;){
		s16 v=0; u16 r; bgm(); show_scr(toc->title_lba,toc->title_n,1); uipal(); disp(1); fade_to(0);
		do{ vsync(); blink(toc->lay[L_TIMY],toc->flags&F_MULTI?"PRESS START":"PRESS START TO PLAY MOVIE",vticks); if(!meta_now) break; } while(!(edge&P_S));
		fade_to(14); clr(0,0,40,28);
		do{ if(toc->flags&F_MULTI){ bgm(); v=vid_menu(); if(v<0) break; } 
			for(;;){ music_stop(); if(file_ready)file_done(); if(fresh())ack(); r=video_play(v,toc->nitems); if(r==2)v++; else if(r==3)v--; else break; }
		}while(toc->flags&F_MULTI);
		clr(0,0,40,28);
	}
}
