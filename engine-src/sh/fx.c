/* Menu scenes and music visuals, drawn by both SH-2s at the full 320x224, 256 colours: 16-79 ramp A, 80-127 ramp B, 128-155 the same ramps darkened for panels, 160-255 cover art.
   Two kinds: scenes made line by line go through a line buffer where the panels are mixed in; the rest draw straight into the frame buffer and get their panels afterwards (fx_post). */
#include "sh.h"
#include "sintab.h"
static FxParm P; static s32 g[24]; static u8 bright, kickv;
#define S(a) (sintab[(a)&255])
#define C(a) (sintab[((a)+64)&255])
#define DUP(c) ((u32)(c)*0x0101)
static u8 lut[256]; static u16 *T2=(u16*)TEX2; static u8 lev[16]; static u32 rnd=77777;
#define fogt ((u8(*)[64])(WORK+18000)) /* tunnel: brightness less distance */
#define ktab ((u8(*)[32][64])TEX2) /* city: the same, for the two directions walls can face */
static s32 rec[64]; static u8 shd[64]; /* land, city: per-step tables */
static s32 sn(u32 a){ int i=a>>4&255,f=a&15; return sintab[i]*(16-f)+sintab[(i+1)&255]*f; } /* 4096 steps a turn, +-2032 */
#define cs(a) sn((a)+1024)
static u32 rn(void){ rnd=rnd*1103515245u+12345u; return rnd>>16; }
static u32 isq(u32 v){ u32 r=0,b=1u<<30; while(b>v) b>>=2; while(b){ if(v>=r+b){ v-=r+b; r=(r>>1)+b; } else r>>=1; b>>=2; } return r; }
static int atn(int y,int x){ /* 0..256 for a quarter turn */ int q,s=0; if(!x&&!y) return 0; if(y>x){ q=y;y=x;x=q;s=1; } q=dv(y<<10,x); q=(q*(996-((197*((q*q)>>10))>>10)))>>10; q=q*163>>10; if(q>128)q=128; return s?256-q:q; }
static u32 grad(int y,int v){ /* smooth ramp: v in 1/16 steps of colour, two dots mixed by a small pattern */ int c=v>>4,f=v&15; u32 a=c+(f>((y&1)?12:4)),b=c+(f>((y&1)?8:14)); u32 w=a<<8|b; return w<<16|w; }
static void fillw(u16*o,u32 v){ u32*l=(u32*)o; int i=20; while(i--){ l[0]=v;l[1]=v;l[2]=v;l[3]=v; l+=4; } }
static inline void out(int y,u16*lb){ if(ui_on) ui_line(y,(u8*)lb); put320(PXL(y),lb); if(ui_on) ui_over(y); }
static void hs(u8*row,int l,int r,u32 c){ /* solid run straight on the screen */ u16*w; int n; if(l<0)l=0; if(r>320)r=320; if(l>=r) return; if(l&1) row[l++]=c; w=(u16*)(row+l); c=DUP(c); for(n=(r-l)>>1;n>0;n--) *w++=c; if((r-l)&1) row[r-1]=c; }
/* ---- triangles ---- */
typedef struct { s16 x,y; s16 c,d; } V2; /* c,d: shade, or texture place */
static u8 *chrome; /* smooth shade -> colour */
static __attribute__((noinline)) void sgour(u8*row,int l,int r,s32 cc,s32 dc){ const u8*k=chrome; u16*w; int n; if(l&1){ row[l++]=k[cc>>12]; cc+=dc; } w=(u16*)(row+l); for(n=(r-l)>>1;n>0;n--){ u32 q=k[cc>>12]; cc+=dc; q=q<<8|k[cc>>12]; cc+=dc; *w++=q; } if((r-l)&1) *(u8*)w=k[cc>>12]; }
static __attribute__((noinline)) void stex(u8*row,int l,int r,u32 u,u32 v,s32 du,s32 dv_,const u8*s,u32 add){ u16*w; int n; const u32 mv=0x3F80; if(l&1){ row[l++]=s[((v>>16)&mv)|((u>>16)&127)]+add; u+=du; v+=dv_; } w=(u16*)(row+l); add=DUP(add); for(n=(r-l)>>1;n>0;n--){ u32 q=s[((v>>16)&mv)|((u>>16)&127)]; u+=du; v+=dv_; q=q<<8|s[((v>>16)&mv)|((u>>16)&127)]; u+=du; v+=dv_; *w++=q+add; } if((r-l)&1) *(u8*)w=s[((v>>16)&mv)|((u>>16)&127)]+(add&255); }
static void tri(const V2*a,const V2*b,const V2*c,int kind,int y0,int y1,const u8*tx,int add){ const V2*t; s32 dx1,dx2,dx3,xa,xb,h; int y,yb,ym; s32 den,dcx,ddx,dcy,ddy,cc,dd; 
	if(b->y<a->y){t=a;a=b;b=t;} if(c->y<a->y){t=a;a=c;c=t;} if(c->y<b->y){t=b;b=c;c=t;} if(c->y<=y0||a->y>=y1||a->y==c->y) return;
	den=(b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y); if(!den) return;
	dcx=dv(((b->c-a->c)*(c->y-a->y)-(c->c-a->c)*(b->y-a->y))<<8,den); dcy=dv(((c->c-a->c)*(b->x-a->x)-(b->c-a->c)*(c->x-a->x))<<8,den); ddx=ddy=0; if(kind==2){ ddx=dv(((b->d-a->d)*(c->y-a->y)-(c->d-a->d)*(b->y-a->y))<<8,den); ddy=dv(((c->d-a->d)*(b->x-a->x)-(b->d-a->d)*(c->x-a->x))<<8,den); }
	dx1=dv((c->x-a->x)<<16,c->y-a->y); dx2=b->y>a->y?dv((b->x-a->x)<<16,b->y-a->y):0; dx3=c->y>b->y?dv((c->x-b->x)<<16,c->y-b->y):0; y=a->y<y0?y0:a->y; yb=c->y>y1?y1:c->y; ym=b->y; xa=(a->x<<16)+dx1*(y-a->y); xb=y<ym?(a->x<<16)+dx2*(y-a->y):(b->x<<16)+dx3*(y-b->y);
	for(;y<yb;y++){ int l,r,x; u8*row=PXL(y); if(y==ym) xb=b->x<<16; l=xa>>16; r=xb>>16; if(l>r){ x=l;l=r;r=x; } if(l<0)l=0; if(r>320)r=320;
		if(l<r){ cc=(a->c<<8)+dcx*(l-a->x)+dcy*(y-a->y);
			if(kind==0) hs(row,l,r,a->c>>4);
			else if(kind==1) sgour(row,l,r,cc,dcx);
			else { dd=(a->d<<8)+ddx*(l-a->x)+ddy*(y-a->y); stex(row,l,r,cc<<4,dd<<11,dcx<<4,ddx<<11,tx,add); } }
		xa+=dx1; xb+=y<ym?dx2:dx3; } }
/* ---- 3D things ---- */
#define PV ((V2*)WORK)                /* projected corners, this frame */
#define WV ((s16*)(WORK+3072))        /* model corners: x,y,z,nx,ny,nz */
#define FQ ((u16*)(WORK+12288))       /* faces to draw, far to near */
static int nv,nq; static u8 qi[800] __attribute__((aligned(4))); static s16 qz[200]; static u8 ord[200]; static int no; static u8 fkind;
static void add_quad(int a,int b,int c,int d){ u8*q=qi+nq*4; if(nq>=200) return; q[0]=a;q[1]=b;q[2]=c;q[3]=d; nq++; }
static void vert(int x,int y,int z,int nx,int ny,int nz){ s16*v=WV+nv*6; v[0]=x;v[1]=y;v[2]=z;v[3]=nx;v[4]=ny;v[5]=nz; nv++; }
static void torus(int R,int r,int nu,int nr,int wob){ int i,j; for(i=0;i<nu;i++) for(j=0;j<nr;j++){ int A=i*4096/nu,B=j*4096/nr,ca=cs(A),sa=sn(A),cb=cs(B),sb=sn(B),rr=R+(r*cb>>11),bz=(sn(A*3)*wob)>>11; vert(rr*ca>>11,rr*sa>>11,(r*sb>>11)+bz,(cb*ca>>11)>>4,(cb*sa>>11)>>4,sb>>4); } for(i=0;i<nu;i++) for(j=0;j<nr;j++){ int a=i*nr+j,b=i*nr+(j+1)%nr,c=((i+1)%nu)*nr+(j+1)%nr,d=((i+1)%nu)*nr+j; add_quad(a,d,c,b); } }
/* ball, or a gem when it has few corners */
static void ball(int r,int nu,int nr){ int i,j; for(i=0;i<=nr;i++) for(j=0;j<nu;j++){ int A=j*4096/nu,B=i*2048/nr,ny=-cs(B),q=sn(B),nx=q*cs(A)>>11,nz=q*sn(A)>>11; vert(r*nx>>11,r*ny>>11,r*nz>>11,nx>>4,ny>>4,nz>>4); } for(i=0;i<nr;i++) for(j=0;j<nu;j++) add_quad(i*nu+j,i*nu+(j+1)%nu,(i+1)*nu+(j+1)%nu,(i+1)*nu+j); }
static const s8 ship[9][3]={{0,2,120},{-14,-8,20},{14,-8,20},{0,-30,-50},{-90,12,-60},{90,12,-60},{-18,4,-80},{18,4,-80},{0,18,-30}};
static const u8 shipf[12][4]={{0,1,3,3},{0,3,2,2},{0,4,1,1},{0,2,5,5},{1,4,3,3},{2,3,5,5},{0,8,4,4},{0,5,8,8},{4,6,3,3},{5,3,7,7},{6,7,3,3},{4,8,6,6}};
static void model(int kind){ int i,j,f; nv=nq=0; fkind=0; switch(kind){ 
	case 1: ball(105,6,3); break; case 2: for(i=0;i<9;i++) vert(ship[i][0],ship[i][1],ship[i][2],0,0,0); for(i=0;i<12;i++) add_quad(shipf[i][0],shipf[i][1],shipf[i][2],shipf[i][3]); add_quad(6,8,7,7); add_quad(5,7,8,8); break;
	case 3: torus(80,34,16,8,0); fkind=1; break; case 4: torus(80,22,22,6,34); fkind=1; break; case 5: ball(100,12,8); fkind=1; break;
	case 6: { /* cube of little squares, so the picture on it bends right */ static const s8 ax[6][9]={{1,0,0,0,1,0,0,0,-1},{-1,0,0,0,1,0,0,0,1},{0,0,1,0,1,0,1,0,0},{0,0,-1,0,1,0,-1,0,0},{1,0,0,0,0,1,0,1,0},{1,0,0,0,0,-1,0,-1,0}}; int k; for(f=0;f<6;f++){ const s8*m=ax[f]; k=nv; for(i=0;i<5;i++) for(j=0;j<5;j++){ int u=j*32-64,v=i*32-64; vert(m[0]*u+m[3]*v+m[6]*64,m[1]*u+m[4]*v+m[7]*64,m[2]*u+m[5]*v+m[8]*64,j*32,i*32,0); } for(i=0;i<4;i++) for(j=0;j<4;j++) add_quad(k+i*5+j,k+i*5+j+1,k+i*5+j+6,k+i*5+j+5); } fkind=2; break; }
	default: for(i=0;i<8;i++) vert(i&1?62:-62,i&2?62:-62,i&4?62:-62,0,0,0); add_quad(0,1,3,2); add_quad(5,4,6,7); add_quad(4,0,2,6); add_quad(1,5,7,3); add_quad(4,5,1,0); add_quad(2,3,7,6); } }
static void spin(u32 a,u32 b,int zoff,int cx,int cy,int zoom){ s32 sa=sn(a)>>3,ca=cs(a)>>3,sb=sn(b)>>3,cb=cs(b)>>3; int i,j,n=0; const s16*v=WV; V2*p=PV; static s16 zz[256]; 
	for(i=0;i<nv;i++,v+=6,p++){ s32 x=v[0],y=v[1],z=v[2],q=(x*ca-z*sa)>>8,w; z=(x*sa+z*ca)>>8; x=q; q=(y*cb-z*sb)>>8; z=(y*sb+z*cb)>>8; y=q; zz[i]=z; w=z+zoff; if(w<40)w=40; q=dv(zoom<<8,w); p->x=cx+(x*q>>8); p->y=cy+(y*q>>8); if(fkind==1){ x=v[3];y=v[4];z=v[5]; q=(x*ca-z*sa)>>8; z=(x*sa+z*ca)>>8; x=q; q=(y*cb-z*sb)>>8; y=q; /* how the surface leans picks the reflection */ w=128+((x*-60-y*96)>>7); if(w<4)w=4; if(w>251)w=251; p->c=w<<4; } else if(fkind==2){ p->c=(v[3]*125+128)>>3; p->d=(v[4]*125+128)>>3; } }
	for(i=0;i<nq;i++){ const u8*q=qi+i*4; const V2*A=PV+q[0],*B=PV+q[1],*D=PV+q[2],*E=PV+q[3]; s32 cr=(D->x-A->x)*(E->y-B->y)-(E->x-B->x)*(D->y-A->y); if(cr<=0) continue; { int z=zz[q[0]]+zz[q[1]]+zz[q[2]]+zz[q[3]]; for(j=n;j>0&&qz[j-1]<z;j--){ qz[j]=qz[j-1]; ord[j]=ord[j-1]; } qz[j]=z; ord[j]=i; n++; }
		if(!fkind){ /* one flat shade */ const s16*a=WV+q[0]*6,*b_=WV+q[1]*6,*c=WV+q[2]*6; s32 ux=b_[0]-a[0],uy=b_[1]-a[1],uz=b_[2]-a[2],wx=c[0]-a[0],wy=c[1]-a[1],wz=c[2]-a[2],nx=(uy*wz-uz*wy)>>6,ny=(uz*wx-ux*wz)>>6,nz=(ux*wy-uy*wx)>>6,l=isq(nx*nx+ny*ny+nz*nz)+1,t; t=(nx*ca-nz*sa)>>8; nz=(nx*sa+nz*ca)>>8; nx=t; t=(ny*cb-nz*sb)>>8; nz=(ny*sb+nz*cb)>>8; ny=t; t=-dv(nx*70+ny*80-nz*-60,l); t=26+(t*36>>7)+bright/6; if(t<4)t=4; if(t>63)t=63; FQ[i]=16+t; } } no=n; }
static void solid(int y0,int y1){ int i; const u8*tx=P.p[1]?ART:TEX; int add=P.p[1]?0:16; for(i=0;i<no;i++){ const u8*q=qi+ord[i]*4; V2 a=PV[q[0]],b=PV[q[1]],c=PV[q[2]],d=PV[q[3]]; if(!fkind) a.c=b.c=c.c=d.c=FQ[ord[i]]<<4; tri(&a,&b,&c,fkind,y0,y1,tx,add); if(q[3]!=q[2]) tri(&a,&c,&d,fkind,y0,y1,tx,add); } }
/* ---- once per scene ---- */
static void polar(void){ /* quarter screen: how far (low byte) and which way (high byte) */ int x,y; u16*w=T2; for(y=0;y<112;y++) for(x=0;x<160;x++){ int d=isq(((x*2+1)*(x*2+1)+(y*2+1)*(y*2+1))),a=atn(y*2+1,x*2+1); d>>=1; if(d>255)d=255; if(a>255)a=255; *w++=a<<8|d; } }
void fx_init(const FxParm*p){ int i,x,y; P=*p; fxid=P.id; for(i=0;i<256;i++) dim[i]=i<16?i:i<80?128+((i-16)>>2):i<128?144+((i-80)>>2):i>=160?1:i; if(!fxid) for(i=0;i<256;i++) dim[i]=i; for(i=0;i<256;i++){ int v=i<128?i:255-i; lut[i]=16+(v>>1); } for(i=0;i<24;i++) g[i]=0; rnd=77777; bright=kickv=0;
	switch(fxid){
	case 2: { u8*f=WORK; u16*w=T2; for(y=0;y<112;y++) for(x=0;x<160;x++){ int d=isq((x*2+1)*(x*2+1)+(y*2+1)*(y*2+1)),a=atn(y*2+1,x*2+1)>>1,k; k=dv(42000,d+1); if(a>127)a=127; *w++=(k&127)<<7|a; k=dv(3400,d+1); *f++=k>63?63:k; } for(y=0;y<64;y++) for(x=0;x<64;x++) fogt[y][x]=x>y?16+x-y:16; break; }
	case 4: case 20: for(i=0;i<320;i++){ int h=(S(i*3+P.p[3])*5+S(i*7+40)*3+S(i*2+90)*6+S(i*17)+S(i*29))/100+9; TEX2[i]=h<0?0:h; } for(i=0;i<160;i++){ TEX2[512+i*2]=rn()&255; TEX2[513+i*2]=rn()%110; } break;
	case 5: for(y=0;y<128;y++) for(x=0;x<128;x++){ int h=TEX[y<<7|x],n=TEX[y<<7|((x+1)&127)],m=TEX[((y+1)&127)<<7|x],c=(h*3>>2)+(h-n)*5+(h-m)*3+6; TEX2[y<<7|x]=c<2?2:c>63?63:c; } break;
	case 6: model(P.p[0]); chrome=WORK+20000; for(i=0;i<256;i++) chrome[i]=16+i/4; break;
	case 13: model(P.p[0]?P.p[0]:3); chrome=WORK+20000; for(i=0;i<256;i++){ int v=i<118?70-i*46/118:i<132?8+(i-118)*2:i<200?34+(i-132)*29/68:63-(i-200)*20/56; if(P.p[2]) v=i>>2; if(v<0)v=0; if(v>63)v=63; chrome[255-i]=16+v; } break;
	case 19: model(6); break;
	case 7: { u16*w=(u16*)WORK; for(i=0;i<600*3;i++) w[i]=rn(); break; }
	case 8: { u8*w=WORK; for(i=0;i<1024;i++){ int q=2000/(i*4+16); w[i]=q>125?125:q; } for(;i<6000;i++) w[i]=0; for(i=0;i<256;i++) lut[i]=i<44?80+i:i<50?16+50-(i-44)*4:i>180?79:16+16+(i-50)*47/130; break; }
	case 14: { u16*w=T2; static const s16 nr[3][2]={{-8192,14189},{-14189,8192},{-11585,11585}}; int k=P.p[2]; for(y=0;y<112;y++) for(x=0;x<160;x++){ s32 X=x*16+8,Y=y*16+8,q; if(k!=1){ q=(X*nr[1][0]+Y*nr[1][1])>>14; if(q>0){ X-=2*q*nr[1][0]>>14; Y-=2*q*nr[1][1]>>14; } if(Y<0)Y=-Y; q=(X*nr[1][0]+Y*nr[1][1])>>14; if(q>0){ X-=2*q*nr[1][0]>>14; Y-=2*q*nr[1][1]>>14; } if(Y<0)Y=-Y; } else { if(Y>X){ q=X;X=Y;Y=q; } } *w++=((Y*3>>6)&127)<<7|((X*3>>6)&127); } break; }
	case 15: polar(); { u8*w=WORK; for(i=0;i<512;i++){ int d=i-256,v; if(d>=0) v=63-d*3/2; else v=54+d*2; if(d<0&&v<0) v=0; w[i]=v<0?0:v; } } break;
	case 16: { u16*w=(u16*)WORK; u8*l=TEX2; for(y=0;y<90;y++) for(x=0;x<90;x++){ int r2=x*x+y*y+x+y; if(r2>=8100){ *w++=0xFFFF; continue; } { int z=isq((8100-r2)<<4)>>2,q=isq((8100-y*y)<<4)>>2,lo=atn(x*4+2,z*4+1)>>2,la=atn(y*4+2,q*4+1)>>2; (void)q; *w++=la<<7|lo; } } for(y=-90;y<90;y++) for(x=-90;x<90;x++){ int r2=x*x+y*y+x+y,v=0; if(r2<8100){ int z=isq((8100-r2)<<4)>>2; v=(z*52-x*50-y*54)/90; v=v<4?4:v>78?78:v; } *l++=v; } for(i=0;i<200;i++) ((u16*)(TEX2+32400))[i]=rn(); break; }
	case 17: { u8*w=WORK; for(i=0;i<160*116;i++) w[i]=0; break; }
	case 18: { u8*w=WORK; /* made-up letters: mirrored strokes, 8x8 */ for(i=0;i<64;i++){ int m=rn()&3; for(y=0;y<8;y++){ int b=0; for(x=0;x<4;x++) if((rn()&7)<((y==0||y==6)?5:x==1||x==2?3:4)) b|=8>>x; if(y==7) b=0; b=(m==0)?(b<<4|((b&1)<<3|(b&2)<<1|(b&4)>>1|(b&8)>>3))&0x7E:(b<<3|b>>1)&0x7C; for(x=0;x<4;x++) *w++=((b>>(7-x*2))&1)<<1|((b>>(6-x*2))&1); } } for(i=0;i<1120;i++) WORK[2048+i]=rn()&63; for(i=0;i<40;i++){ WORK[3200+i]=rn()&255; WORK[3240+i]=2+(rn()&3); } break; }
	case 12: { u8*w=WORK; for(i=0;i<1024;i++){ int n=rn()%100; w[i]=n<8?0:n<50?34+rn()%40:n<86?70+rn()%60:130+rn()%90; } for(y=0;y<64;y++) for(x=0;x<64;x++){ int wx=x&3,wy=y&7,q=((x>>2)*7+(y>>3)*13)^((x>>2)*(y>>3)*5),lit; lit=(q^(q>>3))%10; w[1024+(x<<6|y)]=(wx==0||wy<2||wy==7)?0:lit<4?60:lit<6?36:9; } { int d,f,v; for(d=0;d<2;d++) for(f=0;f<32;f++) for(v=0;v<64;v++){ int c=v>30?v-f*3/2:v?v-f/4:d?5-f/8:8-f/6; if(!d&&v>30)c+=3; ktab[d][f][v]=16+(c<1?1:c>63?63:c); } } break; }
	case 21: for(i=0;i<24*44;i++) WORK[i]=0; break; } }
int fx_two(void){ return fxid==5||fxid==12||fxid==21; } /* made in columns: panels need both halves finished */
/* ---- once per picture, by the master ---- */
void fx_frame(u32 t){ int k=vu[0]>vu[1]?vu[0]:vu[1],i,on=vu[6]|vu[7]; kickv=k>kickv?k:kickv>6?kickv-6:0; bright=(bright*3+vu[7])>>2; g[0]=t; for(i=0;i<8;i++){ int v=on?vu[i]:40+((S(t*2+i*37)+S(t*3+i*61))>>3); lev[i]=v>lev[i]?(lev[i]+v*3)>>2:lev[i]>3?lev[i]-3:0; if(lev[i]>127)lev[i]=127; }
	switch(fxid){
	case 1: { s32 z=(300+(sn(t*4)>>4)+(P.p[2]?sn(t*2)>>3:0)-kickv)*3/4; if(z<60)z=60; g[1]=(cs(t*(P.p[1]?8:4))>>4)*z; g[2]=(sn(t*(P.p[1]?8:4))>>4)*z; g[3]=t<<14; g[4]=(t<<13)+(sn(t*8)<<11); break; }
	case 2: g[1]=t*2+(kickv>>2); g[2]=t>>1; break;
	case 3: g[1]=t; g[2]=(t*3)>>1; g[3]=t*2; g[4]=S(t>>1); g[5]=C(t>>2); break;
	case 4: g[1]=t<<(P.p[2]?6:5); g[2]=sn(t*4)>>1; g[3]=30+(kickv>>3); break;
	case 5: g[1]=t<<13; g[2]=sn(t*4)>>5; g[3]=100+(sn(t*7)>>7); if(!rec[0]||1){ s32 z=0x40000,d=0x5800; for(i=0;i<34;i++){ rec[i]=z; shd[i]=i<8?0:(i-8)*2; z+=d; d+=d>>3; d-=d>>6; } } break;
	case 6: spin(t*18,t*13,P.p[0]==2?300:270-(kickv>>1),160,112,230); break;
	case 13: spin(t*(P.p[1]?22:15),t*11+600,290-(kickv>>1),160,112,300); break;
	case 19: spin(t*13,(sn(t*9)>>2)+3700,250-(kickv>>1),160,112,240); break;
	case 8: for(i=0;i<4;i++){ g[2+i*2]=80+((sn(t*(i+2)*5+i*1100)*(50+bright/8))>>11); g[3+i*2]=56+((cs(t*(5-i)*5+i*800)*40)>>11); for(k=0;k<161;k++){ int e=k-g[2+i*2]; ((u16*)TEX2)[k*4+i]=e*e>>4; } } break;
	case 9: for(i=0;i<16;i++){ int v=vu[(i*5)&7]*(12+(S(i*37+t*3)>>5))>>4; if(!on) v=(100+S(i*18+t*2))>>1; g[2+i]=v>g[2+i]?v:g[2+i]-((g[2+i]-v)>>3)-1; if(g[2+i]<2)g[2+i]=2; if(g[2+i]>150)g[2+i]=150; } break;
	case 11: g[1]=t; g[2]=S(t>>1)+bright; break;
	case 12: g[1]=t<<10; g[2]=(sn(t*3)>>4)+1024; g[3]=62+(sn(t*5)>>6); g[4]=(s32)(sn(t*2)*8)+0x8000; break;
	case 14: g[1]=((64+(sn(t*7)>>5)+(kickv>>4))&127)<<7|((64+(cs(t*5)>>5))&127); g[2]=t*2+(bright>>1); break;
	case 15: { for(i=0;i<256;i++){ int q=(i*7),a=q>>8,f=q&255,v=(lev[a]*(256-f)+lev[(a+1)&7]*f)>>8; lut[i]=26+(kickv>>4)+(v*3>>2)+(S(i*4+t*4)>>5); } g[1]=t*3; break; }
	case 16: g[1]=t>>1; break;
	case 17: { u8*w=WORK+160*112; for(i=0;i<160;i++){ int b=lev[(i/20)&7]; int v=(rn()&127)+(b>>1)+40+(kickv>>2); if((rn()&7)<2) v=0; w[i]=w[i+160]=w[i+320]=v>255?255:v; } break; }
	case 18: { u8*w=WORK; for(i=0;i<40;i++) w[3200+i]=w[3200+i]+((t&1)?w[3240+i]>>1:w[3240+i]-1); for(i=0;i<16+(bright>>2);i++) w[2048+rn()%1120]=rn()&63; break; }
	case 20: g[1]=t; break;
	case 21: { static u32 last; int n; if((t>>2)!=last){ last=t>>2; for(n=23*44-1;n>=0;n--) WORK[n+44]=WORK[n]; for(i=0;i<41;i++){ int c=i<20?20-i:i-20,q=c*90,a=q>>8,f=q&255,v=(lev[a&7]*(256-f)+lev[(a+1)&7]*f)>>8; v=v*(24-c)/20; v+=(rn()&15)*v>>6; WORK[i]=v>110?110:v; } WORK[41]=WORK[42]=WORK[43]=0; } break; } } }
#define NI static __attribute__((noinline))
#define ARGS u32 t,int y0,int y1,u16*lb
/* u: whole part in bits 16-22, v: in bits 23-29, so both come down with one 16-bit shift */
NI void rrow(const u8*s,u16*o,u32 u,u32 v,s32 ua,s32 va,s32 ub,s32 vb,u32 add){ int n=160; const u32 mv=0x3F80; do{ u32 c,d; c=s[((v>>16)&mv)|((u>>16)&127)]; u+=ua; v+=va; d=s[((v>>16)&mv)|((u>>16)&127)]; u+=ub; v+=vb; *o++=((c<<8)|d)+add; }while(--n); }
NI void e1(ARGS){ const u8*s=P.p[0]?ART:TEX; s32 du=g[1]<<1,dv_=g[2]<<1; u32 add=P.p[0]?0:0x1010; int y; for(y=y0;y<y1;y++){ /* a small shifting pattern softens the big dots of the picture */ s32 j=(y&1)?0x5000:-0x5000,q=(y&1)?0x9000:0x3000; s32 u=g[3]-160*du-(y-112)*dv_+q,v=g[4]-160*dv_+(y-112)*du+q; rrow(s,lb,u,(u32)v<<7,du+j,(u32)(dv_+j)<<7,du-j,(u32)(dv_-j)<<7,add); out(y,lb); } }
NI void trow(const u8*s,const u16*w,const u8*f,u8*l,u8*r,u32 of,u32 fr){ int n=80; const u32 m=0x3FFF; do{ const u8*k=fogt[*f]; u32 e=*w++^fr; f+=2; *--l=k[s[(e+of)&m]]; *r++=k[s[((e^127)+of)&m]]; e=*w++^fr; *--l=k[s[(e+of)&m]]; *r++=k[s[((e^127)+of)&m]]; }while(--n); }
NI void e2(ARGS){ u32 of=((g[1]&127)<<7)+(g[2]&127); int y; for(y=y0;y<y1;y++){ int yy=y<112?111-y:y-112; trow(TEX,T2+yy*160,WORK+yy*160,(u8*)lb+160,(u8*)lb+160,of,y<112?0:127); out(y,lb); } }
NI void e3(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { int m=P.p[0]+1; for(y=y0;y<y1;y++){ int a=S((y>>1)*m+g[1])+C(y-g[2]),q=y*(m+1)/2+g[3],e=(y*(256+g[4]))>>9,pv; o=lb; pv=lut[(a+S(q)+S(e)+bright)&255]; { int k=256+g[5]; s32 kk=0; for(x=1;x<=160;x++){ int n; kk+=k; n=lut[(a+S(x*m+q)+S((kk>>8)+e)+bright)&255]; *o++=pv<<8|((pv+n+(y&1))>>1); pv=n; } } out(y,lb); } break; } }while(0); }
NI void e4(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { int hz=118; for(y=y0;y<y1;y++){ if(y<hz){ int r=54,dy=y-72,mh=hz-y; fillw(lb,grad(y,(80<<4)+(y*47*16)/hz)); if(!P.p[2]||1){ int i; for(i=0;i<110;i++) if(TEX2[513+i*2]==y&&y<96) b[(TEX2[512+i*2]+(i&1)*64)%320]=((i*7+(t>>3))&15)<3?79:60-(y>>1); }
				if(dy>-r&&dy<r){ int half=isq((r*r-dy*dy)*16),c=16+63-((dy+r)*52)/(2*r),cut=dy>0&&((dy*8+(int)t)%88)<(dy>>1)+6,l,q; half=half>>2; l=160-half; q=160+half; if(!cut){ u32 k=DUP(c),k2=(c-1)<<8|c; if((y&1)) k=k2; if(l&1) b[l++]=c; for(x=l;x<q;x+=2) *(u16*)(b+x)=k; } else if(dy>0){ b[l]=b[q]=c-14; } }
				if(!P.p[1]&&mh<34){ for(x=0;x<320;x++) if(TEX2[x]>=mh) b[x]=TEX2[x]==mh?80+40:80+(mh>>3); } if(mh<4) for(x=mh&1;x<320;x+=2) b[x]=16+40-mh*8; }
			else { int d=y-hz+2,z=dv(61000,d),i,fog=d>80?63:d*63/80,hg; static u8 vt[2][129]; u8*vl=vt[(u32)lb>>9&1]; s32 du=dv(z*10,24),u,fz=(z*3+g[1]*8)&2047,wz=z/d*4+90; du=(z*140)>>7; hg=fz>1024?2047-fz:fz; hg=hg<wz?63:hg<wz*3?63-dv((hg-wz)*50,wz*2):0; if(wz>900) hg=30; for(i=0;i<128;i++){ int q=i<64?i:127-i,v; v=63-q*(d>40?9:6); if(v<hg)v=hg; v=(v*fog>>6)+(g[3]>>3); vl[i]=16+(v<4?4:v>63?63:v); } u=(-160*du)+(g[2]<<7); for(x=0;x<320;x++){ b[x]=vl[(u>>9)&127]; u+=du; } }
			out(y,lb); } break; } }while(0); }
#define LST 34
NI u8* lcol(int dir,const s32*lp,const s32*zz,const s32*vz,u8*c,int hz,int gu){ int bot=224,k; const u8*T=TEX,*T_=TEX2; const u8*sh=shd; for(k=0;k<LST;k++){ int i=((vz[k])&0x3F80)|((((dir*zz[k])>>9)+gu)&127); int sc=hz-(((T[i]*2-150)*lp[k])>>12); if(sc<bot){ int w=T_[i]-sh[k]; if(sc<14)sc=14; w=w<0?16:16+w; do{ *c=w; c-=320; }while(--bot>sc); if(bot<=14) break; } } return c; }
NI void e5(ARGS){ int x0=y0*320/224,x1=y1*320/224,k,x; s32 lp[LST],zz[LST],vz[LST]; for(k=0;k<LST;k++){ lp[k]=dv(1<<21,(rec[k]>>10)+1); zz[k]=(rec[k]>>9)*205>>10; vz[k]=(rec[k]+g[1])>>9; } for(x=x0;x<x1;x++){ u8*c=lcol(x-160,lp,zz,vz,PXL(223)+x,g[3]-60,g[2]+64); int bot=(int)((c-x-(u8*)(FB+256))/320); for(;bot>=0;bot--){ *c=80+(bot*47>>8)+(((x^bot)&1)&&(bot*47&255)>128); c-=320; } } }
NI void e6(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { int cy=112; for(y=y0;y<y1;y++){ u32*l=(u32*)PXL(y),v; int i,q=y<cy?cy-y:y-cy; v=grad(y,(80<<4)+(fxid==13?620-q*5:y*3)); for(i=0;i<20;i++){ l[0]=v;l[1]=v;l[2]=v;l[3]=v;l+=4; } } solid(y0,y1); break; } }while(0); }
NI void e7(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { const u16*w=(const u16*)WORK; int i,warp=P.p[0]; for(y=y0;y<y1;y++){ u32*l=(u32*)PXL(y),v=grad(y,(80<<4)+(y<112?112-y:y-112)*(warp?4:2)); for(i=0;i<20;i++){ l[0]=v;l[1]=v;l[2]=v;l[3]=v;l+=4; } }
			for(i=0;i<560;i++,w+=3){ int z=((int)w[2]-(int)t*(warp?500:170))>>5&2047,wx=((int)(s16)w[0]>>5)*70,wy=((int)(s16)w[1]>>5)*52,sx,sy,c,q; if(z<40) continue; q=dv(1<<16,z); sx=160+(wx*q>>18); sy=112+(wy*q>>18); if(sx<1||sx>317||sy<0||sy>223) continue; c=79-(z>>5)+(bright>>4); if(c<22)c=22; if(c>79)c=79;
				if(warp&&z<1100){ int z2=z+70+(kickv),q2=dv(1<<16,z2),ex=160+(wx*q2>>18),ey=112+(wy*q2>>18),n,dx=sx-ex,dy=sy-ey,m=dx<0?-dx:dx,k; k=dy<0?-dy:dy; if(k>m)m=k; if(m){ s32 fx=ex<<16,fy=ey<<16; dx=dv(dx<<16,m); dy=dv(dy<<16,m); for(n=0;n<=m;n++){ int Y=fy>>16; if(Y>=y0&&Y<y1&&(u32)(fx>>16)<320) PXL(Y)[fx>>16]=c-((m-n)*26)/(m+1)<20?20:c-((m-n)*26)/(m+1); fx+=dx; fy+=dy; } continue; } }
				if(sy>=y0&&sy<y1){ u8*p=PXL(sy)+sx; p[0]=c; if(z<900) p[1]=c; if(z<330){ p[-1]=c-14; p[2]=c-14; } } if(z<900&&sy+1>=y0&&sy+1<y1){ u8*p=PXL(sy+1)+sx; p[0]=c; p[1]=c; } if(z<330&&sy>y0&&sy-1<y1){ u8*p=PXL(sy-1)+sx; p[0]=p[1]=c-14; } } break; } }while(0); }
NI void brow(int yy,u8*d){ const u8*w=WORK; const u16*tq=(const u16*)TEX2; int i,n=161; const u8*r[4]; for(i=0;i<4;i++){ s32 h=yy-g[3+i*2]; r[i]=w+(h*h>>4); } { const u8*a=r[0],*b=r[1],*c=r[2],*f=r[3]; do{ u32 v=a[*tq++]; v+=b[*tq++]; v+=c[*tq++]; v+=f[*tq++]; *d++=v>250?250:v; }while(--n); } }
NI void bexp(const u8*A,const u8*B,u16*o){ int n=160,v=(*A+++*B++)>>1; const u8*L=lut; u32 lv=L[v]<<8; do{ int m=(*A+++*B++)>>1; *o++=lv|L[(v+m)>>1]; v=m; lv=L[m]<<8; }while(--n); }
NI void e8(ARGS){ u8 ra[162],rb[162],*A=ra,*B=rb,*q; int y=y0&~1,yy=y>>1; brow(yy,A); for(;y<y1;y+=2){ brow(++yy,B); if(y>=y0){ bexp(A,A,lb); out(y,lb); } if(y+1<y1){ bexp(A,B,lb); out(y+1,lb); } q=A;A=B;B=q; } }
NI void e9(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ for(y=y0;y<y1;y++){ int up=y<168,lv=up?168-y:(y-168)*2,x2; u32 bg=grad(y,(80<<4)+(up?(y*36*16)/168:(224-y)*8)); fillw(lb,bg); for(x=0,x2=4;x<16;x++,x2+=20){ int hgt=g[2+x]; if(lv<=hgt&&(lv%5)){ int c=16+18+(lv*45)/150; u16*p=(u16*)(b+x2); if(!up) c=16+(c-16)/3; p[0]=(c+6>79?79:c+6)<<8|c; p[1]=p[2]=p[3]=p[4]=DUP(c); p[5]=c<<8|(c-3>16?c-3:16); p[6]=DUP(c>26?c-10:16); if(hgt-lv<3&&up) p[0]=p[1]=p[2]=p[3]=p[4]=p[5]=0x4F4F; } } out(y,lb); } break; }while(0); }
NI void e10(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { const u8*s=P.p[0]?ART:TEX; int k=2+(bright>>4)+(kickv>>5); u32 add=P.p[0]?0:0x1010; for(y=y0;y<y1;y++){ int sy=((y*146+(y&1)*110)>>8)+((sn(y*32+t*48)*k)>>11),dx=(sn(y*48+t*32)*k)>>3; const u8*l; s32 u; if(sy<0)sy=0; if(sy>127)sy=127; l=s+(sy<<7); o=lb; u=dx+((y&1)?170:40); { int j=(y&1)?-60:120; for(x=0;x<160;x++){ u32 c=l[(u>>8)&127],d=l[((u+102+j)>>8)&127]; *o++=(c<<8|d)+add; u+=205; } } out(y,lb); } break; } }while(0); }
NI void e11(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ for(y=y0;y<y1;y++){ int tw=t*32+((sn(y*16+t*16)*(g[2]>>1))>>6),i,cx=160+(sn(y*8+t*16)>>6); fillw(lb,grad(y,(80<<4)+y*3)); for(i=0;i<4;i++){ int a=cx+(sn(tw+i*1024)*88>>11),e=cx+(sn(tw+i*1024+1024)*88>>11); if(a<e){ int n=e-a,c=20+(n*(((y+(i<<4))&31)<2?20:56))/126,st=dv(128<<16,n); s32 u=0; if(c>79)c=79; for(x=a;x<e;x++){ int q=TEX2[0]*0+((u>>16)&127); q=(q<4||q>123)?c-14:((q>>4)^(y>>4))&1?c:c-7; b[x]=q<16?16:q; u+=st; } } } out(y,lb); } break; }while(0); }
/* streets and towers: each screen column walks the city grid outwards, nearest first */
NI u8* wall(u8*c,int n,s32 vv,s32 sv,const u8*tx,const u8*k){ do{ *c=k[tx[(vv>>11)&63]]; c-=320; vv+=sv; }while(--n); return c; }
NI u8* road(u8*c,int n,u32 a){ do{ *c=a; c-=320; }while(--n); return c; }
NI void e12(ARGS){ int x0=y0*320/224,x1=y1*320/224,hz=100,x; s32 px=g[4],pz=g[1],eye=g[3],sa=sn(g[2]-1024)>>3,ca=cs(g[2]-1024)>>3; const u8*map=WORK; u8(*kt)[32][64]=ktab; for(x=x0;x<x1;x++){ s32 rx,rz,dx,dz,sx,sz,q; int cx=px>>16,cz=pz>>16,stx,stz,bot=224,n,side=0; u8*c=PXL(223)+x; q=(x-160)*13>>3; rx=(q*ca+256*sa)>>8; rz=(256*ca-q*sa)>>8; if(!rx)rx=1; if(!rz)rz=1;
	dx=dv(1<<20,rx<0?-rx:rx); dz=dv(1<<20,rz<0?-rz:rz); if(rx<0){ stx=-1; sx=((px&0xFFFF)>>4)*(dx>>4)>>8; } else { stx=1; sx=((0x10000-(px&0xFFFF))>>4)*(dx>>4)>>8; } if(rz<0){ stz=-1; sz=((pz&0xFFFF)>>4)*(dz>>4)>>8; } else { stz=1; sz=((0x10000-(pz&0xFFFF))>>4)*(dz>>4)>>8; }
	for(n=0;n<12&&bot>4;n++){ s32 d; int h,top,base,u,b0; if(sx<sz){ d=sx; sx+=dx; cx+=stx; side=0; } else { d=sz; sz+=dz; cz+=stz; side=1; } if(d<260)d=260; q=dv(1<<21,d); b0=hz+(eye*q>>8); base=b0>224?224:b0;
		if(base<bot){ int st=!(cx&1)?0:1; c=road(c,bot-base,16+(st?9-(n>>1):4)+((x^n)&1)); if(st&&n<7) c[320]=16+40-n*4; bot=base; }
		h=((cx&1)&&(cz&3))?map[(cz&31)<<5|(cx&31)]:0; if(!h) continue; top=hz-((h-eye)*q>>8); if(top<0)top=0; if(top>=bot) continue;
		{ s32 hit=side?px+rx*(d>>4):pz+rz*(d>>4),sv=dv(1<<19,q),vv; u=(hit>>11)&31; vv=(b0-bot)*sv; if(vv<0)vv=0; { const u8*tx=map+1024+((((cx*5+cz*11)&3)*8+u)<<6); if(u==0||u==31){ c=road(c,bot-top,16+(n<8?14-n:5)); } else c=wall(c,bot-top,vv,sv,tx,kt[side][n<<1]); } bot=top; if(n<11) c[320]=16+60-n*4; } }
	for(;bot>0;){ bot--; *c=80+(bot*47>hz*47?47:bot*47/hz)+((x^bot)&1); if(*c>127)*c=127; c-=320; } } }
NI void krow(const u16*w,u8*l,u8*r,const u8*s,u32 of,const u8*k){ int n=160; if(k) do{ u32 c=k[s[(*w+++of)&0x3FFF]]; *--l=c; *r++=c; }while(--n); else do{ u32 c=s[(*w+++of)&0x3FFF]; *--l=c; *r++=c; }while(--n); }
NI void e14(ARGS){ int y,i,k; u8 kt[64]; for(i=0;i<64;i++) kt[i]=lut[(i*3+g[2])&255]; for(y=y0>>1;y<y1>>1;y++) for(k=0;k<2;k++){ if(!k||ui_on) krow(T2+(111-y)*160,(u8*)lb+160,(u8*)lb+160,P.p[0]?ART:TEX,g[1],P.p[0]?0:kt); out(k?223-y:y,lb); } }
NI void ring(const u16*w,u8*l,u8*r,const u8*ct){ int n=160; const u8*ed=lut,*gl=WORK+256; do{ int e=*w++,d=(e&255)-ed[e>>8],c; if(d<-6) c=ct[(e&255)>>1]; else { c=gl[d]; c=c<3?80+((e&255)>>4)+(e>>13&1):c+16; } *--l=c; *r++=c; }while(--n); }
NI void e15(ARGS){ int y,i,k; u8 ct[128]; for(i=0;i<128;i++){ k=(i*8-g[1])&63; ct[i]=80+(k<12?42-k*3:6); } for(y=y0>>1;y<y1>>1;y++) for(k=0;k<2;k++){ if(!k||ui_on) ring(T2+(111-y)*160,(u8*)lb+160,(u8*)lb+160,ct); out(k?223-y:y,lb); } }
/* half a row of the ball each way from the middle */
NI void prow(const u16*m,const u8*h,u8*b,const u8*s,u32 rot,int fl){ int n=90; const u8*hl=h; u8*bl=b; do{ u32 e=*m++,la,c; if(e==0xFFFF) return; la=e>>7; la=(fl?63-la:64+la)<<7; e&=127; c=(u32)(s[la|((64+e+rot)&127)]*(u32)*h++)>>6; *b++=16+(c>63?63:c); c=(u32)(s[la|((63-e+rot)&127)]*(u32)*--hl)>>6; *--bl=16+(c>63?63:c); }while(--n); }
NI void prowa(const u16*m,const u8*h,u8*b,const u8*s,u32 rot,int fl){ int n=90; const u8*hl=h; u8*bl=b; do{ u32 e=*m++,la,k; if(e==0xFFFF) return; la=e>>7; la=(fl?63-la:64+la)<<7; e&=127; k=*h++; *b++=k<16&&(((u32)b^fl)&1||k<9)?16:s[la|((64+e+rot)&127)]; k=*--hl; --bl; *bl=k<16&&(((u32)bl^fl)&1||k<9)?16:s[la|((63-e+rot)&127)]; }while(--n); }
NI void e16(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { const u8*s=P.p[0]?ART:TEX,*l=TEX2; const u16*st=(const u16*)(TEX2+32400); int cy=112+(P.p[1]?0:0),rot=g[1]&127; for(y=y0;y<y1;y++){ int yy=y-cy,i,ay=yy<0?-yy-1:yy; fillw(lb,grad(y,(80<<4)+(y*2))); for(i=0;i<100;i++) if(st[i]%224==y) b[(st[i+100]+(i&1)*0)%320]=((st[i+100]>>9)+(t>>4)&15)<4?78:52; if(ay<97){ int ha=isq((97*97-ay*ay)*4)>>1,hb=ay<89?isq((89*89-ay*ay)*4)>>1:0,q,v,k; for(i=hb;i<ha;i++){ q=i*i+ay*ay; v=(9409-q)>>5; for(k=0;k<2;k++){ int X=k?160+i:159-i,z=(X-160)+yy,w=v-(z>-40?(z+40)>>1:0); if(w>0&&(w>22||((X^y)&1))) b[X]=16+14+w; } } }
				if(ay<90){ const u16*m=(const u16*)WORK+ay*90; const u8*h=l+(yy+90)*180; int fl=yy<0; (P.p[0]?prowa:prow)(m,h+90,b+160,s,rot,fl); }
				out(y,lb); } break; } }while(0); }
NI void e17(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { u8*w=WORK; int yy; for(yy=y0>>1;yy<(y1+1)>>1;yy++){ u8*p=w+yy*160,*n=p+160; int a=n[0],c=n[1],pv; for(x=1;x<159;x++){ int e=n[x+1],v=(a+c+e+n[x+160])>>2; a=c; c=e; v-=(x^yy)&1; p[x]=v<0?0:v; } p[0]=p[1]; p[159]=p[158];
			for(y=yy*2;y<yy*2+2;y++){ if(y<y0||y>=y1) continue; o=lb; if(y&1){ pv=(p[0]+n[0])>>1; for(x=0;x<160;x++){ int v=(p[x+(x<159)]+n[x+(x<159)])>>1; *o++=(80+0,(16+(pv>>2))<<8|(16+((pv+v)>>3))); pv=v; } } else { pv=p[0]; for(x=0;x<160;x++){ int v=p[x+(x<159)]; *o++=(16+(pv>>2))<<8|(16+((pv+v)>>3)); pv=v; } } out(y,lb); } } break; } }while(0); }
NI void e18(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { const u8*w=WORK; for(y=y0;y<y1;y++){ int r=y>>3,q=y&7; const u8*ge=w+2048+r*40,*hd=w+3200; u32*l=(u32*)lb; (void)l; o=lb; for(x=0;x<40;x++){ int d=(hd[x]-r*4)&255,c; const u8*gp; if(d>=112){ u32 z=80*0x0101+((x+r)&1?0:0); o[0]=o[1]=o[2]=o[3]=z; o+=4; continue; } c=d<4?79:d<8?72:16+52-(d*46>>7); gp=w+(ge[x]<<5)+q*4; { static const u16 mk[4]={0,0x00FF,0xFF00,0xFFFF}; u32 cc=DUP(c),bg=0x5050; int i; if(d<14) bg=0x5454; for(i=0;i<4;i++){ u32 m=mk[*gp++]; *o++=(cc&m)|(bg&~m); } } } out(y,lb); } break; } }while(0); }
/* water: light from the sun breaks up along the waves of the texture */
NI void wave(u8*b,const u8*tx,u32 u,s32 du,int half){ int n=320,ax=160; s32 gl=0,st=dv(30<<8,half); do{ int s_=tx[(u>>10)&127],a=ax<0?-ax:ax; u+=du; ax--; a-=(s_-32)>>1; if(a<half){ int v=s_+34-((a<0?0:a)*st>>8); if(v>52){ *b++=v>90?79:v-11; continue; } } if(s_>52) *b+=6; b++; }while(--n); (void)gl; }
NI void e20(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { int hz=104; for(y=y0;y<y1;y++){ if(y<hz){ int r=46,dy=y-78; fillw(lb,grad(y,(80<<4)+(y*47*16)/hz)); if(y<70){ int i; for(i=0;i<110;i++) if(TEX2[513+i*2]==y) b[(TEX2[512+i*2]+(i&1)*64)%320]=66-(y>>1); } if(dy>-r&&dy<r){ int half=isq((r*r-dy*dy)*16)>>2,c=79-((dy+r)*40)/(2*r); for(x=(160-half)&~1;x<160+half;x+=2) *(u16*)(b+x)=(y&1)?DUP(c):(u32)(c-1)<<8|c; } if(hz-y<16){ for(x=0;x<320;x++) if((TEX2[x]>>1)>=hz-y) b[x]=80+3; } }
			else { int d=y-hz+1,q=dv(9000,d+6),w1=sn(q*20+t*22),w2=sn(q*34-t*31+700),k=(w1*3+w2*2)>>9; int ry=hz-d+(k*d>>5),half,c,i; s32 u,du; if(ry<0)ry=0; if(ry>hz-1)ry=hz-1; fillw(lb,grad(y,(80<<4)+(ry*40*16)/hz)); half=30+(d>>2); du=dv(26000,d+10); u=-160*du+(w1<<4); wave(b,TEX+(((q+(t>>3))&127)<<7),u,du,half); (void)c;(void)i; }
			out(y,lb); } break; } }while(0); }
NI void e21(ARGS){ int x,y; u16*o; u8*b=(u8*)lb; do{ { int x0=y0*320/224,x1=y1*320/224; const u8*w=WORK; int fr=(t&3); int rs[24],k0; for(k0=0;k0<24;k0++) rs[k0]=dv(160<<8,150-k0*3); for(x=x0;x<x1;x++){ int bot=224,k; u8*c=PXL(223)+x; for(k=0;k<24;k++){ int xx=((x-160)*rs[k]>>8)+160,q,h,base=210-k*6-((0*fr)>>1),y_; u32 cc; if(xx<0||xx>=320) h=0; else { q=xx>>3; h=(w[k*44+q]*(8-(xx&7))+w[k*44+q+1]*(xx&7))>>3; } y_=base-(h*(30-k)>>5); if(y_<2)y_=2; cc=79-k*2; if(y_<bot){ while(bot>y_+2){ bot--; *c=80+(k<6?2:k>>2); c-=320; } if(bot>y_){ bot--; *c=cc-18; c-=320; } if(bot>y_){ bot--; *c=cc; c-=320; } if(bot>=y_&&bot>0){ bot--; *c=cc; c-=320; } } } while(bot>0){ bot--; *c=80+(bot*20>>7); c-=320; } } break; } }while(0); }
void fx_part(ARGS){ static void(*const f[22])(ARGS)={0,e1,e2,e3,e4,e5,e6,e7,e8,e9,e10,e11,e12,e6,e14,e15,e16,e17,e18,e6,e20,e21}; if(fxid<22&&f[fxid]) f[fxid](t,y0,y1,lb); if(fxid==6||fxid==7||fxid==13||fxid==19) fx_post(y0,y1,lb); }
