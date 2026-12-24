#ifndef MARS_H
#define MARS_H
#include <stdint.h>
extern int mars_on, mars_present, mars_pcmn, mars_stat[8]; extern short mars_pcm[];
void mars_reset(int present); void mars_sync(uint32_t mdclk); void mars_vblank(int on);
int mars_read(uint32_t a,unsigned*v); int mars_write(uint32_t a,unsigned v,unsigned m); void mars_line(int y,uint32_t*d,const unsigned char*md,int w);
unsigned mars_comm(int i); unsigned mars_pc(int i); unsigned mars_cycles(int i); unsigned mars_mem(unsigned a);
#endif
