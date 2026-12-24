/* Sega CD Toolbox picture encoder: 3 x 15-colour palettes per frame, 2 colours per 4x4 block, spare bytes spent on full-colour tiles. */
#include <stdint.h>
#include <math.h>
#include <string.h>
#define EX __attribute__((visibility("default")))
#define MAXT 1120
EX uint8_t in_rgb[320*224*3]; EX uint8_t out[65536]; EX uint8_t out_attr[MAXT]; EX uint16_t out_pal[64]; EX uint8_t out_px[320*224];
static const uint8_t lev[8]={0,52,87,116,144,172,206,255};
static float P[4][15][3]; static int Q[4][15][3]; static int have; static uint8_t tp[MAXT]; static uint8_t near8[256]; static int nearInit;
static int16_t px[320*224][3];
static uint32_t seed=1; static uint32_t rn(void){ seed=seed*1664525u+1013904223u; return seed>>8; }
static const int8_t bayer[16]={-8,0,-6,2,4,-4,6,-2,-5,3,-7,1,7,-1,5,-3};
EX void reset_state(void){ have=0; seed=1; }
EX uint8_t *p_in(void){return in_rgb;} EX uint8_t *p_out(void){return out;} EX uint8_t *p_attr(void){return out_attr;} EX uint16_t *p_pal(void){return out_pal;} EX uint8_t *p_px(void){return out_px;}
static inline int dist(const int16_t*a,const int*b){ int r=a[0]-b[0],g=a[1]-b[1],l=a[2]-b[2]; return 3*r*r+6*g*g+2*l*l; }
static void snap(int k){ for(int i=0;i<15;i++) for(int c=0;c<3;c++){ float v=P[k][i][c]; int q=near8[v<0?0:v>255?255:(int)(v+.5f)]; Q[k][i][c]=lev[q]; } }
static int smp[MAXT*64][4]; static int sn[4];
/* gather block colour samples for cluster k and run k-means */
static void refine(int k,int tw,int th,int raw,int iters){
  static float S[15][4]; int n=0;
  for(int t=0;t<tw*th;t++){ if(tp[t]!=k) continue; int bx=(t%tw)*8,by=(t/tw)*8;
    for(int b=0;b<4;b++){ int x0=bx+(b&1)*4,y0=by+(b>>1)*4;
      if(raw){ for(int i=0;i<16;i+=2){ int16_t*p=px[(y0+(i>>2))*tw*8+x0+((i&3)^((i>>2)&1))]; smp[n][0]=p[0];smp[n][1]=p[1];smp[n][2]=p[2];smp[n++][3]=1; } }
      else { int m=0,lo[3]={0},hi[3]={0},nl=0,nh=0; for(int i=0;i<16;i++){ int16_t*p=px[(y0+(i>>2))*tw*8+x0+(i&3)]; m+=p[0]*3+p[1]*6+p[2]*2; } m/=16;
        for(int i=0;i<16;i++){ int16_t*p=px[(y0+(i>>2))*tw*8+x0+(i&3)]; if(p[0]*3+p[1]*6+p[2]*2>=m){ hi[0]+=p[0];hi[1]+=p[1];hi[2]+=p[2];nh++; } else { lo[0]+=p[0];lo[1]+=p[1];lo[2]+=p[2];nl++; } }
        if(nh){ for(int c=0;c<3;c++)smp[n][c]=hi[c]/nh; smp[n++][3]=nh; } if(nl){ for(int c=0;c<3;c++)smp[n][c]=lo[c]/nl; smp[n++][3]=nl; } } } }
  if(!n) return;
  if(!have){ for(int i=0;i<15;i++){ int s=(int)((long long)i*n/15+rn()%(n/15+1)); if(s>=n)s=n-1; for(int c=0;c<3;c++) P[k][i][c]=smp[s][c]; } iters+=5; }
  for(int it=0;it<iters;it++){ float worst=-1; int wi=0; memset(S,0,sizeof S);
    for(int s=0;s<n;s++){ int bi=0; float bd=1e18f; for(int i=0;i<15;i++){ float r=smp[s][0]-P[k][i][0],g=smp[s][1]-P[k][i][1],b=smp[s][2]-P[k][i][2],d=3*r*r+6*g*g+2*b*b; if(d<bd){bd=d;bi=i;} }
      float w=smp[s][3]; S[bi][0]+=smp[s][0]*w;S[bi][1]+=smp[s][1]*w;S[bi][2]+=smp[s][2]*w;S[bi][3]+=w; bd*=w; if(bd>worst){worst=bd;wi=s;} }
    for(int i=0;i<15;i++){ if(S[i][3]>0) for(int c=0;c<3;c++) P[k][i][c]=S[i][c]/S[i][3]; else if(it<iters-1){ for(int c=0;c<3;c++) P[k][i][c]=smp[wi][c]; wi=rn()%n; } } }
}
static void build(int tw,int th,int dither){ int w=tw*8,h=th*8; if(!nearInit){ for(int i=0;i<256;i++){ int b=0,bd=999; for(int q=0;q<8;q++){ int d=i>lev[q]?i-lev[q]:lev[q]-i; if(d<bd){bd=d;b=q;} } near8[i]=b; } nearInit=1; }
  for(int y=0;y<h;y++) for(int x=0;x<w;x++){ int o=bayer[(y&3)*4+(x&3)]*dither/8; uint8_t*s=in_rgb+(y*w+x)*3; int16_t*p=px[y*w+x]; for(int c=0;c<3;c++){ int v=s[c]+o; p[c]=v<0?0:v>255?255:v; } } }
static void init_clusters(int tw,int th,int np){ int n=tw*th; static float M[MAXT][3]; float C[4][3];
  for(int t=0;t<n;t++){ int bx=(t%tw)*8,by=(t/tw)*8; float m[3]={0}; for(int y=0;y<8;y+=1)for(int x=0;x<8;x+=1){ int16_t*p=px[(by+y)*tw*8+bx+x]; m[0]+=p[0];m[1]+=p[1];m[2]+=p[2]; } for(int c=0;c<3;c++)M[t][c]=m[c]/64; }
  for(int k=0;k<np;k++){ int b=0; float bd=-1; for(int t=0;t<n;t++){ float d=1e18f; if(!k){ d=-(M[t][0]*3+M[t][1]*6+M[t][2]*2)+1e6f; } for(int j=0;j<k;j++){ float r=M[t][0]-C[j][0],g=M[t][1]-C[j][1],l=M[t][2]-C[j][2],q=r*r+g*g+l*l; if(q<d)d=q; } if(d>bd){bd=d;b=t;} } memcpy(C[k],M[b],12); }
  for(int it=0;it<6;it++){ float S[4][4]={{0}}; for(int t=0;t<n;t++){ int b=0;float bd=1e18f; for(int k=0;k<np;k++){ float r=M[t][0]-C[k][0],g=M[t][1]-C[k][1],l=M[t][2]-C[k][2],q=r*r+g*g+l*l; if(q<bd){bd=q;b=k;} } tp[t]=b; for(int c=0;c<3;c++)S[b][c]+=M[t][c]; S[b][3]++; } for(int k=0;k<np;k++) if(S[k][3]>0) for(int c=0;c<3;c++)C[k][c]=S[k][c]/S[k][3]; } }
/* best colour pair for a 4x4 block with palette k; returns error */
static int block(int tw,int x0,int y0,int k,uint8_t*ab,uint16_t*mask){ int D[15][16]; int w=tw*8;
  for(int i=0;i<16;i++){ int16_t*p=px[(y0+(i>>2))*w+x0+(i&3)]; for(int c=0;c<15;c++) D[c][i]=dist(p,Q[k][c]); }
  /* shortlist the 6 closest palette entries by how often they win or place */
  int tot[15]; for(int c=0;c<15;c++){ int s=0; for(int i=0;i<16;i++) s+=D[c][i]; tot[c]=s; }
  int win[15]={0}; for(int i=0;i<16;i++){ int b=0; for(int c=1;c<15;c++) if(D[c][i]<D[b][i]) b=c; win[b]++; }
  int cand[15],nc=0; for(int c=0;c<15;c++) if(win[c]) cand[nc++]=c; { int b=0; for(int c=1;c<15;c++) if(tot[c]<tot[b]) b=c; if(!win[b]) cand[nc++]=b; }
  int be=0x7fffffff,ba=cand[0],bb=cand[0];
  for(int i=0;i<nc;i++) for(int j=i;j<nc;j++){ int a=cand[i],b=cand[j],e=0; for(int q=0;q<16;q++) e+=D[a][q]<D[b][q]?D[a][q]:D[b][q]; if(e<be){be=e;ba=a;bb=b;} }
  if(ab){ uint16_t m=0; for(int q=0;q<16;q++) m=(m<<1)|(D[ba][q]<D[bb][q]); *ab=((ba+1)<<4)|(bb+1); *mask=m; }
  return be; }
static int rawerr(int tw,int t,int k,uint8_t*dst){ int bx=(t%tw)*8,by=(t/tw)*8,e=0; for(int y=0;y<8;y++)for(int x=0;x<8;x++){ int16_t*p=px[(by+y)*tw*8+bx+x]; int b=0,bd=0x7fffffff; for(int c=0;c<15;c++){ int d=dist(p,Q[k][c]); if(d<bd){bd=d;b=c;} } e+=bd; if(dst){ int o=y*4+(x>>1); if(x&1)dst[o]|=b+1; else dst[o]=(b+1)<<4; } } return e; }
static void emit_pal(int np){ memset(out_pal,0,sizeof out_pal); for(int k=0;k<np;k++) for(int i=0;i<15;i++){ int r=near8[Q[k][i][0]],g=near8[Q[k][i][1]],b=near8[Q[k][i][2]]; out_pal[k*16+i+1]=(b<<9)|(g<<5)|(r<<1); } }
static void rebalance(int tw,int th,int np){ /* an empty palette steals the worst tiles */ int cnt[4]={0}; for(int t=0;t<tw*th;t++)cnt[tp[t]]++; for(int k=0;k<np;k++) if(cnt[k]<tw*th/40){ for(int t=k;t<tw*th;t+=np*3) tp[t]=k; } }
/* video frame. budget = bytes available for tile data. returns bytes used (tile data in out[]) */
EX int enc_frame(int tw,int th,int budget,int dither,int np){
  int n=tw*th; static int E[MAXT],G[MAXT]; static uint8_t israw[MAXT]; build(tw,th,dither);
  if(have){ /* scene-change test: compare how well last frame's palettes fit */ long long e=0; for(int k=0;k<np;k++)snap(k); for(int t=0;t<n;t+=5){ int b=0x7fffffff; for(int k=0;k<np;k++){ int x=rawerr(tw,t,k,0); if(x<b)b=x; } e+=b; } if(e/(n/5+1)/64>2600) have=0; }
  if(!have){ init_clusters(tw,th,np); rebalance(tw,th,np); }
  for(int pass=0;pass<2;pass++){ for(int k=0;k<np;k++){ refine(k,tw,th,0,2); snap(k); } have=1;
    for(int t=0;t<n;t++){ int bx=(t%tw)*8,by=(t/tw)*8,best=0,be=0x7fffffff; for(int k=0;k<np;k++){ int e=0; for(int b=0;b<4&&e<be;b++) e+=block(tw,bx+(b&1)*4,by+(b>>1)*4,k,0,0); if(k==tp[t]) e-=e>>5; if(e<be){be=e;best=k;} } tp[t]=best; E[t]=be; }
    if(!pass) rebalance(tw,th,np); }
  memset(israw,0,n); int spare=(budget-n*12)/20; if(spare>n)spare=n;
  if(spare>0){ for(int t=0;t<n;t++) G[t]=E[t]-rawerr(tw,t,tp[t],0); while(spare--){ int b=-1,g=200; for(int t=0;t<n;t++) if(!israw[t]&&G[t]>g){g=G[t];b=t;} if(b<0)break; israw[b]=1; } }
  uint8_t*o=out; for(int t=0;t<n;t++){ int bx=(t%tw)*8,by=(t/tw)*8,k=tp[t]; out_attr[t]=k|(israw[t]?4:0); if(israw[t]){ rawerr(tw,t,k,o); o+=32; continue; }
    for(int h=0;h<2;h++){ uint8_t a,b; uint16_t ma,mb; block(tw,bx,by+h*4,k,&a,&ma); block(tw,bx+4,by+h*4,k,&b,&mb); *o++=a;*o++=b; for(int r=0;r<4;r++) *o++=(((ma>>(12-r*4))&15)<<4)|((mb>>(12-r*4))&15); } }
  emit_pal(np); return (int)(o-out); }
/* still picture: full 15-colour tiles. result: out = tiles*32, out_attr = palette per tile */
EX int enc_image(int tw,int th,int np,int dither){ int n=tw*th; have=0; seed=7; build(tw,th,dither); init_clusters(tw,th,np); rebalance(tw,th,np);
  for(int pass=0;pass<7;pass++){ for(int k=0;k<np;k++){ refine(k,tw,th,1,4); snap(k); } have=1; for(int t=0;t<n;t++){ int b=0,be=0x7fffffff; for(int k=0;k<np;k++){ int e=rawerr(tw,t,k,0); if(e<be){be=e;b=k;} } tp[t]=b; } }
  for(int t=0;t<n;t++){ out_attr[t]=tp[t]; rawerr(tw,t,tp[t],out+t*32); } emit_pal(np); have=0; return n; }
