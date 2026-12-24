/* ---- video disc ---- */
static u8 up_pending,up_part,shown_par; static u32 up_frame,cur_frame; static u16 vpal[48]; static u16 v_tw,v_th,osd_t; static u8 v_paused;
static u16 lines_v(void){ return R8(0xC00008); }
/* one TV field: waits for the letterbox/vblank window (line 192 -> 30), moves tile data there, flips when the audio clock says so */
static void field(void){
	u16 t; while(!(VC&8)&&lines_v()<192);
	disp(0);
	if(up_pending==2 && (s16)((u16)(up_frame<<2)-STAT[2])<=0){ u16 i; cur_frame=up_frame; vreg(4,DEL->parity?V_B1>>13:V_B0>>13); for(i=0;i<48;i++) cram[i]=vpal[i]; VCL=0xC0000000UL; for(i=0;i<48;i++) VD=vpal[i]; up_pending=0; ack(); }
	if(!up_pending && fresh()){
		if(DEL->type==1 && DEL->epoch==epoch){ up_pending=1; up_part=0; up_frame=DEL->frame; copy_long(vpal,(void*)(BANK+0x20),24); } else ack(); }
	if(up_pending==1){
		u16 total=(u16)mul16(v_tw,v_th)<<4, off=up_part?5120:0, n=total-off; u16 d=DEL->parity?0x5000:0;
		if(!up_part){ u16 y,x=(32-v_tw)>>1,nt=(DEL->parity?V_B1:V_B0)+((((28-v_th)>>1)*32+x)<<1); for(y=0;y<v_th;y++) dma_vram(BANK+0x100+((u32)mul16(y,v_tw)<<1),nt+(y<<6),v_tw); }
		if(n>5120)n=5120; dma_vram(BANK+0x800+((u32)off<<1),d+(off<<1),n); up_part++; if(off+n>=total) up_pending=2;
	}
	pad();
	t=vticks; while(!(VC&8) && lines_v()>=192 && vticks==t); while(VC&8); while(lines_v()<30); disp(1);
	if(osd_t && !--osd_t) clr(0,20,32,2);
}
static void osd(const char*s,u32 f,u32 total,u16 t){ static char b[64]; char*p=b; const char*q; *p++=' '; while(*s)*p++=*s++; *p++=' '; for(q=tstr(f2s(f));*q;)*p++=*q++; *p++=' ';*p++='/';*p++=' '; for(q=tstr(f2s(total));*q;)*p++=*q++; *p++=' '; *p=0; clr(0,21,32,1); text(4,21,b,1,0,28); osd_t=t; }
static void vplay_at(const Item*it,u32 f,u16 paused){ if(f>=it->nframes) f=it->nframes?it->nframes-1:0; up_pending=0; sub_play(it->lba,f,paused); cur_frame=f; v_paused=paused; }
static void vpause(u16 p){ if(p==v_paused) return; v_paused=p; cmd(p?C_PAUSE:C_RESUME); }
static s16 chap_at(const Item*it,u32 f){ s16 i,r=-1; for(i=0;i<(s16)it->count;i++) if(CHAPS[it->first+i].frame<=f) r=i; return r; }
/* help overlay: returns 1 to quit to title */
static u16 help(void){
	static const char*const L[10]={"UP      FAST FORWARD","DOWN    REWIND","LEFT    PREVIOUS","RIGHT   NEXT","A       PLAY / PAUSE","B       STOP","C       CHAPTER MENU","START   CLOSE HELP"};
	u16 i,q=0,r=0; clr(0,20,32,2); panel(3,5,26,18); text(12,6,"CONTROLS",1,0,20); for(i=0;i<8;i++) text(5,8+i,L[i],1,0,24);
	for(;;){ text(7,18,q?"  RESUME          ":"\x7f RESUME          ",q?1:2,18,18); text(7,20,q?"\x7f QUIT TO TITLE   ":"  QUIT TO TITLE   ",q?2:1,18,18);
		field(); if(edge&P_S) break; if(edge&(P_U|P_D)) q^=1; if(edge&P_A){ r=q; break; } if(edge&P_B) break; }
	clr(0,4,32,20); return r;
}
static s16 chapters(const Item*it){
	s16 n=it->count,sel=chap_at(it,cur_frame),top=0,i,r=-1; if(sel<0)sel=0; panel(2,5,28,18); text(12,6,"CHAPTERS",1,0,20);
	if(!n){ text(8,12,"NO CHAPTERS SET",1,0,20); do field(); while(!(edge&(P_A|P_B|P_C|P_S))); clr(0,4,32,20); return -1; }
	for(;;){ if(sel<top)top=sel; if(sel>=top+12)top=sel-11;
		for(i=0;i<12;i++){ if(top+i<n){ const Chapter*c=&CHAPS[it->first+top+i]; u16 st=(top+i==sel)?2:1; text(3,8+i,num(top+i+1,2),st,3,2); text(6,8+i,c->name,st,16,16); text(22,8+i,tstr(f2s(c->frame)),st,7,7); } else text(3,8+i,"",1,26,0); if(i==5) field(); }
		text(26,21,top+12<n?"MORE":"",1,4,4);
		do field(); while(!rep); 
		if(rep&P_U){ if(--sel<0)sel=n-1; } if(rep&P_D){ if(++sel>=n)sel=0; } if(rep&P_L){ sel-=12; if(sel<0)sel=0; } if(rep&P_R){ sel+=12; if(sel>=n)sel=n-1; }
		if(edge&P_A){ r=sel; break; } if(edge&(P_B|P_C|P_S)) break; }
	clr(0,4,32,20); return r;
}
/* returns: 0 back to title, 1 finished, 2 next video, 3 previous video */
static u16 video_play(u16 idx,u16 nitems){
	const Item*it=&ITEMS[idx]; u16 r=0,i,stopped=0; u32 total=it->nframes; s16 c;
	mode(0); for(i=0;i<48;i++) cram[i]=0; uipal(); fade=0; pal_push(); v_tw=it->tw; v_th=it->th; osd_t=0; up_pending=0; edge=0;
	vplay_at(it,0,0); osd(it->count?CHAPS[it->first].name:"PLAY",0,total,150);
	for(;;){
		field();
		if(!stopped && (STAT[3]&ST_ENDED) && !up_pending){ r=1; break; }
		if(edge&P_S){ u16 was=v_paused; vpause(1); if(help()){ r=0; break; } if(!was&&!stopped) vpause(0); continue; }
		if(edge&P_A){ if(stopped){ stopped=0; clr(0,4,32,20); vplay_at(it,0,0); osd("PLAY",0,total,120); } else { vpause(!v_paused); osd(v_paused?"PAUSE":"PLAY",cur_frame,total,v_paused?0:120); } }
		if((edge&P_B)&&!stopped){ stopped=1; cmd(C_STOP); up_pending=0; if(fresh())ack(); v_paused=1; clr(0,20,32,2); disp(0); for(i=0;i<48;i++)cram[i]=0; pal_push(); vfill(V_B0,BLANK,1024); vfill(V_B1,BLANK,1024); cur_frame=0; text(13,13," STOP ",1,0,6); text(8,16,"A  PLAY FROM START",0,0,20); }
		if(edge&P_C){ u16 was=v_paused; if(!stopped) vpause(1); c=chapters(it); if(c>=0){ stopped=0; clr(0,4,32,20); vplay_at(it,CHAPS[it->first+c].frame,0); osd(CHAPS[it->first+c].name,cur_frame,total,120); } else if(stopped){ text(13,13," STOP ",1,0,6); text(8,16,"A  PLAY FROM START",0,0,20);} else if(!was) vpause(0); }
		if(stopped) continue;
		if(edge&P_R){ c=chap_at(it,cur_frame)+1; if(c<(s16)it->count){ vplay_at(it,CHAPS[it->first+c].frame,0); osd(CHAPS[it->first+c].name,cur_frame,total,120); } else if(idx+1<nitems){ r=2; break; } else osd("LAST",cur_frame,total,90); }
		if(edge&P_L){ c=chap_at(it,cur_frame); if(c>=0 && cur_frame-CHAPS[it->first+c].frame<45) c--; if(c<0 && cur_frame<45 && idx){ r=3; break; } { u32 f=c<0?0:CHAPS[it->first+c].frame; vplay_at(it,f,0); osd(c<0?"START":CHAPS[it->first+c].name,f,total,120); } }
		if(held&(P_U|P_D)){ /* picture search: hop through the disc showing stills until released */
			u32 f=cur_frame; u16 step=60,k=0; u8 dir=held&P_U; 
			while(held&(P_U|P_D)){ u16 t; if(dir){ f+=step; if(f+8>=total) f=total>8?total-8:0; } else f=f>step?f-step:0; vplay_at(it,f,1); osd(dir?"\x7f\x7f FF":"<< REW",f,total,0);
				t=vticks; while((held&(P_U|P_D)) && (u16)(vticks-t)<90 && cur_frame==f && !(up_pending==0 && STAT[1]!=0 && !fresh() && (u16)(vticks-t)>40)) field(); if(++k==4)step=150; if(k==10)step=300; }
			vplay_at(it,f,0); osd("PLAY",f,total,120); }
	}
	cmd(C_STOP); up_pending=0; if(fresh())ack(); fade=14; disp(0); mode(1); return r;
}
static void blink(u16 y,const char*s,u16 t){ if(t&32) clr(0,y,40,1); else ctext(y,s,0,40); }
static void bgm(void){ if((toc->flags&F_BGM)&&!music_on) music_play(toc->bgm_lba,0); }
static s16 vid_menu(void){
	s16 sel=0,top=0,i,n=toc->nitems; static s16 keep; const u16*L=toc->lay; u16 h=L[L_LSTH]; sel=keep;
	show_scr(toc->menu_lba,toc->menu_n,1); uipal(); disp(1); show_art(ITEMS[sel].art_lba,ITEMS[sel].art_n,L[L_ARTX],L[L_ARTY]);
	ctext(1,toc->title,0,30); fade_to(0);
	for(;;){ if(sel<top)top=sel; if(sel>=top+(s16)h)top=sel-h+1;
		for(i=0;i<(s16)h;i++) if(top+i<n) text(L[L_LSTX],L[L_LSTY]+i,ITEMS[top+i].name,top+i==sel?2:0,L[L_LSTW],32);
		text(L[L_INFX],L[L_INFY],tstr(f2s(ITEMS[sel].nframes)),0,8,8); ctext(26,"A PLAY   B BACK",0,40);
		do vsync(); while(!rep);
		i=sel; if(rep&(P_U|P_L)) if(--sel<0)sel=n-1; if(rep&(P_D|P_R)) if(++sel>=n)sel=0;
		if(edge&(P_A|P_S)){ keep=sel; fade_to(14); return sel; } if(edge&P_B){ keep=sel; fade_to(14); return -1; }
		if(i!=sel) show_art(ITEMS[sel].art_lba,ITEMS[sel].art_n,L[L_ARTX],L[L_ARTY]); }
}
static void video_main(void){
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
