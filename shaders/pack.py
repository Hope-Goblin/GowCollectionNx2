#!/usr/bin/env python3
"""pack.py <glsl folder> <dksh folder> <shaders.pak>: "GOWSW2PK", u32 n, u32 0, n x {u64 hash, u32 off, u32 size, u32 units, u32 0}, programs"""
import sys,os,re,struct
g,d,o=sys.argv[1:4]; e=[]
for f in sorted(os.listdir(g)):
    h,x=f.split('.')
    if x not in('vert','frag'): continue
    p=f'{d}/{h}.dksh'
    if not os.path.exists(p): print('missing',f); continue
    t=open(f'{g}/{f}').read(); m=0
    if x=='frag':
        for u in re.findall(r'TEXSET\((\d+)\)',t): m|=1<<int(u)
    b=open(p,'rb').read(); assert b[:4]==b'DKSH',f
    e.append((int(h,16),b,m))
e.sort(); off=16+24*len(e); off=(off+255)&~255; idx=b''; data=b''; base=off; out=bytearray()
at={}
for h,b,m in e:
    if b not in at: at[b]=base+len(out); out+=b; out+=b'\0'*(-len(out)&255)
    idx+=struct.pack('<QIIII',h,at[b],len(b),m,0)
with open(o,'wb') as f: f.write((b'GOWSW2PK'+struct.pack('<II',len(e),0)+idx).ljust(base,b'\0')+out)
print(len(e),'programs,',len(at),'different',os.path.getsize(o)>>10,'KB; code',sum(struct.unpack_from('<I',b,12)[0]+0x500 for _,b,_ in e)>>10,'KB')
