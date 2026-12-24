import re
def regs(op,q): return None
def lanes(q): return 2 if q else 1
def emit(mn,op,raw):
    o=[x.strip() for x in re.sub(r'[\[\]]','',op).split(',')]
    base,_,ty=mn.partition('.')
    R={'sb':'r9','sl':'r10','fp':'r11','ip':'r12'}
    g=lambda x:R.get(x,x)
    if base=='ldrexd': return f'{{ uint64_t _v = arc_ldrexd(C, {g(o[2])}); {g(o[0])} = (uint32_t)_v; {g(o[1])} = (uint32_t)(_v >> 32); }}'
    if base=='strexd': return f'{g(o[0])} = arc_strexd(C, {g(o[3])}, {g(o[1])}, {g(o[2])});'
    if base=='vmsr': return f'C->fpscr = {g(o[1])}; fpscr_n = C->fpscr >> 31; fpscr_z = (C->fpscr >> 30) & 1; fpscr_c = (C->fpscr >> 29) & 1; fpscr_v = (C->fpscr >> 28) & 1;'
    def D(x): n=int(x[1:]); return 2*n if x[0]=='q' else n
    q=lambda x:x[0]=='q'
    n=int(re.sub(r'\D','',ty.split('.')[0])) if ty else 0; s=ty[:1]=='s'
    X='xl_s' if s else 'xl_u'
    if not o[0][0] in 'dq': return None
    d=D(o[0])
    def three(e): # same size, element expression with a,b
        w=lanes(q(o[0])); m=64//n; a,b=D(o[1]),D(o[2])
        return f'{{ uint64_t _r[2] = {{0,0}}; for (int _k = 0; _k < {w}; _k++) for (int _i = 0; _i < {m}; _i++) {{ int64_t a = {X}(XQ({a}+_k),_i,{n}), b = {X}(XQ({b}+_k),_i,{n}); _r[_k] |= ((uint64_t)({e}) & {(1<<n)-1}ull) << (_i*{n}); }} for (int _k = 0; _k < {w}; _k++) XQ({d}+_k) = _r[_k]; }}'
    if base=='vrhadd': return three('(a + b + 1) >> 1')
    if base=='vhadd': return three('(a + b) >> 1')
    if base=='vabd' and ty[0] in 'su': return three('a > b ? a - b : b - a')
    if base=='vqdmulh': return three(f'(2 * a * b) >> {n} == {1<<(n-1)} ? {(1<<(n-1))-1} : (2 * a * b) >> {n}')
    if base in('vqrshrun','vqshrun','vqmovun'):
        sh=int(o[2].lstrip('#'),0) if base!='vqmovun' else 0; a=D(o[1]); rnd=(1<<(sh-1)) if base=='vqrshrun' else 0; h=n//2
        return f'{{ uint64_t _r = 0; for (int _i = 0; _i < {64//h}; _i++) {{ int64_t a = ((int64_t)xl_s(XQ({a}+_i/{64//n}),_i%{64//n},{n}) + {rnd}) >> {sh}; a = a < 0 ? 0 : a > {(1<<h)-1} ? {(1<<h)-1} : a; _r |= (uint64_t)a << (_i*{h}); }} XQ({d}) = _r; }}'
    if base in('vaddl','vsubl','vaddw'):
        a,b=D(o[1]),D(o[2]); w=2*n; m=64//w
        aa=f'xl_u(XQ({a}+_i/{m}),_i%{m},{w})' if base=='vaddw' else f'{X}(XQ({a}),_i,{n})'
        return f'{{ uint64_t _r[2] = {{0,0}}; for (int _i = 0; _i < {64//n}; _i++) {{ int64_t a = {aa}, b = {X}(XQ({b}),_i,{n}); _r[_i/{m}] |= ((uint64_t)(a {"-" if base=="vsubl" else "+"} b) & {(1<<w)-1}ull) << ((_i%{m})*{w}); }} XQ({d}) = _r[0]; XQ({d}+1) = _r[1]; }}'
    if base=='vshll':
        a=D(o[1]); w=2*n; m=64//w; sh=int(o[2].lstrip('#'),0)
        return f'{{ uint64_t _r[2] = {{0,0}}; for (int _i = 0; _i < {64//n}; _i++) _r[_i/{m}] |= (((uint64_t)(int64_t){X}(XQ({a}),_i,{n}) << {sh}) & {(1<<w)-1}ull) << ((_i%{m})*{w}); XQ({d}) = _r[0]; XQ({d}+1) = _r[1]; }}'
    if base=='vuzp' and ty=='32' and q(o[0]):
        a=D(o[1]); return f'{{ uint64_t p = XQ({d}), t = XQ({d}+1), u = XQ({a}), w = XQ({a}+1); XQ({d}) = (p & 0xFFFFFFFFull) | (t << 32); XQ({d}+1) = (u & 0xFFFFFFFFull) | (w << 32); XQ({a}) = (p >> 32) | (t & 0xFFFFFFFF00000000ull); XQ({a}+1) = (u >> 32) | (w & 0xFFFFFFFF00000000ull); }}'
    if mn=='vcvt.f32.s32':
        a=D(o[1]); fb=int(o[2].lstrip('#'),0)
        return f'{{ for (int _k = 0; _k < {lanes(q(o[0]))}; _k++) {{ uint64_t v = XQ({a}+_k); float x = (float)(int32_t)v / {1<<fb}.0f, y = (float)(int32_t)(v >> 32) / {1<<fb}.0f; uint32_t p, t; memcpy(&p,&x,4); memcpy(&t,&y,4); XQ({d}+_k) = p | ((uint64_t)t << 32); }} }}'
    return None
