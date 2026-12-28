# 2-bit smooth fonts for the 32X: font.h (small, big) and the app's large title letters
from PIL import Image,ImageDraw,ImageFont; import json,zlib,base64,sys
def gl(f,s,ch,asc,h):
    im=Image.new('L',(s*3,h),0); d=ImageDraw.Draw(im); d.text((s,asc),ch,font=f,fill=255,anchor='ls'); return im
out='/* made by mkfont.py from Oxanium (SIL Open Font License 1.1). 2 bits per dot. */\n'
def build(name,path,s,asc,h,q):
    f=ImageFont.truetype(path,s); idx=[];data=bytearray()
    for c in range(32,128):
        ch=chr(c) if c<127 else '\u25b6'; adv=round(f.getlength(ch) if c<127 else s*.75)
        if ch.isdigit(): adv=max(round(f.getlength(x)) for x in '0123456789')
        im=gl(f,s,ch,asc,h) if c<127 else Image.new('L',(s*3,h),0)
        if c==127:
            d=ImageDraw.Draw(im); a=asc; d.polygon([(s,a-s*.62),(s,a),(s+s*.5,a-s*.31)],fill=255)
        bb=im.getbbox() or (s,0,s+1,1); x0,y0,x1,y1=bb; w=x1-x0; lsb=x0-s
        if ch.isdigit(): lsb=(adv-w+1)//2
        rows=y1-y0; bpr=(w+3)//4; idx.append((len(data),w,rows,lsb,y0,adv))
        for y in range(y0,y1):
            r=[min(3,(im.getpixel((x,y))*3+q)//255) if x<x1 else 0 for x in range(x0,x0+bpr*4)]
            for i in range(0,len(r),4): data.append(r[i]<<6|r[i+1]<<4|r[i+2]<<2|r[i+3])
    global out
    out+='static const Glyph %s_g[96]={%s};\nstatic const u8 %s_d[%d]={%s};\n'%(name,','.join('{%d,%d,%d,%d,%d,%d}'%i for i in idx),name,len(data),','.join(map(str,data))); print(name,len(data)+96*8)
build('fs','oxanium-700.ttf',12,10,14,100)
build('fb','oxanium-800.ttf',17,14,19,100)
build('ft','oxanium-700.ttf',10,8,11,110)
open('/root/scd/engine/sh/font.h','w').write(out)
# title letters: 48 px high, 8 bit
f=ImageFont.truetype('orbitron-900.ttf',44); H=56; g=[];d=bytearray()
for c in range(32,127):
    im=gl(f,44,chr(c),44,H); bb=im.getbbox() or (44,0,45,1); x0,x1=bb[0],bb[2]; w=x1-x0; g.append([len(d),w,x0-44,round(f.getlength(chr(c)))])
    for y in range(H): d+=bytes(im.crop((x0,y,x1,y+1)).getdata())
j={'h':H,'g':g,'d':base64.b64encode(zlib.compress(bytes(d),9)).decode()}; open('/root/scd/app/core/title-font.json','w').write(json.dumps(j)); print('title',len(json.dumps(j)))
