#!/usr/bin/env python3
"""pack_game.py <1|2> <elf> <out>: the linked image of the game's code as a game file (src/game_file.h)"""
import sys,struct,re,os
n,elf,out=int(sys.argv[1]),open(sys.argv[2],'rb').read(),sys.argv[3]
abi=int(re.search(r'#define GF_ABI (\d+)',open(os.environ['GAME_FILE_H']).read())[1])
assert elf[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',elf,18)[0]==183,'not an AArch64 program'
shoff=struct.unpack_from('<Q',elf,40)[0]; shn,shs=struct.unpack_from('<HH',elf,60)
S=[struct.unpack_from('<IIQQQQIIQQ',elf,shoff+64*i) for i in range(shn)]
name=lambda s:elf[S[shs][4]+s[0]:].split(b'\0',1)[0].decode()
img=next(s for s in S if name(s)=='.image'); assert img[3]==0
image=bytearray(elf[img[4]:img[4]+img[5]])
rel=[]
for s in S:
    if s[1]!=4: continue
    for o in range(s[4],s[4]+s[5],24):
        off,info,add=struct.unpack_from('<QQq',elf,o)
        if info&0xffffffff==0: continue
        assert info==1027,'relocation %d at 0x%x'%(info&0xffffffff,off)
        assert off%8==0 and off+8<=len(image) and 0<=add<=len(image)
        struct.pack_into('<Q',image,off,add); rel.append(off)
image+=bytes(-len(image)%4096); rel.sort()
body=bytes(image)+struct.pack('<%dI'%len(rel),*rel); body+=bytes(-len(body)%8)
def total(b):
    # four sums side by side: quick enough to check on the console at every start
    import array
    a=array.array('Q',b); s=[0,0,0,0]
    for i in range(4): s[i]=sum(a[i::4])&0xffffffffffffffff
    r=len(a)
    for v in s: r=((r^v)*0x9E3779B97F4A7C15)&0xffffffffffffffff; r^=r>>29
    return r
open(out,'wb').write(struct.pack('<8sIIQQQ24x',b'GOWGAME\0',abi,n,len(image),len(rel),total(body))+body)
print(f'{os.path.basename(out)}: {len(image)>>20} MB of code, {len(rel)} addresses')
