#!/usr/bin/env python3
"""halfpass.py <glsl in> <glsl out>: takes out the step-by-step 16-bit rounding of the Vita's half registers.
A half that is written and then read in the same program goes through a float variable; the packed form stays only
where something reads the register whole. Files with jumps keep the packed registers, with the GPU's own conversion."""
import os,re,sys
W=re.compile(r'^(\s*)([PSTIO])\[(\d+)\] = \(\2\[\3\] & 0x(\w+)u\) \| \(h16\((.+)\) << (\d+)\);$')
F=re.compile(r'^\s*([PSTIO])\[(\d+)\] = ')
R=re.compile(r'f16tof32\(([PSTIO])\[(\d+)\](?: >> (\d+))?\)')
def run(t):
    t=t.replace('\nuint h16(float f) {','\nuint h16(float f) { return f32tof16(f); }\nuint h16_exact(float f) {',1)
    i=t.index('bool PR0 = false'); head,body=t[:i],t[i:]
    if re.search(r'\bskip\b|if \(!PR\d\) \{|\belse\b|\bgoto\b',body): return t,0
    ok=set(); used=set(); out=[]; n=0
    for l in body.split('\n'):
        if l.lstrip().startswith('//'): out.append(l); continue
        def rd(m):
            nonlocal n
            k=(m[1],m[2],'h' if m[3]=='16' else 'l')
            if m[3] not in (None,'0','16') or k not in ok: return m[0]
            n+=1; return 'H_%s%s%s'%k
        m=W.match(l)
        if m:
            k=(m[2],m[3],'h' if m[6]=='16' else 'l'); assert m[6] in ('0','16') and m[4]==('0000FFFF' if m[6]=='16' else 'FFFF0000'),l
            e=R.sub(rd,m[5]); used.add(k); ok.add(k)
            out.append(f'{m[1]}H_{k[0]}{k[1]}{k[2]} = {e}; {l.strip().replace(m[5],"H_%s%s%s"%k)}'); continue
        f=F.match(l)
        l2=R.sub(rd,l)
        if f: ok-={(f[1],f[2],'l'),(f[1],f[2],'h')}
        elif 'h16(' in l or re.search(r'\b[PSTIO]\[[a-z]\w*\] = ',l) and 'for (int q' not in l: raise SystemExit('unknown line: '+l)
        elif 'for (int q' in l: ok-={k for k in ok if k[0]==re.search(r'([PSTIO])\[q\]',l)[1]}
        out.append(l2)
    d=''.join(f'float H_{a}{b}{c};\n' for a,b,c in sorted(used))
    return head+d+'\n'.join(out),n
if __name__=='__main__':
    a,b=sys.argv[1:3]; os.makedirs(b,exist_ok=True); tot=jm=0
    for f in sorted(os.listdir(a)):
        if f[-4:] not in('vert','frag'): continue
        s=open(f'{a}/{f}').read(); o,n=run(s); tot+=n; jm+='skip' in s[s.index('bool PR0'):]
        open(f'{b}/{f}','w').write(o)
    print(b,'halves forwarded',tot,'with jumps',jm)
