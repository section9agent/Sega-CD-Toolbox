/* Menu pages on 32X discs. The 68000 only says what goes where; the 32X keeps the text, the highlight bar, the meters and the progress bar and draws them (engine sh/ui.c). Places are in dots. */
enum { W_NONE, W_TEXT, W_WIDE, W_PANEL, W_SEL, W_PROG, W_VU };
enum { WF_MARQ=1, WF_CENTER=2, WF_RIGHT=4, WF_BOTTOM=8, WF_BLINK=16, WF_NOW=32 };
enum { F_BODY, F_BIG, F_TINY }; enum { K_TEXT, K_ACC, K_DIM };
/* gadget numbers: 0-19 may hold Asian text */
enum { I_ROW=0, I_HEAD=13, I_TITLE=14, I_ALBUM=15, I_BY=16, I_SET=17, I_CNT=18, I_SETL=19, I_TIME=20, I_LEN=21, I_STATE=22, I_VUL=23, I_P0=34, I_P1=35, I_P2=36, I_SEL=37, I_PROG=38, I_VU=39 };
static void wid(u16 k,u16 type,u16 font,u16 col,u16 fl,s16 x,s16 y,s16 w,s16 h,s16 val,const char*s,u16 max){
	static u16 b[40]; static u16 gb[8] ; u8*d=(u8*)(b+8); u16 n=0,g=0; const u8*p=(const u8*)s,*e=p+max; 
	if(type==W_TEXT&&p){ const u8*q=p; while(q<e&&*q) if(*q++&0x80){ type=W_WIDE; break; } }
	if(p) while(p<e&&*p&&n<63){ u16 c=*p++; if(c&0x80){ if(g<24&&p<e){ u32 i=(u32)((c&0x7F)*255+*p++-1); const u16*src=(const u16*)(GLY+1536+(i<<5)); u16 j; for(j=0;j<8;j++) gb[j]=src[j]; mdata(10,(u32)mul16(k,800)+((u32)g<<5),gb,8); for(j=0;j<8;j++) gb[j]=src[8+j]; mdata(10,(u32)mul16(k,800)+((u32)g<<5)+16,gb,8); d[n++]=0x80|g++; } else p++; } else d[n++]=c; }
	d[n++]=0; if(n&1) d[n++]=0; b[0]=(type<<8)|font; b[1]=(col<<8)|fl; b[2]=x;b[3]=y;b[4]=w;b[5]=h;b[6]=val;b[7]=0; mdata(5,(u32)mul16(k,80),b,8+(n>>1)); mcmd(M_UI,k,0); }
#define txt(k,font,col,fl,x,y,w,s,max) wid(k,W_TEXT,font,col,fl,x,y,w,0,0,s,max)
static void wdel(u16 k){ wid(k,W_NONE,0,0,0,0,0,0,0,0,0,0); }
#define pane(k,x,y,w,h) wid(k,W_PANEL,0,0,0,x,y,w,h,0,0,0)
static void ui_wipe(void){ mcmd(M_UICLR,0,0); msync_(); vu_on=0; }
static void vu_send(void){ static u16 b[16]; u16 i; u8*d=(u8*)b; if(!vu_on) return; for(i=0;i<11;i++){ d[i]=vu_lvl[i]; d[12+i]=vu_peak[i]; } mdata(9,0,b,12); }
static char* cat(char*p,const char*q){ while(*q) *p++=*q++; *p=0; return p; }
static char* ofs(char*b,u16 a,u16 n){ char*p=cat(b,num(a,a>99||n>99?3:2)); *p++=' ';*p++='/';*p++=' '; return cat(p,num(n,n>99?3:2)); }

/* ---- where things go ---- */
typedef struct { s16 x,y,w,h; } Box;
static struct { s16 ax,ay; Box li; u8 st,art; } g;
#define LB(i) ((s16)(toc->lay[i]<<3))
static void place(void){ g.st=toc->lay[L_VUSTYLE]; g.art=toc->type==1||(toc->lay[L_FLAGS]&1); g.ax=LB(L_ARTX); g.ay=LB(L_ARTY); g.li.x=LB(L_LSTX)-6; g.li.y=LB(L_LSTY)-5; g.li.w=LB(L_LSTW)+10; g.li.h=toc->type==1?LB(L_LSTH)+10:138;
	switch(g.st){ case 1: g.ax=96; g.ay=toc->type==1?30:12; g.li.x=48;g.li.y=16;g.li.w=224;g.li.h=192; break; /* spotlight */
		case 2: g.ax=176; g.ay=14; if(toc->type==1){ g.li.x=16;g.li.y=148;g.li.w=288;g.li.h=64; } else { g.li.x=16;g.li.y=14;g.li.w=g.art?152:288;g.li.h=128; } break; /* lower third */
		case 3: g.ax=14; g.ay=14; g.li.x=156;g.li.y=14;g.li.w=150;g.li.h=196; break; } /* side deck */
	if(g.li.x+g.li.w>316) g.li.w=316-g.li.x; if(g.li.x<4) g.li.x=4; }
#define PITCH (tall?17:14)
static s16 art_want=-1; /* cover to fetch once the words are up: the disc is slow, reading is not */
/* buttons pressed while it loads still count */
static void art_now(void){ s16 i=art_want; art_want=-1; if(i>=0){ mars_art(ITEMS[i].art_lba,ITEMS[i].art_n,g.ax,g.ay); edge=rep=ekeep; } else edge=rep=0; }
/* a list in a box; `right` gives an optional second column. Returns the choice or -1 */
static s16 pick(const char*title,const char*(*cb)(s16),const char*(*right)(s16),s16 n,s16 sel,const Box*q,void(*idle)(void),void(*moved)(s16)){
	s16 top=0,i,h=(s16)div16((u16)(q->h-24),PITCH),rw=right?44:0,first=1; char b[16]; ekeep=0; if(h>12) h=12; pane(I_P0,q->x,q->y,q->w,q->h); txt(I_HEAD,F_BODY,K_ACC,0,q->x+9,q->y+4,q->w-76,title,40);
	for(;;){ s16 oy; if(sel<top)top=sel; if(sel>=top+h)top=sel-h+1; if(n>1){ ofs(b,sel+1,n); txt(I_CNT,F_TINY,K_DIM,WF_RIGHT,q->x+q->w-70,q->y+6,62,b,16); }
		oy=q->y+20+(sel-top)*PITCH; wid(I_SEL,W_SEL,0,0,first?WF_NOW:0,q->x+4,oy-1,q->w-8,PITCH,0,0,0); first=0;
		for(i=0;i<h;i++){ if(top+i<n){ txt(I_ROW+i,F_BODY,K_TEXT,top+i==sel?WF_MARQ:0,q->x+10,q->y+20+i*PITCH,q->w-20-rw,cb(top+i),48); if(right) txt(I_TIME+i,F_BODY,top+i==sel?K_TEXT:K_DIM,WF_RIGHT,q->x+q->w-10-rw,q->y+20+i*PITCH,rw,right(top+i),8); } else { wdel(I_ROW+i); if(right) wdel(I_TIME+i); } if(i&1) idle(); }
		art_now(); if(ekeep) edge=rep=ekeep; while(!rep&&!edge) idle(); ekeep=0;
		i=sel; if(rep&P_U) if(--sel<0)sel=n-1; if(rep&P_D) if(++sel>=n)sel=0; if(rep&P_L){ sel-=h; if(sel<0)sel=0; } if(rep&P_R){ sel+=h; if(sel>=n)sel=n-1; }
		if(edge&P_A) return sel; if(edge&(P_B|P_C|P_S)) return -1;
		if(moved&&i!=sel) art_want=sel; } }
/* one big cover at a time, left and right to browse */
static s16 browse(const char*(*cb)(s16),const char*(*sub)(s16),s16 n,s16 sel,s16 y,void(*idle)(void)){ char b[16]; ekeep=0; pane(I_P0,28,y,264,44);
	for(;;){ s16 i; txt(I_TITLE,tall?F_BODY:F_BIG,K_TEXT,WF_CENTER|WF_MARQ,40,y+4,240,cb(sel),48); if(sub) txt(I_ALBUM,F_BODY,K_ACC,WF_CENTER,60,y+25,200,sub(sel),16); ofs(b,sel+1,n); txt(I_CNT,F_TINY,K_DIM,WF_RIGHT,226,y+29,56,b,16); if(n>1){ txt(I_BY,F_TINY,K_DIM,0,38,y+29,60,"LEFT / RIGHT",16); }
		art_now(); if(ekeep) edge=rep=ekeep; while(!rep&&!edge) idle(); ekeep=0; i=sel; if(rep&(P_L|P_U)) if(--sel<0)sel=n-1; if(rep&(P_R|P_D)) if(++sel>=n)sel=0; if(edge&(P_A|P_S)) return sel; if(edge&(P_B|P_C)) return -1; if(i!=sel) art_want=sel; } }
