/* Shared main<->sub protocol and on-disc formats. All big-endian. */
#ifndef PROTO_H
#define PROTO_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32; typedef signed char s8; typedef short s16; typedef long s32;
enum { C_LOAD=1, C_PLAY, C_PAUSE, C_RESUME, C_STOP, C_DISC, C_EJECT };
enum { ST_STREAM=1, ST_BUFFER=2, ST_ENDED=4, ST_PAUSED=8 };
#define FILE_OFF 0x8000
typedef struct { u16 type; u16 flags; u32 frame; u16 epoch; u16 parity; u16 rsv[10]; } Deliver; /* at bank+0; type 0 none 1 video 2 music; flags bit0 snapshot bit1 file */
typedef struct { u8 magic[4]; u16 type, spf; u32 nframes, data_lba, loop; u16 samples, fd, ch, tw, th, nvar, rsv, vol; } StreamHdr;
typedef struct { u16 magic, flags; u32 frame; struct { u16 pcm, evt, evtlen, snap, snaplen, meta; } v[4]; } MusHdr;
#endif
