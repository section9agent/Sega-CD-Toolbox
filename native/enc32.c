/* Picture encoder for 32X movies: 8x8 blocks that are kept, moved, or built from two pattern books (4x4 smooth patches and 2x2 detail).
   The decoder is engine-src/sh/mars.c. Written for Sega CD Toolbox. */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define EX __attribute__((visibility("default")))
typedef uint8_t u8; typedef int16_t s16; typedef uint32_t u32;
#define MW 320
#define MH 200
#define NP (MW*MH)
static u8 cur[3][NP],rec[3][NP],sav[3][NP]; static int W,H,BW,BH;
static u8 cb1[256][6],cb4[256][6]; static float f1[6][256],f4[6][256];
typedef struct { float v[6]; } Vec; static Vec v1[NP/16],v4[NP/4],v8[NP/64]; static float w1[NP/16],w4[NP/4]; static u8 i1[NP/16],i4[NP/4],i8_[NP/64]; static float e4[NP/16],e1[NP/16],e8[NP/64];
static float dskip[NP/16],dmv4[NP/16]; static u8 mv4[NP/16]; static float dskip8[NP/64],dmc[NP/64]; static signed char mvx[NP/64],mvy[NP/64];
static const float WT[6]={1,1,1,1,2,2};
static void setf(float f[6][256],u8 c[256][6]){ int i,j; for(j=0;j<6;j++) for(i=0;i<256;i++) f[j][i]=c[i][j]; }
static int nearest(const float f[6][256],const Vec*v,float*err){ float d[256]; int i,j,b=0; float m; for(i=0;i<256;i++) d[i]=0; for(j=0;j<6;j++){ float x=v->v[j],w=WT[j]; const float*q=f[j]; for(i=0;i<256;i++){ float t=q[i]-x; d[i]+=t*t*w; } } m=d[0]; for(i=1;i<256;i++) if(d[i]<m){ m=d[i]; b=i; } if(err)*err=m; return b; }
static inline int clampu(int v){ return v<0?0:v>255?255:v; }
static void patch(const u8*c,u8*o){ /* same arithmetic as the console */ int l=5*c[0]-c[2],r=5*c[1]-c[3],dl=2*(c[2]-c[0]),dr=2*(c[3]-c[1]),j; for(j=0;j<4;j++){ int a=5*l-r+8,d=2*(r-l); o[0]=clampu(a>>4); o[1]=clampu((a+d)>>4); o[2]=clampu((a+2*d)>>4); o[3]=clampu((a+3*d)>>4); o+=4; l+=dl; r+=dr; } }
static float sse_blk(u8 a[3][NP],int ao,u8 b[3][NP],int bo,int n){ int y,x; long s=0,c=0; for(y=0;y<n;y++){ const u8*p=a[0]+ao+y*W,*q=b[0]+bo+y*W; for(x=0;x<n;x++){ int d=p[x]-q[x]; s+=d*d; } p=a[1]+ao+y*W;q=b[1]+bo+y*W; for(x=0;x<n;x++){ int d=p[x]-q[x]; c+=d*d; } p=a[2]+ao+y*W;q=b[2]+bo+y*W; for(x=0;x<n;x++){ int d=p[x]-q[x]; c+=d*d; } } return s+c*0.5f; }
static float cost_v1(int o,int idx){ u8 p[16]; int x,y; long s=0,c=0; int u=cb1[idx][4],v=cb1[idx][5]; patch(cb1[idx],p); for(y=0;y<4;y++) for(x=0;x<4;x++){ int k=o+y*W+x,d=cur[0][k]-p[y*4+x]; s+=d*d; d=cur[1][k]-u; c+=d*d; d=cur[2][k]-v; c+=d*d; } return s+c*0.5f; }
static float cost_v8(int o,int idx){ u8 p[16]; int x,y; long s=0,c=0; int u=cb1[idx][4],v=cb1[idx][5]; patch(cb1[idx],p); for(y=0;y<8;y++) for(x=0;x<8;x++){ int k=o+y*W+x,d=cur[0][k]-p[(y>>1)*4+(x>>1)]; s+=d*d; d=cur[1][k]-u; c+=d*d; d=cur[2][k]-v; c+=d*d; } return s+c*0.5f; }
static float cost_v4(int o,const u8*ix){ int q,x,y; long s=0,c=0; for(q=0;q<4;q++){ const u8*e=cb4[ix[q]]; int b=o+(q>>1)*2*W+(q&1)*2; for(y=0;y<2;y++) for(x=0;x<2;x++){ int k=b+y*W+x,d=cur[0][k]-e[y*2+x]; s+=d*d; d=cur[1][k]-e[4]; c+=d*d; d=cur[2][k]-e[5]; c+=d*d; } } return s+c*0.5f; }
static u32 rnd=1; static u32 rn(void){ rnd=rnd*1664525+1013904223; return rnd>>8; }
/* adapts one book to the weighted vectors; returns number of changed entries, marks them in map */
static int train(u8 cb[256][6],float f[6][256],const Vec*v,const float*w,u8*idx,int n,int fresh,int maxsplit,float lam,u8*map){
	static float sum[256][6],cnt[256],err[256],worst[256]; static int wi[256]; static u8 old[256][6]; int i,j,k,it,ch=0; int m=0; float tw=0; memcpy(old,cb,sizeof old); memset(map,0,32); for(i=0;i<n;i++) if(w[i]>0){ m++; tw+=w[i]; } if(!m) return 0;
	if(fresh){ int g=0; for(i=0;i<256;i++){ int t=0; do { k=rn()%n; } while(w[k]<=0&&t++<200); for(j=0;j<6;j++) f[j][i]=v[k].v[j]; } (void)g; } else setf(f,cb);
	for(it=0;it<(fresh?5:2);it++){ int s; memset(sum,0,sizeof sum); memset(cnt,0,sizeof cnt); memset(err,0,sizeof err); memset(worst,0,sizeof worst); 
		for(i=0;i<n;i++) if(w[i]>0){ float e; k=nearest(f,&v[i],&e); idx[i]=k; cnt[k]+=w[i]; for(j=0;j<6;j++) sum[k][j]+=v[i].v[j]*w[i]; e*=w[i]; err[k]+=e; if(e>worst[k]){ worst[k]=e; wi[k]=i; } }
		for(i=0;i<256;i++) if(cnt[i]>0){ float g=0,c[6]; for(j=0;j<6;j++){ c[j]=sum[i][j]/cnt[i]; g+=(c[j]-f[j][i])*(c[j]-f[j][i])*WT[j]; } if(fresh||g*cnt[i]>lam*48) for(j=0;j<6;j++) f[j][i]=c[j]; }
		/* hand entries nobody uses to the areas that are matched worst */
		for(s=0;s<maxsplit;s++){ int lo=-1,hi=0; for(i=0;i<256;i++){ if(cnt[i]<=0&&lo<0) lo=i; if(err[i]>err[hi]) hi=i; } if(lo<0){ lo=0; for(i=1;i<256;i++) if(err[i]+cnt[i]*30<err[lo]+cnt[lo]*30) lo=i; if((err[lo]+cnt[lo]*150)*2>err[hi]) break; } if(err[hi]<lam*100||lo==hi) break; for(j=0;j<6;j++) f[j][lo]=v[wi[hi]].v[j]; cnt[lo]=1; err[lo]=0; err[hi]*=0.5f; cnt[hi]*=0.5f; for(i=0;i<0;i++); { /* next worst vector of the same area */ float b=0; int bi=wi[hi]; for(i=(int)(rn()%7);i<n;i+=7) if(w[i]>0&&idx[i]==hi&&i!=bi){ float d=0; for(j=0;j<6;j++){ float t=v[i].v[j]-f[j][lo]; d+=t*t*WT[j]; } if(d>b){ b=d; wi[hi]=i; } } } }
	}
	for(i=0;i<256;i++){ int c=0; for(j=0;j<6;j++){ int q=(int)(f[j][i]+0.5f); cb[i][j]=clampu(q); if(cb[i][j]!=old[i][j]) c=1; } if(c||fresh){ map[i>>3]|=0x80>>(i&7); ch++; } } setf(f,cb); return ch; }
static void motion(int full){ int x,y,b=0; for(y=0;y<BH;y++) for(x=0;x<BW;x++,b++){ int o=y*8*W+x*8,k,s,bx=0,by=0; float best; const u8*c=cur[0]+o;
		#define SAD(dx,dy) ({ int _s=0,_y,_x; const u8*_r=rec[0]+o+(dy)*W+(dx); for(_y=0;_y<8;_y++) for(_x=0;_x<8;_x++){ int _d=c[_y*W+_x]-_r[_y*W+_x]; _s+=_d<0?-_d:_d; } _s; })
		#define OK(dx,dy) (x*8+(dx)>=0&&x*8+(dx)+8<=W&&y*8+(dy)>=0&&y*8+(dy)+8<=H)
		int cs=SAD(0,0); dskip8[b]=sse_blk(cur,o,rec,o,8); if(dskip8[b]<64*6){ mvx[b]=mvy[b]=0; dmc[b]=1e9; continue; }
		{ int cx[3],cy[3],n=0; if(x){ cx[n]=mvx[b-1];cy[n++]=mvy[b-1]; } if(y){ cx[n]=mvx[b-BW];cy[n++]=mvy[b-BW]; } for(k=0;k<n;k++) if(OK(cx[k],cy[k])){ s=SAD(cx[k],cy[k]); if(s<cs){ cs=s;bx=cx[k];by=cy[k]; } } }
		{ int st=full?16:8; for(;st;st>>=1){ int again=1,g=0; while(again&&g++<6){ int d,nx=bx,ny=by; again=0; for(d=0;d<8;d++){ static const int DX[8]={1,-1,0,0,1,1,-1,-1},DY[8]={0,0,1,-1,1,-1,1,-1}; int tx=bx+DX[d]*st,ty=by+DY[d]*st; if(tx<-32||tx>32||ty<-32||ty>32||!OK(tx,ty)) continue; s=SAD(tx,ty); if(s<cs){ cs=s;nx=tx;ny=ty;again=1; } } bx=nx;by=ny; } } }
		mvx[b]=bx; mvy[b]=by; best=sse_blk(cur,o,rec,o+by*W+bx,8); dmc[b]=(bx||by)?best:1e9; }
	/* 4x4: small moves */
	b=0; for(y=0;y<BH*2;y++) for(x=0;x<BW*2;x++,b++){ int o=y*4*W+x*4,dx,dy,cs=1<<30,bv=0x88; const u8*c=cur[0]+o; int mb=(y>>1)*BW+(x>>1); dskip[b]=sse_blk(cur,o,rec,o,4); if(dskip[b]<16*6||dskip8[mb]<64*10){ dmv4[b]=1e9; continue; }
		for(dy=-8;dy<8;dy++) for(dx=-8;dx<8;dx++){ int s=0,i,j; const u8*r; if((!dx&&!dy)||x*4+dx<0||x*4+dx+4>W||y*4+dy<0||y*4+dy+4>H) continue; r=rec[0]+o+dy*W+dx; for(j=0;j<4;j++) for(i=0;i<4;i++){ int d=c[j*W+i]-r[j*W+i]; s+=d<0?-d:d; } if(s<cs){ cs=s; bv=(dx+8)<<4|(dy+8); } }
		mv4[b]=bv; dmv4[b]=sse_blk(cur,o,rec,o+((bv&15)-8)*W+(bv>>4)-8,4); } }
static void put4(int o,int idx){ u8 p[16]; int x,y; patch(cb1[idx],p); for(y=0;y<4;y++) for(x=0;x<4;x++){ int k=o+y*W+x; rec[0][k]=p[y*4+x]; rec[1][k]=cb1[idx][4]; rec[2][k]=cb1[idx][5]; } }
static void move(int o,int d,int n){ int c,y; for(c=0;c<3;c++) for(y=0;y<n;y++){ u8*p=rec[c]+o+(d<0?n-1-y:y)*W; memmove(p,p+d,n); } }
/* one pass at a quality setting. out==0: only measure */
static int pass(float lam,int inter,u8*out,float*dist){ int b=0,x,y,q,sz=(BW*BH+3)>>2; u8*p=out?out+sz:0; float D=0; if(out) memset(out,0,sz);
	for(y=0;y<BH;y++) for(x=0;x<BW;x++,b++){ int o=y*8*W+x*8,m=2,ty[4]; float c,best,sc,ds=0; int sb=0; best=e8[b]+lam*10;
		if(inter){ float a=dskip8[b]; if(a+lam*2<best){ best=a+lam*2; m=0; } a=dmc[b]; if(out&&a<1e8) a=sse_blk(cur,o,rec,o+mvy[b]*W+mvx[b],8); if(a+lam*18<best){ best=a+lam*18; m=1; } }
		sc=lam*10; for(q=0;q<4;q++){ int k=(y*2+(q>>1))*BW*2+x*2+(q&1); float a=e1[k]+lam*8,t; ty[q]=1; t=e4[k]+lam*32; if(t<a){ a=t; ty[q]=2; } if(inter){ t=dskip[k]; if(t<a){ a=t; ty[q]=0; } t=dmv4[k]; if(out&&t<1e8){ int kk=o+(q>>1)*4*W+(q&1)*4; int dx=(mv4[k]>>4)-8,dy=(mv4[k]&15)-8,ax=(q&1)*4+dx,ay=(q>>1)*4+dy; t=!q||ax<=-4||ax>=8||ay<=-4||ay>=8?sse_blk(cur,kk,rec,kk+dy*W+dx,4):1e9; } if(t+lam*8<a){ a=t+lam*8; ty[q]=3; } } sc+=a; }
		if(sc<best){ best=sc; m=3; } 
		if(!out){ sz+=m==0?0:m==1?2:m==2?1:1+(ty[0]==2?4:ty[0]!=0)+(ty[1]==2?4:ty[1]!=0)+(ty[2]==2?4:ty[2]!=0)+(ty[3]==2?4:ty[3]!=0); D+=best; continue; }
		out[b>>2]|=m<<(6-(b&3)*2);
		if(m==1){ *p++=mvx[b]; *p++=mvy[b]; move(o,mvy[b]*W+mvx[b],8); }
		else if(m==2){ u8 z[16]; int i,j; *p++=i8_[b]; patch(cb1[i8_[b]],z); for(j=0;j<8;j++) for(i=0;i<8;i++){ int k=o+j*W+i; rec[0][k]=z[(j>>1)*4+(i>>1)]; rec[1][k]=cb1[i8_[b]][4]; rec[2][k]=cb1[i8_[b]][5]; } }
		else if(m==3){ *p++=ty[0]<<6|ty[1]<<4|ty[2]<<2|ty[3]; for(q=0;q<4;q++){ int bx=x*2+(q&1),by=y*2+(q>>1),k=by*BW*2+bx,kk=o+(q>>1)*4*W+(q&1)*4; if(ty[q]==1){ *p++=i1[k]; put4(kk,i1[k]); } else if(ty[q]==2){ int s; for(s=0;s<4;s++){ int z=(by*2+(s>>1))*BW*4+bx*2+(s&1),i,j; const u8*e=cb4[i4[z]]; int kb=kk+(s>>1)*2*W+(s&1)*2; *p++=i4[z]; for(j=0;j<2;j++) for(i=0;i<2;i++){ rec[0][kb+j*W+i]=e[j*2+i]; rec[1][kb+j*W+i]=e[4]; rec[2][kb+j*W+i]=e[5]; } } } else if(ty[q]==3){ *p++=mv4[k]; move(kk,((mv4[k]&15)-8)*W+(mv4[k]>>4)-8,4); } } } 
		(void)c;(void)ds;(void)sb; }
	if(dist)*dist=D; return out?(int)(p-out):sz; }
static float lastlam=60;
/* returns bytes written; flags: bit2 smooth book present, bit3 detail book present */
static int frame(const u8*rgb,int key,int target,u8*out,int*flags){ int i,x,y,n=W*H,scene=key,n1=BW*BH*4,n4=n1*4; float mean=0; u8 m1[32],m4[32]; int c1,c4,hdr=0,it; float lo,hi,lam; u8*p=out;
	for(i=0;i<n;i++){ int r=rgb[i*3],g=rgb[i*3+1],b=rgb[i*3+2]; cur[0][i]=(77*r+150*g+29*b+128)>>8; cur[1][i]=clampu(((-43*r-85*g+128*b+128)>>8)+128); cur[2][i]=clampu(((128*r-107*g-21*b+128)>>8)+128); }
	if(!key){ motion(1); for(i=0;i<BW*BH;i++) mean+=dskip8[i]<dmc[i]?dskip8[i]:dmc[i]; mean/=n; if(mean>260) scene=1; }
	for(y=0;y<BH*4;y++) for(x=0;x<BW*4;x++){ Vec*v=&v4[y*BW*4+x]; int o=y*2*W+x*2,c; v->v[0]=cur[0][o]; v->v[1]=cur[0][o+1]; v->v[2]=cur[0][o+W]; v->v[3]=cur[0][o+W+1]; for(c=1;c<3;c++) v->v[3+c]=(cur[c][o]+cur[c][o+1]+cur[c][o+W]+cur[c][o+W+1])*0.25f; }
	#define AVG(D,S,SW) { int c; const Vec*a=&S[0]; D.v[0]=(a[0].v[0]+a[0].v[1]+a[0].v[2]+a[0].v[3])*0.25f; a=&S[1]; D.v[1]=(a[0].v[0]+a[0].v[1]+a[0].v[2]+a[0].v[3])*0.25f; a=&S[SW]; D.v[2]=(a[0].v[0]+a[0].v[1]+a[0].v[2]+a[0].v[3])*0.25f; a=&S[SW+1]; D.v[3]=(a[0].v[0]+a[0].v[1]+a[0].v[2]+a[0].v[3])*0.25f; for(c=4;c<6;c++) D.v[c]=(S[0].v[c]+S[1].v[c]+S[SW].v[c]+S[SW+1].v[c])*0.25f; }
	for(y=0;y<BH*2;y++) for(x=0;x<BW*2;x++){ const Vec*s=&v4[y*2*BW*4+x*2]; AVG(v1[y*BW*2+x],s,(BW*4)) } for(y=0;y<BH;y++) for(x=0;x<BW;x++){ const Vec*s=&v1[y*2*BW*2+x*2]; AVG(v8[y*BW+x],s,(BW*2)) }
	/* which areas need new patterns */
	for(y=0;y<BH*2;y++) for(x=0;x<BW*2;x++){ int k=y*BW*2+x,mb=(y>>1)*BW+(x>>1); float d=1e9,var=0,w; int s; if(!scene){ d=dskip[k]<dmv4[k]?dskip[k]:dmv4[k]; if(dmc[mb]*0.25f<d) d=dmc[mb]*0.25f; } w=d<lastlam*6?0:1; { const float*q=v1[k].v; u8 c[6],pp[16]; int o=y*4*W+x*4,i,j; for(i=0;i<6;i++) c[i]=clampu((int)(q[i]+.5f)); patch(c,pp); for(j=0;j<4;j++) for(i=0;i<4;i++){ float t=cur[0][o+j*W+i]-pp[j*4+i]; var+=t*t; } } 
		w1[k]=w>0?(var<lastlam*30?1:0.25f):0; for(s=0;s<4;s++) w4[(y*2+(s>>1))*BW*4+x*2+(s&1)]=w>0?(var>lastlam*8?1:var>lastlam*2?0.1f:0):0; }
	if(!key&&target<3200){ c1=c4=0; setf(f1,cb1); setf(f4,cb4); } else {
	c1=train(cb1,f1,v1,w1,i1,n1,scene,scene?96:24,lastlam*0.35f,m1); c4=train(cb4,f4,v4,w4,i4,n4,scene,scene?96:32,lastlam,m4); }
	*flags=(c1?4:0)|(c4?8:0); if(c1){ memcpy(p,m1,32); p+=32; for(i=0;i<256;i++) if(m1[i>>3]&(0x80>>(i&7))){ memcpy(p,cb1[i],6); p+=6; } } if(c4){ memcpy(p,m4,32); p+=32; for(i=0;i<256;i++) if(m4[i>>3]&(0x80>>(i&7))){ memcpy(p,cb4[i],6); p+=6; } } hdr=p-out;
	for(i=0;i<n1;i++){ int x=i%(BW*2),y=i/(BW*2),o=y*4*W+x*4,mb=(y>>1)*BW+(x>>1),s; u8 ix[4]; if(!key&&dskip8[mb]<64*3){ e1[i]=e4[i]=1e8; continue; } i1[i]=nearest(f1,&v1[i],0); e1[i]=cost_v1(o,i1[i]); if(e1[i]<lastlam*4){ e4[i]=1e8; continue; } for(s=0;s<4;s++){ int z=(y*2+(s>>1))*BW*4+x*2+(s&1); i4[z]=nearest(f4,&v4[z],0); ix[s]=i4[z]; } e4[i]=cost_v4(o,ix); }
	for(i=0;i<BW*BH;i++){ int o=(i/BW)*8*W+(i%BW)*8; if(!key&&dskip8[i]<64*3){ e8[i]=1e8; continue; } i8_[i]=nearest(f1,&v8[i],0); e8[i]=cost_v8(o,i8_[i]); }
	lo=0.5f; hi=4000; { int s=hdr+pass(2.5f,!key,0,0); if(s<=target) lam=2.5f; else { for(it=0;it<11;it++){ float mid=__builtin_sqrtf(lo*hi); s=hdr+pass(mid,!key,0,0); if(s>target) lo=mid; else hi=mid; } lam=hi; } }
	memcpy(sav,rec,sizeof rec); for(it=0;it<8;it++){ int s=pass(lam,!key,p,0); if(hdr+s<=target+64||lam>3900){ lastlam=lastlam*0.5f+lam*0.5f; return hdr+s; } memcpy(rec,sav,sizeof rec); lam*=1.12f; } { int s=pass(4000,!key,p,0); return hdr+s; } }
static u8 sav2[3][NP]; static u8*inb,*outb; EX u8* enc32_in(int n){ free(inb); return inb=malloc(n); } EX u8* enc32_out(int n){ free(outb); return outb=malloc(n); }
static int lens[64],flg[64]; EX int* enc32_lens(void){ return lens; } EX int* enc32_flags(void){ return flg; } EX u8* enc32_rec(void){ return rec[0]; }
/* Encodes one group. ab: bytes per picture used by sound and header. keys: bit per picture that must stand alone. Offsets keep k*10240 <= at <= (k+7)*10240. */
EX int enc32_group(int w,int h,int count,int ab,int cap,unsigned keymask){ int k,pos=2048,total=0; u8*o=outb; W=w;H=h;BW=w/8;BH=h/8; rnd=12345; lastlam=60;
	for(k=0;k<count;k++){ int left=cap-pos,rem=count-k,key=k==0||(keymask>>k&1),avg=left/rem-ab,t,lim; float cx=1; t=avg; if(key) t=(int)(avg*2.3f); else { float m=0; (void)m; } lim=(k+7)*10240-pos-ab; if(t>lim) t=lim; if(t>17500-ab) t=17500-ab; if(t>left-ab-(rem-1)*(ab+2000)-64) t=left-ab-(rem-1)*(ab+2000)-64; if(t<600) t=600; (void)cx;
		{ int n; memcpy(sav2,rec,sizeof rec); n=frame(inb+(size_t)k*w*h*3,key,t,o,&flg[k]); if(!key&&n+ab+(rem-1)*(ab+260)>left){ /* no room left: hold the picture */ memcpy(rec,sav2,sizeof rec); n=(BW*BH+3)>>2; memset(o,0,n); flg[k]=0; } while(n&3) o[n++]=0; lens[k]=n; o+=n; pos+=n+ab; if(pos<(k+1)*10240) pos=(k+1)*10240; total+=n; } }
	return total; }
#ifdef TEST
#include <stdio.h>
#include <math.h>
int main(int c,char**v){ int w=atoi(v[1]),h=atoi(v[2]),n=0,k; double se=0,psn=0; FILE*o=fopen("/tmp/rec32.rgb","wb"); enc32_in(30*w*h*3); enc32_out(400000); while((k=fread(inb,w*h*3,30,stdin))>0){ int i,q; u8*src=inb; W=w;H=h; { int t; int ab=1500,cap=k*10240; int j; unsigned km=0; t=enc32_group(w,h,k,ab,cap,km); printf("gop %d frames %d bytes:",n,t); for(j=0;j<k;j++) printf(" %d",lens[j]); puts(""); } n+=k; { double s=0; for(i=0;i<w*h;i++){ int d=cur[0][i]-rec[0][i]; s+=d*d; } printf("last PSNR-Y %.2f lam %.1f\n",10*log10(65025.0*w*h/s),lastlam); } for(i=0;i<w*h;i++){ int y=rec[0][i],u=rec[1][i]-128,vv=rec[2][i]-128; u8 z[3]={clampu(y+(vv*359>>8)),clampu(y-(u*88>>8)-(vv*183>>8)),clampu(y+(u*454>>8))}; fwrite(z,1,3,o); } (void)q;(void)src;(void)se;(void)psn; } }
#endif
