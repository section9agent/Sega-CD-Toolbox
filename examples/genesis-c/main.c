/* A small C program. Uses scd.h, which Sega CD Toolbox provides. */
#include "scd.h"
static const u32 ball[8]={0x00222200,0x02333320,0x23443332,0x23433332,0x23333332,0x23333322,0x02333220,0x00222200};
static const u16 colors[5]={0x200,0xEEE,0x00E,0x08E,0xEEE};
typedef struct { s16 x,y,vx,vy; } Ball;
static Ball b[40];
int main(void){
	u16 i, n=20; s16 cx=160;
	vdp_init(); pal_set(0,colors,5); vram_write(100*32,ball,32);
	text(11,2,"HELLO FROM A C DISC",0); text(8,25,"LEFT/RIGHT MOVE  A MORE",0);
	for(i=0;i<40;i++){ b[i].x=(i*37)%300; b[i].y=(i*53)%200; b[i].vx=(i%3)+1; b[i].vy=(i%2)+1; }
	for(;;){
		u16 p=pad();
		if(p&BTN_LEFT) cx-=2; if(p&BTN_RIGHT) cx+=2; if((p&BTN_A)&&n<39) n++;
		for(i=0;i<n;i++){ b[i].x+=b[i].vx; b[i].y+=b[i].vy; if(b[i].x<0||b[i].x>312) b[i].vx=-b[i].vx; if(b[i].y<0||b[i].y>216) b[i].vy=-b[i].vy; sprite(i,b[i].x,b[i].y,0,100); }
		sprite(n,cx,190,0,100); wait_vblank(); sprites_update(n+1);
	}
}
