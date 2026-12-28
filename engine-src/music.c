/* ---- music disc ---- */
static u16 cur_track, m_album; static u8 o_repeat,o_shuffle,o_vis,o_loops=2; static u16 o_visno; 
#ifndef MARS
static u8 lvl[11],peak[11];
#endif
static u8 pkt[11]; static u32 total_f; static u16 rnd=0x1234; static u8 playing;
static u16 rand16(void){ rnd=rnd*25173+13849; return rnd; }
static Track* tr(void){ return &TRACKS[cur_track]; }
static void calc_total(void){ Track*t=tr(); total_f=t->nframes; if(t->loop<t->nframes) total_f+=(u32)(o_loops-1)*(t->nframes-t->loop); }
static void track_start(void){ u8 v=CMD[6]&3; if(v>=tr()->nvar) CMD[6]&=0xFF00; calc_total(); music_play(tr()->lba,0); playing=1; }
static u16 track_step(s16 d){ Item*a=&ITEMS[tr()->album]; s16 k=(s16)(cur_track-a->first); if(o_shuffle&&d>0){ u16 n=a->count,x=mod16(rand16()>>2,n); if(x==(u16)k&&n>1) x=mod16(x+1,n); cur_track=a->first+x; return 1; } k+=d; if(k<0){ k=0; } if(k>=(s16)a->count){ k=0; cur_track=a->first; if(!o_repeat&&d==1) return 0; } cur_track=a->first+k; return 1; }
/* returns 1 if the track changed */
static u16 music_tick(void){
	u16 i; u32 fd; rand16();
	kick=0; for(i=0;i<11;i++){ u8 l=(mpaused||!music_on)?0:meta_now[i]; if(l>lvl[i]+20&&i!=9&&i<11) kick|=(i==10); if(l>=lvl[i]) lvl[i]=l; else lvl[i]=lvl[i]>6?lvl[i]-6:0; if(lvl[i]>=peak[i]){ peak[i]=lvl[i]; pkt[i]=30; } else if(pkt[i]) pkt[i]--; else if(peak[i]>2) peak[i]-=2; else peak[i]=0; }
	if(!playing||mpaused) return 0;
	if(o_repeat!=2 && mframe>=total_f && tr()->loop<tr()->nframes){ fd=mframe-total_f; if(!(vticks&3)){ u16 sr=sr_set(0x2700); set_fade((u8)((fd<<1)>127?127:(fd<<1))); sr_set(sr); } if(fd<60) return 0; }
	else if(!(STAT[3]&ST_ENDED)) return 0; else if(slots_left>1) return 0;
	if(o_repeat==2){ track_start(); return 1; }
	if(track_step(1)) track_start(); else { music_stop(); playing=0; calc_total(); }
	return 1;
}
#ifdef MARS
#define draw_vu(x,y,h)
#else
static void draw_vu(u16 x,u16 y,u16 h){ u16 c,r; for(c=0;c<11;c++){ u16 seg=(u16)mul16(lvl[c],h*2)>>7, pk=(u16)mul16(peak[c],h*2)>>7; if(lvl[c]&&!seg)seg=1; for(r=0;r<h;r++){ u16 lo=(h-1-r)<<1; u16 k=seg>lo+1?2:seg>lo?1:0; u16 col=lo*8>=h*13?2:lo*2>=h*2?1:0; if(pk>lo&&pk<=lo+2&&k<2) k=pk==lo+2?2:1; { u16 t=0xE000|(T(V_MISC)+col*3+k); vaddr(V_A+(((y+r)*pw+x+c*3)<<1)); VD=t; VD=t; } } } }
static void vu_labels(u16 x,u16 y){ static const char*const n[11]={"F1","F2","F3","F4","F5","F6","P1","P2","P3","NS","DR"}; u16 c; for(c=0;c<11;c++) text(x+c*3,y,n[c],0,2,2); }

#endif
/* ---- visuals ---- */
typedef struct { s16 x,y,vx,vy; u8 t,life; } Spr; static Spr sp[64]; static u16 spn; static u16 sat[64*4]; static s16 hs[448]; static u16 vt,cyc; static u8 vk;
static const s8 sint[64]={0,12,25,37,49,60,71,81,90,98,106,112,117,122,125,126,127,126,125,122,117,112,106,98,90,81,71,60,49,37,25,12,0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,-127,-126,-125,-122,-117,-112,-106,-98,-90,-81,-71,-60,-49,-37,-25,-12};
static u8 lastnote[11];
static void spawn(s16 x,s16 y,s16 vx,s16 vy,u8 t,u8 life){ Spr*s=&sp[spn]; spn=(spn+1)&63; s->x=x;s->y=y;s->vx=vx;s->vy=vy;s->t=t;s->life=life; }
static void vis_reset(void){ u16 i; for(i=0;i<64;i++) sp[i].life=0; for(i=0;i<448;i++) hs[i]=0; vt=0; cyc=0; if(parm[7]==2) for(i=0;i<64;i++) spawn((s16)(mod16(rand16(),320)<<4),(s16)(mod16(rand16(),224)<<4),-(s16)(16<<(i&3))-8,0,(i&3)>1?1:5,255); }
/* parm: 0 cyc first,1 count,2 speed,3 react | 4-6 second cycle first,count,speed | 7 sprite mode | 8 hscroll mode | 9 bars mode | 10 flash */
static void rotate(u8 first,u8 cnt,u16 by){ u16 t[16],i; if(!cnt||cnt>16) return; by=mod16(by,cnt); for(i=0;i<cnt;i++) t[i]=cram[first+i]; for(i=0;i<cnt;i++){ u16 k=i+by; if(k>=cnt)k-=cnt; cram[first+i]=t[k]; } }
static void vis_frame(void){
#ifndef MARS
	u16 i,e=0,hits=0; for(i=0;i<10;i++) e+=lvl[i]; e+=lvl[10]; e=div16(e,11); vt++;
	if(parm[1]){ cyc+=parm[2]+((parm[3]*e)>>6); if(cyc>=64){ rotate(parm[0],parm[1],cyc>>6); cyc&=63; } }
	if(parm[5]&&!(vt&parm[6])) rotate(parm[4],parm[5],1);
	for(i=0;i<11;i++){ u8 n=meta_now[12+i]; if(n&&n!=lastnote[i]) hits|=1<<i; lastnote[i]=n; }
	switch(parm[7]){
	case 1: for(i=0;i<11;i++){ Spr*s=&sp[i]; s->t=7; s->life=255; s->x=(12+i*28)<<4; s->y=(190-lvl[i])<<4; s->vx=s->vy=0; } break;
	case 3: for(i=0;i<11;i++) if(hits&(1<<i)) spawn((14+i*28)<<4,214<<4,(s16)(rand16()&15)-8,-60-(lvl[i]>>1),i==10?6:7&0,90); break;
	case 4: for(i=0;i<11;i++) if(hits&(1<<i)){ s16 x=(30+mod16(rand16(),260))<<4,y=(24+mod16(rand16(),110))<<4; u16 k; for(k=0;k<8;k++) spawn(x,y,sint[(k*8+16)&63]>>2,sint[k*8]>>2,k&1?1:0,34); } break;
	case 5: for(i=0;i<11;i++) if((hits&(1<<i))||(!(vt&7)&&lvl[i]>40)) spawn(320<<4,i==10?208<<4:(s16)(196-(meta_now[12+i]<<1))<<4,-32,0,i==10?4:i>5?3:2,220); break;
	case 6: for(i=0;i<11;i++){ Spr*s=&sp[i]; u16 a=(i*6+(vt>>2))&63; s->t=i&1?6:0; s->life=255; s->x=(s16)(156<<4)+((s16)sint[(a+16)&63]*(8+(lvl[i]>>4))); s->y=(s16)(100<<4)+((s16)sint[a]*(6+(lvl[i]>>5))); s->vx=s->vy=0; } break;
	}
	{ u16 n=0; for(i=0;i<64;i++){ Spr*s=&sp[i]; if(!s->life) continue; if(s->life!=255) s->life--; s->x+=s->vx; s->y+=s->vy; if(parm[7]==3) s->vy+=3; if(parm[7]==4&&!(vt&3)) s->vy+=2; if(s->x<-(16<<4)){ if(parm[7]==2){ s->x=320<<4; s->y=mod16(rand16(),224)<<4; } else { s->life=0; continue; } }
		sat[n*4]=(s->y>>4)+128; sat[n*4+1]=(s->t==7||(parm[7]==1)?0x500:0)|(n+1); sat[n*4+2]=0xE000|(T(V_SPR)+(s->t==7||parm[7]==1?8:s->t)); sat[n*4+3]=((s->x>>4)+128)&511; n++; }
		if(n) sat[(n-1)*4+1]&=0xFF00; else { sat[0]=0;sat[1]=0;sat[2]=0;sat[3]=0; } }
	if(parm[8]==1){ u16 a=(e>>3)+2; for(i=0;i<224;i++) hs[i*2+1]=(s16)(((s16)sint[((i>>1)+vt)&63]*(s16)a)>>7); }
	else if(parm[8]==2){ s16 k=kick?6:0; if(k) vk=8; else if(vk) vk--; k=vk?((vt&2)?vk:-vk):0; for(i=0;i<224;i++) hs[i*2+1]=k; }
	else if(parm[8]==3){ for(i=0;i<224;i++) hs[i*2+1]=(i&1)?(s16)(sint[((i>>2)+vt)&63]*(s16)(e+8))>>9:-((s16)(sint[((i>>2)+vt)&63]*(s16)(e+8))>>9); }
#endif
}
static void vis_push(void){
#ifndef MARS
	 dma_vram((u32)sat,V_SAT,256); if(parm[8]) dma_vram((u32)hs,V_HS,448); if(parm[1]||parm[5]) pal_push();
#endif
}
#ifdef MARS
#define big_bars(m)
#else
static void big_bars(u16 m){ u16 c; static u8 k; k^=1; if(m==1) draw_vu(4,k?6:6,20); else { draw_vu(4,8,6); if(m==2) for(c=0;c<0;c++); } }
#endif
#ifdef MARS
static void mars_cover(void){ Item*a=&ITEMS[tr()->album]; if(a->art_lba){ mars_art(a->art_lba,a->art_n,0,0); mcmd(M_ART,0,0); } }
#endif
#ifdef MARS
/* song name over a visual */
static void vis_name(const char*s,u16 max){ if(!s){ wdel(I_TITLE); wdel(I_P0); return; } pane(I_P0,14,186,292,26); txt(I_TITLE,F_BIG,K_TEXT,WF_CENTER|WF_MARQ,24,tall?191:189,272,s,max); }
#else
static void vis_name(const char*s,u16 max){ if(s) ltext(2,27-TH,s,0,36,max); else clr(0,27-TH,40,TH); }
#endif
static void vis_load(u16 n){ show_scr(VISS[n].lba,VISS[n].n,1); cells_reset(1); uipal(); clr(0,0,40,28); vis_reset();
#ifdef MARS
	if(parm[10]) mars_cover();
#endif
	vfill(V_HS,0,512); 
#ifdef MARS
	parm[8]=0;
#endif
	vreg(11,parm[8]?3:0); disp(1); }
static void vis_exit(void){ vreg(11,0); vfill(V_HS,0,512); vfill(V_SAT,0,4); }

/* ---- pages ---- */
#define LX (toc->lay)
static void base_page(void){ show_scr(toc->menu_lba,toc->menu_n,1); uipal(); clr(0,0,40,28); disp(1); }
static void right_clear(void){ clr(LX[L_LSTX],LX[L_LSTY],LX[L_LSTW],LX[L_LSTH]); }
static u16 row(s16 i,s16 top){ return LX[L_LSTY]+(u16)(i-top); }
#ifdef MARS
static u16 tm_last; static s16 pr_last;
static void now_info(void){ Track*t=tr(); Item*a=&ITEMS[t->album]; char b[24]; const char*set=t->nvar>1?VNAMES[t->var[CMD[6]&3]]:"ORIGINAL"; u16 k=cur_track-a->first+1; s16 x=g.li.x+10,y=g.li.y,w=g.li.w-20; tm_last=0xFFFF; pr_last=-1;
	switch(g.st){
	case 1: txt(I_TITLE,F_BIG,K_TEXT,WF_CENTER|WF_MARQ,34,152,252,t->name,48); txt(I_ALBUM,F_BODY,K_ACC,WF_CENTER|WF_MARQ,50,172,220,a->name,48); if(t->nvar>1) txt(I_SET,F_TINY,K_DIM,WF_CENTER,100,199,120,set,36); break;
	case 2: txt(I_TITLE,F_BIG,K_TEXT,WF_MARQ,26,158,176,t->name,48); txt(I_ALBUM,F_BODY,K_ACC,WF_MARQ,26,178,176,a->name,48); if(t->nvar>1) txt(I_SET,F_TINY,K_DIM,WF_CENTER,72,201,84,set,36); break;
	case 3: txt(I_TITLE,F_BIG,K_TEXT,WF_MARQ,16,150,124,t->name,48); txt(I_ALBUM,F_BODY,K_ACC,WF_MARQ,16,169,124,a->name,48); if(t->nvar>1) txt(I_SET,F_TINY,K_DIM,WF_CENTER,60,201,36,set,36); break;
	default: txt(I_TITLE,F_BIG,K_TEXT,WF_MARQ,x,y+7,w,t->name,48); txt(I_ALBUM,F_BODY,K_ACC,WF_MARQ,x,y+29,w,a->name,48); txt(I_BY,F_BODY,K_DIM,0,x,y+46,w,t->by,12); txt(I_SETL,F_TINY,K_DIM,0,x,y+68,70,"SOUND SET",16); txt(I_SET,F_BODY,K_TEXT,WF_MARQ,x,y+79,w,set,36); cat(ofs(b,k,a->count),""); txt(I_CNT,F_TINY,K_DIM,WF_RIGHT,x+w-60,y+68,60,b,16); } }
static void now_time(void){ u32 f=started?mframe:0; s16 x=g.li.x+10,y=g.li.y+g.li.h-31,w=g.li.w-20,ty,p; u16 t; const char*st=!playing?"STOPPED":mpaused?"PAUSED":""; if(f>total_f) f=total_f; switch(g.st){ case 1: x=50;y=188;w=220; break; case 2: x=26;y=191;w=176; break; case 3: x=16;y=191;w=124; break; } ty=y+(g.st?8:12);
	t=f2s(f)|(!playing?0x4000:mpaused?0x8000:0); if(t!=tm_last){ tm_last=t; txt(I_TIME,F_BODY,K_TEXT,0,x,ty,46,tstr(f2s(f)),10); txt(I_LEN,F_BODY,K_DIM,WF_RIGHT,x+w-46,ty,46,tstr(f2s(total_f)),10); if(g.st!=1&&g.st!=2||!*st||tr()->nvar<2) txt(I_STATE,F_TINY,K_ACC,WF_CENTER|(mpaused?WF_BLINK:0),x+46,ty+2,w-92,st,10); }
	{ u32 b=total_f,a=f; while(b>=0x8000UL){ a>>=1; b>>=1; } if(!b)b=1; a=(a<<10); { u16 q=0; s16 i; u32 r=a; for(i=10;i>=0;i--){ u32 d=b<<i; if(r>=d){ r-=d; q|=1<<i; } } p=q; } }
	if(p!=pr_last){ pr_last=p; wid(I_PROG,W_PROG,0,0,0,x,y,w,g.st?6:8,p,0,0); } }
static void now_page(void){ static const char*const vn[11]={"F1","F2","F3","F4","F5","F6","P1","P2","P3","NS","DR"}; Item*a=&ITEMS[tr()->album]; u16 c; ui_wipe(); place();
	switch(g.st){ case 1: if(!g.art){} pane(I_P0,28,147,264,66); break; case 2: pane(I_P0,16,152,288,62); wid(I_VU,W_VU,0,0,0,212,160,88,46,0,0,0); vu_on=1; break; case 3: pane(I_P0,8,8,140,208); if(LX[L_FLAGS]&2){ pane(I_P1,160,162,150,54); wid(I_VU,W_VU,0,0,0,170,170,132,38,0,0,0); vu_on=1; } break;
	default: if(g.art) pane(I_P1,g.ax-5,g.ay-5,138,138); pane(I_P0,g.li.x,g.li.y,g.li.w,g.li.h); if(LX[L_FLAGS]&2){ s16 x=LB(L_VUX),y=LB(L_VUY),h=LB(L_VUH); pane(I_P2,x-6,y-6,272,h+18); wid(I_VU,W_VU,0,0,0,x+1,y,264,h,0,0,0); for(c=0;c<11;c++) txt(I_VUL+c,F_TINY,K_DIM,WF_CENTER,x+c*24,y+h+1,22,vn[c],2); vu_on=1; } }
	now_info(); now_time(); if(g.art) mars_art(a->art_lba,a->art_n,g.ax,g.ay); }
static void mus_idle(void){ vsync(); music_tick(); }
static void alb_moved(s16 i){ if(g.art) mars_art(ITEMS[i].art_lba,ITEMS[i].art_n,g.ax,g.ay); }
static const char* alb_sub(s16 i){ static char b[16]; cat(cat(b,num(ITEMS[i].count,2))," SONGS"); return b; }
static s16 list(const char*title,const char*(*cb)(s16),s16 n,s16 sel,u16 art){ ui_wipe(); place();
	if(art&&g.st==1&&g.art){ art_want=sel; return browse(cb,alb_sub,n,sel,152,mus_idle); }
	if(g.art&&g.st!=1){ u16 i=art?(u16)sel:playing&&title[0]!='T'?tr()->album:m_album; if(g.st==0) pane(I_P1,g.ax-5,g.ay-5,138,138); else if(g.st==3) pane(I_P1,8,8,140,140); art_want=i; }
	if(g.st==0&&LX[L_FLAGS]&2){ s16 x=LB(L_VUX),y=LB(L_VUY),h=LB(L_VUH); pane(I_P2,x-6,y-6,272,h+12); wid(I_VU,W_VU,0,0,0,x+1,y,264,h,0,0,0); vu_on=1; }
	return pick(title,cb,0,n,sel,&g.li,mus_idle,art&&g.art?alb_moved:0); }
#else
static void now_info(void){
	Track*t=tr(); Item*a=&ITEMS[t->album]; u16 x=LX[L_INFX],y=LX[L_INFY],w=LX[L_INFW]; static char b[24]; char*p=b; const char*q; u16 k=cur_track-a->first+1;
	if(tall){ ltext(x,y,t->name,0,w,48); tskip=used; if(lcells(t->name,48)>used) ltext(x,y+2,t->name,0,w,48); else clr(x,y+2,w,2); tskip=0; ltext(x,y+4,a->name,0,w,48); ltext(x,y+6,t->by,0,w,12); y+=3; }
	else { text(x,y,t->name,0,w,48); if(slen(t->name,48)>w) text(x,y+1,t->name+w,0,w,48-w); else clr(x,y+1,w,1); text(x,y+3,a->name,0,w,48); text(x,y+4,t->by,0,w,12); }
	for(q="TRACK ";*q;)*p++=*q++; for(q=num(k,2);*q;)*p++=*q++; *p++='/'; for(q=num(a->count,2);*q;)*p++=*q++; *p=0; text(x,y+6,b,0,w,24);
	text(x,y+8,"SOUND SET",0,w,24); ltext(x,y+9,t->nvar>1?VNAMES[t->var[CMD[6]&3]]:"ORIGINAL",0,w,36);
}
static void now_time(void){ u32 f=started?mframe:0; static char b[20]; char*p=b; const char*q; for(q=tstr(f2s(f>total_f?total_f:f));*q;)*p++=*q++; *p++=' ';*p++='/';*p++=' '; for(q=tstr(f2s(total_f));*q;)*p++=*q++; *p=0; text(LX[L_TIMX],LX[L_TIMY],b,0,16,16); text(LX[L_TIMX]+14,LX[L_TIMY],!playing?"STOP":mpaused?"PAUSE":"PLAY",0,5,5); }
static void now_page(void){ Item*a=&ITEMS[tr()->album]; clr(0,0,40,28); if(LX[L_FLAGS]&1) show_art(a->art_lba,a->art_n,LX[L_ARTX],LX[L_ARTY]); now_info(); if(LX[L_FLAGS]&2) vu_labels(LX[L_VUX],LX[L_VUY]+LX[L_VUH]); }
static s16 list(const char*title,const char*(*cb)(s16),s16 n,s16 sel,u16 art){
	s16 top=0,i,h=ROWS(LX[L_LSTH]-2); u16 x=LX[L_LSTX],w=LX[L_LSTW],y0=LX[L_LSTY]+2,th=TH; edge=0; mq_p=0; right_clear();
	for(;;){ if(sel<top)top=sel; if(sel>=top+h)top=sel-h+1; text(x,LX[L_LSTY],title,2,w,32);
		for(i=0;i<h;i++) if(top+i<n) ltext(x,y0+i*th,cb(top+i),top+i==sel?2:0,w,48); else clr(x,y0+i*th,w,th);
		do{ vsync(); music_tick(); if(LX[L_FLAGS]&2) draw_vu(LX[L_VUX],LX[L_VUY],LX[L_VUH]); marquee(x,y0+(sel-top)*th,cb(sel),w,48); }while(!rep&&!edge);
		i=sel; if(rep&P_U) if(--sel<0)sel=n-1; if(rep&P_D) if(++sel>=n)sel=0; if(rep&P_L){ sel-=h; if(sel<0)sel=0; } if(rep&P_R){ sel+=h; if(sel>=n)sel=n-1; }
		if(edge&P_A) return sel; if(edge&(P_B|P_C|P_S)) return -1;
		if(art&&i!=sel) show_art(ITEMS[sel].art_lba,ITEMS[sel].art_n,LX[L_ARTX],LX[L_ARTY]); }
}
#endif
static const char* cb_alb(s16 i){ return ITEMS[i].name; }
static const char* cb_trk(s16 i){ return TRACKS[ITEMS[m_album].first+i].name; }
static const char* cb_vis(s16 i){ return VISS[i].name; }
static const char* cb_opt(s16 i){ static char b[44]; static const char*const rp[3]={"REPEAT     OFF","REPEAT     ALBUM","REPEAT     SONG"}; switch(i){ case 0: return "NOW PLAYING"; case 1: return "ALBUMS"; case 2: return "TRACKS"; case 3: return o_vis?"VISUALS    ON":"VISUALS    OFF"; case 4: return "CHOOSE VISUAL"; case 5:{ const char*s=tr()->nvar>1?VNAMES[tr()->var[CMD[6]&3]]:"ORIGINAL"; char*p=b; const char*q="SOUND "; while(*q)*p++=*q++; while(*s&&p<b+42)*p++=*s++; *p=0; return b; } case 6: return rp[o_repeat]; case 7: return o_shuffle?"SHUFFLE    ON":"SHUFFLE    OFF"; default: return o_loops==1?"LOOPS      1":o_loops==2?"LOOPS      2":"LOOPS      3"; } }
static void set_snd(s16 d){ u16 n=tr()->nvar; s16 v; if(n<2) return; v=(CMD[6]&3)+d; if(v<0)v=n-1; if(v>=(s16)n)v=0; CMD[6]=(CMD[6]&0xFF00)|v; }
static u16 pick_album(void){ s16 r=0;
#ifndef MARS
	clr(0,0,40,28); show_art(ITEMS[m_album].art_lba,ITEMS[m_album].art_n,LX[L_ARTX],LX[L_ARTY]);
#endif

	for(;;){ if(toc->nitems>1||!playing) r=list("ALBUMS",cb_alb,toc->nitems,m_album,1); else r=0; if(r<0) return 0; m_album=r; r=list("TRACKS",cb_trk,ITEMS[m_album].count,(playing&&tr()->album==m_album)?cur_track-ITEMS[m_album].first:0,0); if(r>=0){ cur_track=ITEMS[m_album].first+r; track_start(); return 1; } if(toc->nitems==1&&playing) return 0; } }
static void options(void){ s16 s=0; for(;;){ s=list("OPTIONS",cb_opt,9,s,0); if(s<=0) return; switch(s){ case 1: pick_album(); return; case 2: m_album=tr()->album; { s16 r=list("TRACKS",cb_trk,ITEMS[m_album].count,cur_track-ITEMS[m_album].first,0); if(r>=0){ cur_track=ITEMS[m_album].first+r; track_start(); return; } } break; case 3: o_vis^=1; if(o_vis) return; break; case 4: if(toc->nvis){ s16 r=list("VISUALS",cb_vis,toc->nvis,o_visno,0); if(r>=0){ o_visno=r; o_vis=1; return; } } break; case 5: set_snd(1); break; case 6: if(++o_repeat>2)o_repeat=0; break; case 7: o_shuffle^=1; break; case 8: if(++o_loops>3)o_loops=1; calc_total(); break; } } }
/* transport buttons shared by the plain player and the visuals; returns bit0 track changed, bit1 sound set changed */
static u16 transport(void){ u16 r=0;
	if(edge&P_A){ if(!playing) { track_start(); r=1; } else music_pause(!mpaused); }
	if(edge&P_B){ if(playing){ music_stop(); playing=0; r=1; } }
	if(edge&P_R){ track_step(2-1); track_start(); r=1; } if(edge&P_L){ if(mframe<45) track_step(-1); track_start(); r=1; }
	if(rep&P_U){ set_snd(1); r|=2; } if(rep&P_D){ set_snd(-1); r|=2; } return r; }
static void music_main(void){
	u16 r; if(toc->flags&F_TITLE){ bgm(); show_scr(toc->title_lba,toc->title_n,1); uipal(); disp(1); fade_to(0); do{ vsync(); blink(24,"PRESS START",vticks); }while(!(edge&P_S)); fade_to(14); music_stop(); if(file_ready)file_done(); }
	o_visno=toc->defvis&255; o_vis=toc->defvis>>8; o_loops=toc->loops?toc->loops:2;
	base_page(); fade=0; pal_push(); pick_album();
	for(;;){
		if(o_vis&&toc->nvis&&playing){ u16 ot=180,b; fade_to(14); vis_load(o_visno); fade=0; pal_push(); vis_name(tr()->name,48);
			for(;;){ vsync(); vis_push(); r=music_tick()|transport(); vis_frame(); b=parm[9]; if(b) big_bars(b); 
				if(r&1){ vis_name(tr()->name,48); ot=180; } if(r&2){ vis_name(tr()->nvar>1?VNAMES[tr()->var[CMD[6]&3]]:"ORIGINAL SOUND",36); ot=120; } if(ot&&!--ot) vis_name(0,0);
				if((edge&(P_S|P_C))||!playing) break; }
			vis_exit(); o_vis=(edge&P_C)?1:0; if(edge&P_C){ if(++o_visno>=toc->nvis)o_visno=0; continue; }
			fade_to(14); base_page(); fade=0; pal_push(); edge=0; }
		now_page();
		for(;;){ vsync(); r=music_tick(); if(LX[L_FLAGS]&2) draw_vu(LX[L_VUX],LX[L_VUY],LX[L_VUH]); if(!(vticks&7)) now_time(); r|=transport(); if(r&1){ now_info(); } else if(r) now_info();
			if(edge&P_S){ options(); break; } if(edge&P_C){ pick_album(); break; } }
	}
}
