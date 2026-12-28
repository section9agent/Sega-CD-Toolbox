/* YM2413 (Master System FM add-on) for the app: writes in, samples out, at the chip's own 49716 Hz */
#include "emu2413/emu2413.c"
static OPLL *o; static float out[4096];
__attribute__((export_name("start"))) void start(unsigned clk){ if(o) OPLL_delete(o); o=OPLL_new(clk,clk/72); OPLL_reset(o); }
__attribute__((export_name("reg"))) void reg(unsigned r,unsigned v){ OPLL_writeReg(o,r,v); }
__attribute__((export_name("run"))) float *run(int n){ for(int i=0;i<n&&i<4096;i++) out[i]=OPLL_calc(o); return out; }
