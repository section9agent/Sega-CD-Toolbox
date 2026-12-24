import subprocess,sys,struct
sy={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output(['sh-elf-nm',sys.argv[1]],text=True).splitlines() if len(l.split())==3}
b=open(sys.argv[2],'rb').read(); b+=bytes(-len(b)%16)
h=b'MARS CHECK MODE '+struct.pack('>8I',0,0,0x06000000,len(b),sy['_start_m'],sy['_start_s'],sy['_vec_m'],sy['_vec_s'])
h+=bytes(0x38-len(h)); open(sys.argv[2],'wb').write(h+b); print(len(h+b),'bytes, end of memory %08x'%sy['___end'])
