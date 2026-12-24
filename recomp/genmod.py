#!/usr/bin/env python3
"""Vita ELF modules -> C against the vitart runtime's arc ABI (arc.h).
usage: genmod.py <nid db dir> <elf dir> <out dir> <main module> [library module...]
Runs armrecomp (soyjxck/vitarecomp, MIT) and adapts its output: state in arc_ctx, one direct call table per module,
imports by stub, variables bound at build time, and the instructions armrecomp leaves out."""
import sys,os,re,struct,glob,subprocess
from capstone import *
HERE=os.path.dirname(os.path.abspath(__file__))
db,elfd,out,*mods=sys.argv[1:]
# ---- names
FN,VN={}, {}
for f in glob.glob(db+'/*.yml'):
    lib=None;sec=None;libs={}
    for l in open(f):
        m=re.match(r'^( *)([^:#]+):\s*(0x[0-9A-Fa-f]+|\w+)?\s*$',l)
        if not m: continue
        ind,k,v=len(m[1]),m[2].strip(),m[3]
        if ind==6: lib=k;sec=None
        elif ind==8 and k=='nid': libs[lib]=int(v,16)
        elif ind==8: sec=k
        elif ind==10 and v:
            (FN if sec=='functions' else VN).setdefault((lib,int(v,16)),k)
            (FN if sec=='functions' else VN).setdefault((None,int(v,16)),k)
if not FN: sys.exit('genmod: no names in '+db+' (vita-headers db/360)')
class Mod: pass
def parse(name):
    b=open(f'{elfd}/{name}.elf','rb').read(); M=Mod(); M.name=name; M.b=b
    ent,ph=struct.unpack_from('<II',b,24); n=struct.unpack_from('<H',b,44)[0]
    M.ph=[struct.unpack_from('<8I',b,ph+32*i) for i in range(n)]; M.segs=[p for p in M.ph if p[0]==1]
    def rd(va,n):
        for t,o,v,pa,fs,ms,fl,al in M.segs:
            if v<=va and va+n<=v+fs: return b[o+va-v:o+va-v+n]
        raise ValueError(hex(va))
    M.rd=rd; u32=lambda a:struct.unpack('<I',rd(a,4))[0]
    def cs(a):
        s=b''
        while a and (c:=rd(a+len(s),1))!=b'\0': s+=c
        return s.decode()
    base=M.segs[ent>>30][2]; mi=base+(ent&0x3fffffff); d=rd(mi,0x5c)
    M.modname=d[4:31].split(b'\0')[0].decode()
    M.et,M.ee,M.it,M.ie,M.nid,M.tls,M.tlsf,M.tlsm,M.start,M.stop=struct.unpack_from('<10I',d,0x24)
    M.exports=[];M.imports=[]
    p=base+M.et
    while p<base+M.ee:
        sz=rd(p,1)[0]; nf,nv=struct.unpack('<HH',rd(p+6,4))
        lnid,ln,nt_,et_=struct.unpack('<4I',rd(p+16,16)); lib=cs(ln) if ln else '<main>'
        for i in range(nf+nv):
            k=0 if i<nf else 1; nid=u32(nt_+4*i); a=u32(et_+4*i)
            M.exports.append((lnid,nid,a,k,lib,(VN if k else FN).get((lib,nid)) or (VN if k else FN).get((None,nid))))
        p+=sz
    p=base+M.it
    while p<base+M.ie:
        sz=rd(p,1)[0]; nf,nv,nt=struct.unpack('<HHH',rd(p+6,6))
        if sz==0x24: lnid,ln,fnt,fet,vnt,vet=struct.unpack('<6I',rd(p+12,24))
        else: lnid,ln,_,fnt,fet,vnt,vet=struct.unpack('<7I',rd(p+16,28))
        lib=cs(ln)
        for i in range(nf):
            nid=u32(fnt+4*i); M.imports.append((u32(fet+4*i)&~1,lnid,nid,0,lib,FN.get((lib,nid)) or FN.get((None,nid))))
        for i in range(nv):
            nid=u32(vnt+4*i); M.imports.append((u32(vet+4*i),lnid,nid,1,lib,VN.get((lib,nid)) or VN.get((None,nid))))
        p+=sz
    M.base=M.segs[0][2]; return M
M=[parse(m) for m in mods]
vexp={(e[0],e[1]):e[2] for m in M for e in m.exports if e[3]==1}
hle={};hv=[]
def var(ln,nid,lib,name):
    if (ln,nid) in vexp: return vexp[ln,nid]
    if (ln,nid) not in hle: hle[ln,nid]=0x80F00000+0x40*len(hle); hv.append('%08x %s %s'%(hle[ln,nid],lib,name or 'var_%08X'%nid))
    return hle[ln,nid]
# ---- headers of armrecomp, state moved into arc_ctx
os.makedirs(out+'/inc',exist_ok=True)
hs=''
for h in ('half.h','vfp.h','neon.h','recomp_rt.h'):
    t=open(f'{HERE}/ar/include/vitarecomp/{h}',encoding='utf-8-sig').read(); hs+=re.sub(r'/\*.*?\*/','',t,flags=re.S)+'\n'
hs=re.sub(r'^#include.*$','',hs,flags=re.M); hs=re.sub(r'^#(ifndef|define) VITARECOMP_\w+$','',hs,flags=re.M)
hs=re.sub(r'^#endif\s*$','',hs,flags=re.M) if hs.count('#if ')==0 else hs
hs=re.sub(r'^extern .*?;$','',hs,flags=re.M)
hs=re.sub(r'^(?!static)[a-z]\w* \**\w+\([^;{]*\);\s*$','',hs,flags=re.M)
hs=re.sub(r'static inline void vita_back_edge.*?\n}\n','',hs,flags=re.S)
hs=re.sub(r'typedef struct \{[^}]*\} vita_var_\w+;','',hs)
names=set(re.findall(r'static inline [\w ]+?\b(\w+)\(',hs))|set(re.findall(r'^[A-Z_0-9]+\((vita_neon_\w+),',hs,re.M))|{'vfp_cmp_f32','vfp_cmp_f64','vfp_mrs_apsr','vita_read32','vita_read16','vita_read8','vita_write32','vita_write16','vita_write8'}
NR=re.compile(r'\b('+'|'.join(sorted(names,key=len,reverse=True))+r')\(')
def addc(t): return re.sub(r'\(C, \)','(C)',NR.sub(r'\1(C, ',t))
hs=addc(hs); hs=re.sub(r'(static inline [^\n(]*)\(C(, )?(void)?',lambda m:m[1]+'(arc_ctx *restrict C'+('' if m[3] else ', '),hs)
open(out+'/inc/recomp_arc.h','w').write(open(HERE+'/glue_head.h').read()+hs+open(HERE+'/glue_tail.h').read())
# ---- instructions armrecomp leaves out
md=Cs(CS_ARCH_ARM,CS_MODE_THUMB|CS_MODE_V8); md.detail=True
import simd_extra
def fix(m):
    a,r,k=int(m[1],16),int(m[2],16),m[3]
    if k=='misc': return f'arc_unimpl(C, 0x{a:08X}u);'
    b=(r>>16).to_bytes(2,'little')+(r&0xffff).to_bytes(2,'little'); i=next(md.disasm(b,a),None)
    c=simd_extra.emit(i.mnemonic,i.op_str,r) if i else None
    if not c: stats.setdefault(i.mnemonic if i else '%08x'%r,[]).append(a); return f'arc_unimpl(C, 0x{a:08X}u);'
    return c
for m in M:
    stats={}; d=f'{out}/{m.name}'; os.makedirs(d,exist_ok=True)
    for f in glob.glob(d+'/*.c'): os.remove(f)
    subprocess.run([HERE+'/armrecomp','emit',f'{elfd}/{m.name}.elf',f'{d}/{m.name}.c','0'],check=True,stdout=open(d+'/emit.log','w'),env=dict(os.environ,VITARECOMP_EMIT_SPLIT='250'))
    stub={}
    for s,ln,nid,k,lib,nm in m.imports:
        if k==0: stub.setdefault(nid,s)
    stubs={int(x[1],16):int(x[2],16) for f in glob.glob(d+f'/{m.name}_imports/*.c') for x in [re.search(r'()vita_trap_import\(0x(\w+), 0x(\w+)',open(f).read())] if 0 or x and [0]} if 0 else {}
    vars_={nid:var(ln,nid,lib,nm) for s,ln,nid,k,lib,nm in m.imports if k==1}
    def conv(t):
        t=re.sub(r'(/\* [0-9A-F]+  (?:dmb|dsb) +\*/\n) +/\* nop \*/',r'\1    __atomic_thread_fence(__ATOMIC_SEQ_CST);',t)
        t=re.sub(r'\n +/\*[^\n]*\*/(?=\n)','',t); t=re.sub(r'/\* -+\n.*?-+ \*/\n','',t,flags=re.S)
        t=re.sub(r'vita_trap_unimpl\(0x([0-9A-F]+), 0x([0-9A-F]+), "(\S+)"\);',fix,t)
        t=re.sub(r'vita_trap_indirect\(0x([0-9A-F]+), \w+\);',r'arc_trap(C, 0x\1u);',t)
        t=re.sub(r'vita_hle_nid_([0-9A-F]+)\(\)',lambda x:'arc_import(C, 0x%su, 0x%08Xu)'%(x[1],stub[int(x[1],16)]),t)
        t=re.sub(r'vita_var_nid_([0-9A-F]+)',lambda x:'0x%08Xu'%vars_[int(x[1],16)],t)
        t=re.sub(r'\b(vita_func_[0-9A-F]+)\(\)',r'\1(C)',t); t=re.sub(r'\b(vita_func_[0-9A-F]+)\(void\)',r'\1(arc_ctx *restrict C)',t)
        t=re.sub(r'    vita_trace_fn\([^)]*\);\n','',t); t=re.sub(r'vita_dispatch\((0x\w+), ([^;]*)\);',r'ARC_DISPATCH(C, \2, \1u);',t)
        return addc(t)
    main=open(f'{d}/{m.name}.c').read(); hdr=open(f'{d}/{m.name}.h').read()
    H=f'#include "recomp_arc.h"\n#define ARC_MOD(x) {m.name}_##x\n'+'''extern arc_func *ARC_MOD(tab); extern const uint32_t ARC_MOD(lo), ARC_MOD(n);
#define ARC_DISPATCH(C, t, from) do { uint32_t _t = (t), _i = (_t - ARC_MOD(lo)) >> 1; arc_func _f; \\
  if (_i < ARC_MOD(n) && (_f = ARC_MOD(tab)[_i])) _f(C); else arc_dispatch_miss(C, _t, from); } while (0)\n'''
    funcs=re.findall(r'\{ (0x[0-9A-F]+)u, (vita_func_[0-9A-F]+) \}',main)
    H+=''.join(f'void {x}(arc_ctx *restrict C);\n' for x in sorted(set(re.findall(r'void (vita_func_[0-9A-F]+)\(void\);',hdr))|{f for _,f in funcs}))
    open(f'{d}/{m.name}.h','w').write(H)
    for f in sorted(glob.glob(f'{d}/{m.name}_[0-9]*.c')):
        t=conv(open(f).read()); open(f,'w').write(t)
    subprocess.run(['rm','-rf',f'{d}/{m.name}_imports'])
    # data words that hold an imported variable's address
    sites=re.findall(r'vita_var_site (\w+)\[\] = \{(.*?)\};',main,re.S); img=bytearray(m.b); nsite=0
    for nm,body in sites:
        nid=int(re.search(r'([0-9A-F]{8})',nm)[1],16)
        for a,ad in re.findall(r'\{ *(0x[0-9A-Fa-f]+)u?, *(0x[0-9A-Fa-f]+|\d+)u? *\}',body):
            a=int(a,16)
            for t,o,v,pa,fs,ms,fl,al in m.segs:
                if v<=a<v+fs: struct.pack_into('<I',img,o+a-v,(vars_[nid]+int(ad,0))&0xffffffff); nsite+=1
    c=f'#include "{m.name}.h"\n#include "arc_host.h"\n'
    q=lambda s:'0' if s is None else '"'+s+'"'
    c+='static const arc_import_entry imps[] = {\n'+''.join('{0x%08xu,0x%08xu,0x%08xu,%d,%s,%s},\n'%(s,ln,nid,k,q(lib),q(nm)) for s,ln,nid,k,lib,nm in m.imports)+'};\n'
    c+='static const arc_export_entry exps[] = {\n'+''.join('{0x%08xu,0x%08xu,0x%08xu,%d,%s,%s},\n'%(ln,nid,a,k,q(lib),q(nm)) for ln,nid,a,k,lib,nm in m.exports)+'};\n'
    f_=[(int(a,16),f) for a,f in funcs]
    c+='static const arc_func_entry fns[] = {\n'+''.join('{0x%08xu,%s,0},{0x%08xu,%s,0},\n'%(a,f,a|1,f) for a,f in f_)+'};\n'
    os.makedirs(d+'/seg',exist_ok=True); segs=[]
    for i,(t,o,v,pa,fs,ms,fl,al) in enumerate(m.segs):
        open(f'{d}/seg/{i}.bin','wb').write(img[o:o+fs]); segs.append((v,fs,ms))
        c+=f'__asm__(".section .rodata\\n.balign 16\\n.global {m.name}_seg{i}\\n{m.name}_seg{i}:\\n.incbin \\"{os.path.abspath(d)}/seg/{i}.bin\\"\\n.previous\\n"); extern const uint8_t {m.name}_seg{i}[];\n'
    c+='static const arc_segment segs[] = {'+','.join('{0x%08xu,%d,%d,%s_seg%d}'%(v,fs,ms,m.name,i) for i,(v,fs,ms) in enumerate(segs))+'};\n'
    pp=next((e[2] for e in m.exports if e[1]==0x70FBA1E7),0)
    B=m.base; z=lambda x:0 if x in(0,0xffffffff) else B+x
    c+='static const arc_module_info info = {%s,0x%08xu,0x%08xu,0x%08xu,%d,%d,0x%08xu,0x%08xu,0x%08xu,imps,%d,exps,%d};\n'%(q(m.modname),z(m.start),z(m.stop),z(m.tls) if m.tlsm else 0,m.tlsf,m.tlsm,pp,B,B,len(m.imports),len(m.exports))
    lo=f_[0][0]; c+=f'const uint32_t ARC_MOD(lo) = 0x{lo:08x}u, ARC_MOD(n) = {((f_[-1][0]-lo)>>1)+1}u;\n'+open(HERE+'/glue_mod.c').read()
    open(f'{d}/{m.name}.c','w').write(c)
    print(m.name,m.modname,'funcs',len(f_),'imports',len(m.imports),'exports',len(m.exports),'unnamed',sum(1 for x in m.imports if not x[5]),'var data words',nsite,'left out',{k:len(v) for k,v in stats.items()})
open(f'{out}/{mods[0]}.hlevars.txt','w').write('\n'.join(hv)+'\n'); print('\n'.join(hv))
