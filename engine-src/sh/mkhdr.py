import subprocess,sys,struct
# file: 56-byte boot header + main program, padded to whole sectors, then the effects program. Header words at 0x30: size of the first part, size of the second.
sy={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['sh-elf-nm',sys.argv[1]],text=True).splitlines() if len(l.split())==3}
b=open(sys.argv[2],'rb').read(); b+=bytes(-len(b)%16); o=open(sys.argv[3],'rb').read(); o+=bytes(-len(o)%2048)
h=b'MARS CHECK MODE '+struct.pack('>8I',0,0,0x06000000,len(b),sy['_start_m'],sy['_start_s'],sy['_vec_m'],sy['_vec_s'])
n=(0x38+len(b)+2047)//2048*2048; h+=struct.pack('>2I',n,len(o)); m=h+b; m+=bytes(n-len(m)); open(sys.argv[2],'wb').write(m+o); print(len(b),'+',len(o),'bytes, end of memory %08x'%sy['___end'])
