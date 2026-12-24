/* Menu backgrounds and music visuals drawn by both SH-2s. 320x224, 256 colours: 16-79 ramp A, 80-127 ramp B, 160-255 cover art.
   Most effects draw 160 columns, two dots wide. TEX holds brightness 0-63. */
#include "sh.h"
#include "sintab.h"
u16 fxid; static FxParm P; static s32 g[24]; static u8 bright, kickv; 
#define S(a) (sintab[(a)&255])
#define C(a) (sintab[((a)+64)&255])
#define LINE(y) (FB+256+(y)*160)
#define DUP(c) ((u32)(c)*0x0101)
static u8 dim[256]; static u8 lut[256]; /* wave value to ramp A, there and back */
static s16 verts[14][3]; 
static u32 isq(u32 v){ u32 r=0,b=1u<<30; while(b>v) b>>=2; while(b){ if(v>=r+b){ v-=r+b; r=(r>>1)+b; } else r>>=1; b>>=2; } return r; }
static u8 atan8(s32 y,s32 x){ s32 a,ay=y<0?-y:y,ax=x<0?-x:x; if(!ax&&!ay) return 0; if(ax>=ay) a=(ay*32)/ax; else a=64-(ax*32)/ay; a=a+((a*(64-a))>>8)/2; if(x<0) a=128-a; if(y<0) a=-a; return (u8)a; }
void fx_init(const FxParm*p){ int i,x,y; P=*p; fxid=P.id; for(i=0;i<256;i++) dim[i]=i<16?i:i<80?128+((i-16)>>2):i<128?144+((i-80)>>2):i; for(i=0;i<256;i++){ int v=i<128?i:255-i; lut[i]=16+(v>>1); } for(i=0;i<24;i++) g[i]=0;
	if(fxid==2){ u8*w=WORK; for(y=0;y<112;y++) for(x=0;x<80;x++){ u32 d=isq((x*2+1)*(x*2+1)+(y+1)*(y+1)); *w++=atan8(y,x*2+1); *w++=d<3?255:3800/d>255?255:3800/d; } }
	if(fxid==8){ u8*w=WORK; for(i=0;i<8192;i++) w[i]=i<2?126:(u8)(2000/(i/2+14)>126?126:2000/(i/2+14)); }
	if(fxid==7){ u16*w=(u16*)WORK; u32 r=12345; for(i=0;i<400*3;i++){ r=r*1103515245+12345; w[i]=r>>16; } } }
static const s8 cube[8][3]={{-60,-60,-60},{60,-60,-60},{60,60,-60},{-60,60,-60},{-60,-60,60},{60,-60,60},{60,60,60},{-60,60,60}};
static const u8 cubef[6][4]={{0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{4,5,1,0},{3,2,6,7}};
static const s8 octa[6][3]={{0,-90,0},{90,0,0},{0,0,90},{-90,0,0},{0,0,-90},{0,90,0}};
static const u8 octaf[8][4]={{0,2,1,0},{0,3,2,0},{0,4,3,0},{0,1,4,0},{5,1,2,5},{5,2,3,5},{5,3,4,5},{5,4,1,5}};
static const s8 ship[7][3]={{0,0,110},{-80,10,-60},{80,10,-60},{0,-30,-50},{0,25,-40},{-30,5,-80},{30,5,-80}};
static const u8 shipf[8][4]={{0,3,1,0},{0,2,3,0},{0,1,4,0},{0,4,2,0},{3,5,1,3},{3,2,6,3},{5,6,4,5},{3,6,5,3}};
static struct { s16 x[4],y[4]; u8 col; s8 front; } face[24]; static int nface;
static void solid(u32 t,int cx,int cy,int kind,int zoff,int spin){ const s8(*v)[3]=kind==0?cube:kind==1?octa:ship; const u8(*f)[4]=kind==0?cubef:kind==1?octaf:shipf; int nv=kind==0?8:kind==1?6:7,nf=kind==0?6:8,i,k; static s16 px[8],py[8]; static s32 wx[8],wy[8],wz[8];
	s32 a=S(t+spin),b=C(t+spin),c=S((t*3>>2)+spin*2),d=C((t*3>>2)+spin*2);
	for(i=0;i<nv;i++){ s32 x=v[i][0],y=v[i][1],z=v[i][2],q; q=(x*b-z*a)>>7; z=(x*a+z*b)>>7; x=q; q=(y*d-z*c)>>7; z=(y*c+z*d)>>7; y=q; wx[i]=x; wy[i]=y; wz[i]=z; q=z+zoff; if(q<60)q=60; px[i]=cx+(x*110)/q; py[i]=cy+(y*220)/q; }
	for(i=0;i<nf&&nface<24;i++){ const u8*e=f[i]; s32 cr=(px[e[1]]-px[e[0]])*(py[e[2]]-py[e[0]])-(px[e[2]]-px[e[0]])*(py[e[1]]-py[e[0]]); s32 nx,ny,nz,l; if(cr<=0) continue; { s32 ax=wx[e[1]]-wx[e[0]],ay=wy[e[1]]-wy[e[0]],az=wz[e[1]]-wz[e[0]],bx=wx[e[2]]-wx[e[0]],by=wy[e[2]]-wy[e[0]],bz=wz[e[2]]-wz[e[0]]; nx=(ay*bz-az*by)>>6; ny=(az*bx-ax*bz)>>6; nz=(ax*by-ay*bx)>>6; } l=isq(nx*nx+ny*ny+nz*nz)+1; l=((nx*-60+ny*-70+nz*90)/l); l=30+(l*33>>7)+bright/6; if(l<4)l=4; if(l>63)l=63; for(k=0;k<4;k++){ face[nface].x[k]=px[e[k]]; face[nface].y[k]=py[e[k]]; } face[nface++].col=16+l; } }
static void poly(int n,int y0,int y1){ int i,k; for(i=0;i<n;i++){ s16*X=face[i].x,*Y=face[i].y; int top=Y[0],bot=Y[0],y; for(k=1;k<4;k++){ if(Y[k]<top)top=Y[k]; if(Y[k]>bot)bot=Y[k]; } if(top<y0)top=y0; if(bot>y1)bot=y1;
	for(y=top;y<bot;y++){ int l=9999,r=-9999; u16*o; u32 c=DUP(face[i].col); for(k=0;k<4;k++){ int j=(k+1)&3,ya=Y[k],yb=Y[j],xa=X[k],xb=X[j],x; if(ya==yb) continue; if(ya>yb){ x=ya;ya=yb;yb=x;x=xa;xa=xb;xb=x; } if(y<ya||y>=yb) continue; x=xa+(xb-xa)*(y-ya)/(yb-ya); if(x<l)l=x; if(x>r)r=x; } if(l<0)l=0; if(r>159)r=159; o=LINE(y)+l; for(;l<=r;l++) *o++=c; } } }
/* worked out once per picture, by the master */
void fx_frame(u32 t){ int k=vu[0]>vu[1]?vu[0]:vu[1],i; kickv=k>kickv?k:kickv>6?kickv-6:0; bright=(bright*3+vu[7])>>2; g[0]=t;
	switch(fxid){
	case 1: { s32 z=(300+S(t>>2)+(P.p[2]?S(t>>3)*2:0)-kickv)*3/2; if(z<90)z=90; g[1]=C(t>>(P.p[1]?1:2))*z; g[2]=S(t>>(P.p[1]?1:2))*z; g[3]=t<<11; g[4]=(t<<10)+(S(t>>1)<<12); break; }
	case 2: g[1]=t*2+(kickv>>2); g[2]=t>>1; g[3]=S(t>>1)>>4; break;
	case 3: g[1]=t; g[2]=(t*3)>>1; g[3]=t*2; g[4]=S(t>>1); g[5]=C(t>>2); break;
	case 4: g[1]=t<<(P.p[2]?9:8); g[2]=S(t>>2)*3; g[3]=30+(kickv>>4); break;
	case 5: g[1]=(t<<13); g[2]=S(t>>2)>>1; break;
	case 6: nface=0; if(P.p[0]==3){ for(i=0;i<4;i++) solid(t,28+i*35,112+(S(t+i*48)>>2),i&1,520-(vu[i]<<0),i*40); } else solid(t,80,112,P.p[0],240-(kickv>>1),0); break;
	case 8: for(i=0;i<4;i++){ g[2+i*2]=80+((S(t*(i+2)/3+i*70)*(50+bright/8))>>7); g[3+i*2]=56+((C(t*(5-i)/3+i*50)*40)>>7); } break;
	case 9: for(i=0;i<16;i++){ int v=vu[(i*5)&7]*(12+(S(i*37+t*3)>>5))>>4; if(!vu[6]&&!vu[7]) v=(100+S(i*18+t*2))>>1; g[2+i]=v>g[2+i]?v:g[2+i]-((g[2+i]-v)>>3)-1; if(g[2+i]<2)g[2+i]=2; if(g[2+i]>150)g[2+i]=150; } break;
	case 11: g[1]=t; g[2]=S(t>>1)+bright; break; } }
/* darkens the areas behind menu text (shades 128-155) */
void fx_boxes(int y0,int y1){ int i,y,x; if(!fxid||!dim[16]) return; for(i=0;i<4;i++){ int a=P.box[i][1]*8,b=a+P.box[i][3]*8,l=P.box[i][0]*4,w=P.box[i][2]*4; if(!w) continue; if(a<y0)a=y0; if(b>y1)b=y1; for(y=a;y<b;y++){ u16*o=LINE(y)+l; for(x=0;x<w;x++,o++){ u32 c=dim[*o&255]; *o=DUP(c); } } } }
static const u32 band[4]={0,0,0,0};
void fx_part(u32 t,int y0,int y1){ int x,y; u16*o; (void)band;
	switch(fxid){
	default: case 0: copy16(LINE(y0),BGIMG+y0*320,(y1-y0)*20); break;
	case 1: { const u8*s=P.p[0]?ART:TEX; s32 du=g[1],dv=g[2]; for(y=y0;y<y1;y++){ s32 u=g[3]*8-80*du-((y-112)>>0)*(dv>>1),v=g[4]*8-80*dv+((y-112)>>0)*(du>>1); o=LINE(y); if(P.p[0]) for(x=0;x<160;x++){ u32 c=s[((v>>9)&0x3F80)|((u>>16)&127)]; *o++=DUP(c); u+=du; v+=dv; } else for(x=0;x<160;x++){ u32 c=16+s[((v>>9)&0x3F80)|((u>>16)&127)]; *o++=DUP(c); u+=du; v+=dv; } } break; }
	case 2: for(y=y0;y<y1;y++){ int yy=y<112?111-y:y-112; const u8*w=WORK+yy*160,*q; const u8*s=TEX; int d0=g[1],a0=g[2]; o=LINE(y); q=w+158; for(x=0;x<80;x++,q-=2){ u32 d=q[1],a=y<112?128+q[0]:128-q[0]; s32 c=s[((d+d0)&127)<<7|((a+a0)&127)]; c-=d>>2; if(c<0)c=0; c+=16; *o++=DUP(c); } q=w; for(x=0;x<80;x++,q+=2){ u32 d=q[1],a=y<112?-q[0]:q[0]; s32 c=s[((d+d0)&127)<<7|((a+a0)&127)]; c-=d>>2; if(c<0)c=0; c+=16; *o++=DUP(c); } } break;
	case 3: { int m=P.p[0]+1; for(y=y0;y<y1;y++){ int a=S((y>>1)*m+g[1])+C(y-g[2]),b=y*(m+1)/2+g[3],e=(y*(256+g[4]))>>9; o=LINE(y); for(x=0;x<160;x++){ u32 v=a+S(x*m+b)+S((x*(256+g[5])>>8)+e); *o++=DUP(lut[(v+bright)&255]); } } break; }
	case 4: { int hz=118; for(y=y0;y<y1;y++){ o=LINE(y); if(y<hz){ int c=80+(y*47)/hz,r=52,dy=y-74; int half=dy>-r&&dy<r?isq(r*r-dy*dy)/2:0; int cut=dy>0&&((dy+(int)(t>>2))%11)<(dy>>3)+1; u32 sk=DUP(c),su=DUP(16+63-((dy+r)*58)/(2*r)); int mh=hz-y; for(x=0;x<160;x++){ int m=(S(x*5+P.p[3])+S(x*11+40)+S(x*3))/14+10-(P.p[1]?99:0); int in=x-80; if(m>mh) *o++=DUP(80+(mh&3)); else if(in<half&&in>-half&&!cut) *o++=su; else *o++=sk; } }
		else { int d=y-hz+2; s32 z=(60*256*8)/d; s32 du=z/20+1,fz=(z*4+g[1]*2)&2047,th=du+4,tr=(z*5)/d+20; int fog=d>79?63:d*63/80; u32 bg=DUP(16+(fog>>3)),ln=DUP(16+(fog>g[3]?fog:g[3])); int row=fz<tr&&tr<1500; s32 u=-80*du+(g[2]<<2)-(du>>1); for(x=0;x<160;x++){ *o++=(row||((u&2047)<th))?ln:bg; u+=du; } } } break; }
	case 5: { int x0=y0*160/224,x1=y1*160/224; s32 pz=g[1]; for(x=x0;x<x1;x++){ int bot=223,k; s32 z=0x38000,dz=0x7000; s32 dir=(x-80)*3+0; u16*c=LINE(223)+x; for(k=0;k<44&&bot>20;k++){ u32 u=(((dir*(z>>8))>>15)+g[2]+64)&127,v=((z+pz)>>16)&127; int hgt=TEX[v<<7|u]; int sc=60+((150-hgt*2)<<9)/((z>>10)+1); int sh=hgt+(k<8?0:-(k-8)); if(sh<0)sh=0; if(sc<20)sc=20; if(sc<bot){ u32 w=DUP(16+sh); while(bot>sc){ *c=w; c-=160; bot--; } } z+=dz; dz+=dz>>4; } /* sky */ while(bot>=0){ *c=DUP(80+(bot*47)/223); c-=160; bot--; } } break; }
	case 6: case 7: for(y=y0;y<y1;y++){ u32 c=DUP(80+((fxid==7?(y<112?112-y:y-112)*2:y)*40)/224); u32*l=(u32*)LINE(y); c|=c<<16; for(x=0;x<80;x++) *l++=c; } if(fxid==6) poly(nface,y0,y1);
		else { const u16*w=(const u16*)WORK; int i; for(i=0;i<380;i++,w+=3){ int z=(w[2]-(int)t*(P.p[0]?700:300))>>6&1023; int sx,sy,c; z+=24; sx=80+(((int)(s16)w[0]>>7)*64)/z; sy=112+(((int)(s16)w[1]>>7)*110)/z; if(sx<0||sx>158||sy<y0||sy>=y1) continue; c=79-(z>>5)*2+(bright>>4); if(c<20)c=20; if(c>79)c=79; o=LINE(sy)+sx; o[0]=DUP(c); if(z<350){ o[1]=DUP(c); if(z<180&&sy+1<y1){ o[160]=DUP(c); o[161]=DUP(c); } } } } break;
	case 8: { const u8*w=WORK; for(y=y0;y<y1;y++){ int yy=y>>1; s32 a[4],i; for(i=0;i<4;i++){ s32 d=yy-g[3+i*2]; a[i]=d*d; } o=LINE(y); for(x=0;x<160;x++){ s32 v=0,q; for(i=0;i<4;i++){ s32 d=x-g[2+i*2]; q=(d*d+a[i])>>1; if(q<8192) v+=w[q]; } if(v<44) v=80+v; else if((v=16+((v-44)>>1))>79) v=79; *o++=DUP(v); } } break; }
	case 9: for(y=y0;y<y1;y++){ u32 bg=DUP(80+(y<168?(y*36)/168:(224-y)/2)); o=LINE(y); for(x=0;x<16;x++){ int hgt=g[2+x],on=y<168?168-y<=hgt:(y-168)*2<=hgt,c; int lv=y<168?168-y:(y-168)*2; c=on&&(lv%6)?16+20+(lv*43)/150:0; if(c&&y>=168) c=16+(c-16)/3; o[0]=bg; o[1]=o[2]=o[3]=o[4]=o[5]=o[6]=o[7]=c?DUP(c):bg; o[8]=c?DUP(c>22?c-6:c):bg; o[9]=bg; o+=10; } } break;
	case 10: { const u8*s=P.p[0]?ART:TEX; int k=2+(bright>>4)+(kickv>>5),amp=P.p[0]?0:16; for(y=y0;y<y1;y++){ int sy=(y*146>>8)+((S(y*2+t*3)*k)>>7),dx=(S(y*3+t*2)*k)>>6; const u8*l; if(sy<0)sy=0; if(sy>127)sy=127; l=s+(sy<<7); o=LINE(y); { s32 u=(dx<<8)+0,du=205; for(x=0;x<160;x++){ int q=(u>>8)&127; *o++=DUP(l[q]+amp); u+=du; } } } break; }
	case 11: for(y=y0;y<y1;y++){ int tw=t*2+((S(y+t)*(g[2]>>1))>>6),i,cx=80+(S((y>>1)+t)>>3); u32 bg=DUP(80+(y*40)/224); u32*l=(u32*)LINE(y); bg|=bg<<16; for(x=0;x<80;x++) *l++=bg; for(i=0;i<4;i++){ int a=cx+(S(tw+i*64)*44>>7),b=cx+(S(tw+i*64+64)*44>>7); if(a<b){ int c=20+((b-a)*(((y+(i<<4))&31)<2?20:58))/64; u32 v; if(c>79)c=79; v=DUP(c); o=LINE(y)+a; for(;a<b;a++) *o++=v; } } } break; } }
