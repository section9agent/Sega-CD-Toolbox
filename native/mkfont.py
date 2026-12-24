#!/usr/bin/env python3
# Packs GNU Unifont into cjk.bin.gz: u32 n, u32 nJP, n*u16 codes, n*32 bytes, nJP*u16 codes, nJP*32 bytes, 96*16 bytes of 8x16 ASCII
import sys,gzip,struct; from PIL import Image,ImageDraw,ImageFont
d=sys.argv[1]; F=ImageFont.truetype(d+'/unifont.otf',16,layout_engine=ImageFont.Layout.BASIC); J=ImageFont.truetype(d+'/unifont_jp.otf',16,layout_engine=ImageFont.Layout.BASIC)
from fontTools.ttLib import TTFont
cm=TTFont(d+'/unifont.otf').getBestCmap(); cj=TTFont(d+'/unifont_jp.otf').getBestCmap()
R=[(0x2010,0x26FF),(0x3000,0x33FF),(0x3400,0x4DBF),(0x4E00,0x9FFF),(0xAC00,0xD7A3),(0xF900,0xFAFF),(0xFF00,0xFFEF)]
def g(f,c,w):
    im=Image.new('1',(w,16)); dr=ImageDraw.Draw(im); dr.fontmode='1'; dr.text((0,14),chr(c),font=f,fill=1,anchor='ls'); return im.tobytes()
C=[];B=[];JC=[];JB=[]
for a,b in R:
    for c in range(a,b+1):
        if c in cm and F.getlength(chr(c))>=16:
            x=g(F,c,16); C.append(c); B.append(x)
            if c in cj:
                y=g(J,c,16)
                if y!=x and any(y): JC.append(c); JB.append(y)
A=b''.join(g(F,c,8) for c in range(32,128))
o=struct.pack('>II',len(C),len(JC))+struct.pack('>%dH'%len(C),*C)+b''.join(B)+struct.pack('>%dH'%len(JC),*JC)+b''.join(JB)+A
open(sys.argv[2],'wb').write(gzip.compress(o,9)); print(len(C),len(JC),len(o))
for ch,f in (('漢',F),('直',F),('直',J),('한',F),('あ',F)):
    b=g(f,ord(ch),16); print('\n'.join(''.join('#' if b[r*2+(x>>3)]>>(7-(x&7))&1 else '.' for x in range(16)) for r in range(16)),'\n')
