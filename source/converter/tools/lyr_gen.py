import re,sys
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); sys.setrecursionlimit(200000)
import sh_trace as S, lv_mats6 as M6
_tr=S.translate
FACE=['front']
def _translate(line):
    return [q.replace('(A == B)','EQ(A,B)') if q.startswith('m = ballot(') else q for q in _tr(line.replace('asuint(ff ? 1.0f : -1.0f)','0x3f800000' if FACE[0]=='front' else "E('face')"))]
class Real:
    pass
REAL=Real()
def EQ(a,b): return REAL if num(a) and num(b) and a!=b else a==b
S.EQ=EQ
S.translate=_translate
for _k in('cube_tc','cube_sc','cube_ma','cube_id'): setattr(S,_k,S.fn(_k))
class _Lanes:
    def __init__(s): s.d={}
    def _k(s,i): return ('n',int(i)) if num(i) else ('e',i.id) if isE(i) else ('o',id(i))
    def __setitem__(s,i,v): s.d[s._k(i)]=v
    def __getitem__(s,i): return s.d.get(s._k(i),0)
_run=S.run
def _run2(*a,**k):
    S.lds_lane=_Lanes(); return _run(*a,**k)
S.run=_run2
def face_rule(h):
    O,bad,first=S.run(h,collapse=True); vn=set(vnormal(O))
    FACE[0]='sym'
    try: O,bad,first=S.run(h,collapse=True)
    finally: FACE[0]='front'
    F=S.NODES.get(('face',))
    if F is None: return False
    flipped=set(); sgn=0
    for c in S.ORDER:
        if not any(y is F for y in c.a if isE(y)): continue
        if not(c.op in('!=','==') and len(c.a)==2 and ((c.a[0] is F and num(c.a[1]) and c.a[1]==0) or (c.a[1] is F and num(c.a[0]) and c.a[0]==0))):
            raise Unsupported('face register used as %s'%c.op)
        for u in S.ORDER:
            if not any(y is c for y in u.a if isE(y)): continue
            if u.op!='sel' or u.a[0] is not c or any(y is c for y in u.a[1:]): raise Unsupported('face test used by %s'%u.op)
            b,a=(u.a[1],u.a[2]) if c.op=='!=' else (u.a[2],u.a[1])
            neg=isE(a) and ((a.op=='neg' and a.a[0] is b) or (a.op=='-' and num(a.a[0]) and a.a[0]==0 and a.a[1] is b))
            k=leaf(b)
            if not neg or k is None: raise Unsupported('back face changes something other than a vertex value sign')
            if k in vn: flipped.add(k)
            elif k[3]=='f': sgn+=1
            else: raise Unsupported('back face flips vertex value %s'%(k,))
    if flipped==vn and sgn==0: return 'B'
    if flipped!=vn or sgn!=1: raise Unsupported('back face flips %d normal components and %d signs'%(len(flipped),sgn))
    return True
_sel=S.sel
def _sel2(c,b,a):
    if c is REAL: return a
    if isinstance(c,bool): return b
    return _sel(c,b,a)
S.sel=_sel2
num=S.num; isE=M6.isE; walk=M6.walk; has_tex=M6.has_tex
def leaf(x):
    k=M6.leaf(x)
    if k: return k
    if isE(x) and len(x.op)==2 and x.op[0]=='.' and isE(x.a[0]) and x.a[0].op=='vtx' and isE(x.a[0].a[0]): return ('uv',x.a[0].a[0].op,x.op[1],'f')
    return None
def inst_offset(x):
    if not(isE(x) and x.op=='ld' and isE(x.a[0]) and x.a[0].op=='ld' and x.a[0].a[1]==16): return None
    b=x.a[0].a[0]
    if not(isE(b) and b.op=='ld' and isE(b.a[0]) and b.a[0].op=='ud0' and b.a[1]==16): return None
    o=x.a[1]; k=0
    while isE(o) and o.op=='+' and num(o.a[1]): k+=o.a[1]; o=o.a[0]
    if isE(o) and o.op=='*' and leaf(o.a[0]) is not None: return int(k)
    return None
class Unsupported(Exception): pass
import json as _json
FADE=_json.load(open('E:/DemonsSouls/source/nexus_ue/export_lyr/fade.json'))
def copysign_parts(x):
    if not(isE(x) and x.op=='|' and len(x.a)==2 and all(isE(y) and y.op=='&' and len(y.a)==2 for y in x.a)): return None
    sg=mg=None
    for y in x.a:
        for i in(0,1):
            c=y.a[i]
            if num(c) and float(c).is_integer():
                m=int(c)&0xffffffff
                if m==0x80000000: sg=y.a[1-i]
                elif m==0x7fffffff: mg=y.a[1-i]
    return (sg,mg) if sg is not None and mg is not None else None
def ld_desc(x,d=0):
    if num(x): return '%d'%x
    if not isE(x) or d>4: return '?'
    if x.op=='ld': return 'ld(%s,%s)'%(ld_desc(x.a[0],d+1),ld_desc(x.a[1],d+1) if num(x.a[1]) else 'var')
    return x.op
LEAF={}
def leaves_under(x):
    out=set()
    def f(y):
        k=leaf(y)
        if k: out.add((k,y.id))
    walk(x,f); return out
def flat(x,op):
    if isE(x) and x.op==op: return flat(x.a[0],op)+flat(x.a[1],op)
    return [x]
WPF={'FRM+720':'x','FRM+724':'y','FRM+728':'z'}
def rel_leaves(roots,cb):
    r={}
    def f(x):
        if x.op=='+':
            for i,j in((0,1),(1,0)):
                lb=S.label(x.a[i],cb) if isE(x.a[i]) else None; k=leaf(x.a[j])
                if lb in WPF and k is not None: r[k]=WPF[lb]
    for y in roots:
        if isE(y): walk(y,f)
    return r
class Gen:
    def __init__(s,cb,frame,leafmap=None,probe=False):
        s.leafmap=LEAF if leafmap is None else leafmap; s.probe=probe; s.cb=cb; s.sgn=False; s.rel={}; s.wp=False; s.cam=False; s.nothr=False; s.osc=False; s.time=False; s.svp=False; s.lines=[]; s.names={}; s.used_leaves=set(); s.slots=set(); s.consts=set(); s.inst=set(); s.frame=frame; s.frame_used=False
    def lit(s,x):
        if isinstance(x,bool): raise Unsupported('bool value')
        t='%.9g'%float(x); return t if ('.' in t or 'e' in t or 'n' in t) else t+'.0'
    def e(s,x):
        if num(x): return s.lit(x)
        if isinstance(x,S.P2): return s.e(x.x)
        if not isE(x): raise Unsupported(type(x).__name__)
        if x.id in s.names: return s.names[x.id]
        if x.id in s.frame:
            s.frame_used=True; v=s.frame[x.id]
            if v=='SGN' and not s.sgn:
                s.sgn=True; bp=s.frame.get('_bp',{}); keep=dict(s.frame)
                if set(bp)!=set('xyz'): raise Unsupported('bitangent sign without its cross product')
                for k2,v2 in keep.items():
                    if v2=='SGN': s.frame[k2]='1.0'
                comp=[]
                for ax in 'xyz':
                    f=bp[ax]; w=f[0]
                    for y in f[1:]: w=S.mk('*',w,y)
                    comp.append(s.e(w))
                s.frame.clear(); s.frame.update(keep)
                s.lines.append('float SGN = ((dot(float3(%s, %s, %s), BW) >= 0.0) ? 1.0 : -1.0);'%tuple(comp))
            return v
        if x.op=='+':
            t=flat(x,'+')
            if len(t)==3 and all(isE(y) and y.op=='*' and y.a[0] is y.a[1] for y in t):
                ks=sorted(inst_offset(y.a[0]) if inst_offset(y.a[0]) is not None else -1 for y in t)
                if ks[0] in(0,4,8) and ks==[ks[0],ks[0]+16,ks[0]+32]:
                    s.osc=True; return '(OSC.%s * OSC.%s)'%('xyzw'[ks[0]//4],'xyzw'[ks[0]//4])
            for i,j in((0,1),(1,0)):
                lb=S.label(x.a[i],s.cb) if isE(x.a[i]) else None; k=leaf(x.a[j])
                if lb in WPF and k is not None and s.rel.get(k)==WPF[lb]: s.wp=True; return 'WP.'+WPF[lb]
        k=leaf(x)
        if k and k in s.rel:
            s.wp=True; s.cam=True; return '(WP.%s - CAM.%s)'%(s.rel[k],s.rel[k])
        if k:
            s.used_leaves.add(k)
            if s.probe: return 'LF_%s_%s_%s'%(k[1],k[2],k[3])
            if k not in s.leafmap: raise Unsupported('vertex value %s'%(k,))
            return s.leafmap[k]
        lb=S.label(x,s.cb)
        if lb:
            if lb.startswith('MAT+'): n=int(lb[4:]); s.consts.add(n); return 'M(%d)'%n
            if lb=='FRM+768': s.time=True; return 'TIMEin'
            raise Unsupported(lb)
        n=inst_offset(x)
        if n is not None:
            if n<64: raise Unsupported('instance matrix read')
            s.inst.add(n); return 'INST%d'%n
        a=x.a; o=x.op
        if o.startswith('tex'):
            lb=S.label(a[0],s.cb) if isE(a[0]) else None
            if not lb and isE(a[0]) and a[0].op=='T' and isE(a[0].a[0]) and S.label(a[0].a[0],s.cb) in('FRM+2912','FRM+2880'):
                nm='s%d'%x.id; s.lines.append('float4 %s = float4(0.5, 0.5, 1.0, 1.0);'%nm); s.names[x.id]=nm; return nm
            if not lb or not re.match(r'T\d+$',lb): raise Unsupported('picture not from the material record')
            sl=int(lb[1:]); s.slots.add(sl)
            if o not in('tex','texb','texg','texl'): raise Unsupported(o)
            nm='s%d'%x.id; s.lines.append('float4 %s = SMP(T%d, float2(%s, %s));'%(nm,sl,s.e(a[1]),s.e(a[2]))); s.names[x.id]=nm; return nm
        if o.startswith('.'):
            if isE(a[0]) and a[0].op.startswith('tex'): return '%s.%s'%(s.e(a[0]),'rgba'['xyzw'.index(o[1])])
            if isE(a[0]) and a[0].op=='fpos':
                if o in('.x','.y'): s.svp=True; return 'SVP.'+o[1]
                if o=='.w': s.svp=True; return '(SVP.w / 100.0)'
            raise Unsupported('component of '+str(a[0].op if isE(a[0]) else a[0]))
        if o=='-' and isE(a[1]) and a[1].op=='+' and (a[1].a[0] is a[0] or a[1].a[1] is a[0]):
            b=a[1].a[1] if a[1].a[0] is a[0] else a[1].a[0]; ex='(-%s)'%s.e(b)
        elif o=='|' and copysign_parts(x):
            sa,mb=copysign_parts(x); ex='((%s < 0.0) ? (-abs(%s)) : abs(%s))'%(s.e(sa),s.e(mb),s.e(mb))
        elif o in('|','&') and all(isE(y) and y.op in('<','<=','>','>=','==','!=','|','&') for y in a):
            ex='%s(%s, %s)'%('max' if o=='|' else 'min',s.e(a[0]),s.e(a[1]))
        elif o=='sel':
            c,b,d=a
            if s.nothr and isE(c) and c.op in('>=','<=','>','<') and num(c.a[1]) and abs(c.a[1]-0.95)<1e-6 or s.nothr and isE(c) and c.op in('>=','<=','>','<') and num(c.a[1]) and abs(c.a[1]-0.05)<1e-6:
                ex=s.e(d if (isE(d) or num(d)) and not(num(d) and d in(0,1)) else b)
            elif isinstance(c,bool): ex=s.e(b)
            elif num(c): ex=s.e(b) if c else s.e(d)
            else: ex='((%s) ? (%s) : (%s))'%(s.e(c),s.e(b),s.e(d))
        elif o in('+','-','*','/'): ex='(%s %s %s)'%(s.e(a[0]),o,s.e(a[1]))
        elif o in('<','<=','>','>=','==','!='): ex='((%s %s %s) ? 1.0 : 0.0)'%(s.e(a[0]),o,s.e(a[1]))
        elif o=='neg': ex='(-%s)'%s.e(a[0])
        elif o=='rcp': ex='(1.0 / %s)'%s.e(a[0])
        elif o in('saturate','rsqrt','sqrt','log2','exp2','abs','floor','round','max','min','clamp','sin','cos'): ex='%s(%s)'%(o,', '.join(s.e(y) for y in a))
        elif o in('frac','fract_f32'): ex='frac(%s)'%s.e(a[0])
        elif o=='med3_f32': p,q,r=[s.e(y) for y in a]; ex='max(min(%s, %s), min(max(%s, %s), %s))'%(p,q,p,q,r)
        elif o in('and','or'): raise Unsupported(o)
        elif o=='ld' and ld_desc(x) in('ld(ld(ud0,40),0)','ld(ld(ud0,40),4)'):
            ex=s.lit(FADE['a' if x.a[1]==0 else 'b'])
        elif o=='ld': raise Unsupported('ld '+ld_desc(x))
        else: raise Unsupported(o)
        nm='v%d'%x.id; s.lines.append('float %s = %s;'%(nm,ex)); s.names[x.id]=nm; return nm
STREAM={'v48':'COL1','v64':'UV0','v80':'UV1'}
def _vf_src(x):
    r=[]
    def f(y):
        if y.op=='vfetch' and not r:
            a=y.a[0]
            if isE(a) and a.op=='ld' and num(a.a[1]):
                b=a.a[0]; bn=('v' if b.a[1]==0 else 'i%d'%b.a[1]) if isE(b) and b.op=='ld' and isE(b.a[0]) and b.a[0].op=='ud8' else '?'
                r.append((bn+str(a.a[1]),y.a[-1]))
            else: r.append(('?',y.a[-1]))
    walk(x,f); return r[0] if r else None
def _parts(x,sh=0,out=None):
    out={} if out is None else out
    if not isE(x): return out
    if x.op=='|': _parts(x.a[0],sh,out); _parts(x.a[1],sh,out)
    elif x.op=='&': _parts(x.a[0],sh,out)
    elif x.op=='<<' and num(x.a[1]): _parts(x.a[0],sh+int(x.a[1]),out)
    elif x.op=='h': out[('half',sh//16)]=_vf_src(x.a[0])
    elif x.op in('clamp','round'): out[('byte',sh//8)]=_vf_src(x)
    else: out[('word',sh)]=_vf_src(x)
    return out
_vsc={}
def vs_leafmap(vs):
    if vs in _vsc: return _vsc[vs]
    S.run(vs); V=dict(S.VOUT); T={}; TA={}
    for k,v in V.items():
        if not k.startswith('o_a'): continue
        for c,comp in zip('xyzw',v):
            for p,src in _parts(comp).items():
                TA.setdefault(k,{})[(c,)+p]=src
                if src and src[0] in STREAM: T.setdefault((c,)+p,set()).add(src)
    m=_LM(T,TA); _vsc[vs]=m; return m
def _key(k):
    if k[0]=='uv' and k[3] in('lo16','hi16'): return (k[2],'half',0 if k[3]=='lo16' else 1)
    if k[0]=='uv' and k[3]=='f': return (k[2],'word',0)
    if k[0]=='col': return (k[2],'byte',k[3])
    return None
def _u16(x):
    if not(isE(x) and x.op=='*'): return False
    k,y=(x.a[0],x.a[1]) if num(x.a[0]) else (x.a[1],x.a[0])
    return num(k) and isE(y) and abs(k-1/65535)<1e-9 and y.op=='sdwa_sel'
def ps_reads(roots):
    out={}; u16=set()
    def f(x):
        k=leaf(x)
        if k and _key(k):
            q=_key(k)
            if k[0]=='col' and _u16(x): u16.add(k[1:]); q=(k[2],'byte',2*k[3])
            out.setdefault(k[1],set()).add(q)
    for r in roots:
        if isE(r): walk(r,f)
    return out,u16
class _LM(dict):
    def __init__(s,T,TA=None): dict.__init__(s); s.T=T; s.TA=TA or {}; s.RS={}; s.U16=set()
    def clear_for(s,RS,U16):
        dict.clear(s); s.RS=RS; s.U16=U16
    def layout(s,k,key):
        need=s.RS.get(k[1])
        if not need: return set()
        c=set()
        for a,lay in s.TA.items():
            if all(lay.get(q) for q in need) and lay.get(key) and lay[key][0] in STREAM: c.add(lay[key])
        return c
    def __missing__(s,k):
        if k[0]=='uv' and k[3] in('lo16','hi16'): key=(k[2],'half',0 if k[3]=='lo16' else 1)
        elif k[0]=='uv' and k[3]=='f': key=(k[2],'word',0)
        elif k[0]=='col': key=(k[2],'byte',k[3]*(2 if k[1:] in s.U16 else 1))
        else: raise KeyError(k)
        c=s.T.get(key,set())
        if len(c)>1: c=s.layout(k,key)
        if len(c)!=1: raise KeyError(k)
        st,ch=next(iter(c)); return STREAM[st]+'.'+('rgba'[ch] if STREAM[st]=='COL1' else 'xy'[ch])
    def __contains__(s,k):
        try: s[k]; return True
        except KeyError: return False
def gbuf(O):
    if 0 not in O or 1 not in O: raise Unsupported('no G-buffer targets 0 / 1')
    B0=M6.bytes_of(O[0][0],{}); B1=M6.bytes_of(O[1][0],{})
    alb=[M6.unsrgb(M6.inner(B0.get(k))) for k in(0,1,2)]
    if any(a is None for a in alb): raise Unsupported('colour bytes not 255*pow(x,1/2.2)')
    ao=M6.unbyte(M6.inner(B0.get(3))) if 3 in B0 else None
    rg=M6.unbyte(M6.inner(B1.get(3))) if 3 in B1 else None
    return alb,ao,rg
def has_mat(x,cb,seen=None):
    seen=set() if seen is None else seen
    if not isE(x) or x.id in seen: return False
    seen.add(x.id); lb=S.label(x,cb)
    if lb: return lb.startswith('MAT+')
    return any(has_mat(y,cb,seen) for y in x.a if isE(y))
def vnormal(O):
    if 3 not in O: raise Unsupported('no target 3 (vertex normal)')
    r=[]
    def f(x):
        if x.op=='rcp' and isE(x.a[0]):
            t=flat(x.a[0],'+')
            if len(t)==3 and all(isE(y) and y.op=='abs' for y in t): r.append(x)
    walk(O[3][0],f)
    if not r: raise Unsupported('vertex normal not found in target 3')
    rc=r[0]; args=[y.a[0] for y in flat(rc.a[0],'+')]
    nums=[]
    def g(x):
        if x.op=='*' and (x.a[0] is rc or x.a[1] is rc): nums.append((x.id,x.a[1] if x.a[0] is rc else x.a[0]))
    walk(O[3][0],g); nums=[y for i,y in sorted(nums,key=lambda p:p[0])]
    if len(nums)<2 or any(all(n is not a for a in args) for n in nums[:2]): raise Unsupported('octahedral numerators not found')
    z=[a for a in args if a is not nums[0] and a is not nums[1]]
    if len(z)!=1: raise Unsupported('octahedral z not found')
    out=[nums[0],nums[1],z[0]]
    if any(leaf(y) is None for y in out): raise Unsupported('vertex normal is not plain vertex data')
    return [leaf(y) for y in out]
def normal_terms(O,cb):
    Nord=vnormal(O); Nk=set(Nord)
    cands=[]
    def f(x):
        if x.op=='rsqrt':
            t=flat(x.a[0],'+')
            if len(t)==3 and all(isE(y) and y.op=='*' and y.a[0] is y.a[1] for y in t): cands.append((x.id,[y.a[0] for y in t]))
    walk(O[1][0],f)
    if not cands: raise Unsupported('world normal not found')
    def isframe(y):
        return isE(y) and not has_tex(y) and not has_mat(y,cb) and bool(leaves_under(y))
    why='no candidate'
    for cid,comps in sorted(cands,key=lambda p:-p[0]):
        try:
            per=[]
            for c in comps:
                terms=flat(c,'+'); row={}
                if len(terms)!=3: raise Unsupported('world normal component is not 3 terms')
                for t in terms:
                    fs=flat(t,'*'); fr=[y for y in fs if isframe(y)]; co=[y for y in fs if not isframe(y)]
                    if not fr or not co: raise Unsupported('normal term without frame / value')
                    if len(fr)==1 and leaf(fr[0]) in Nk: kind='N'
                    elif len(fr)==1 and leaf(fr[0]) is not None: kind='T'
                    else: kind='B'
                    if kind in row: raise Unsupported('normal terms not N, T, B')
                    row[kind]=(fr,co)
                if set(row)!={'N','T','B'}: raise Unsupported('normal terms %s'%sorted(row))
                per.append(row)
            out={}
            for kind in 'TBN':
                cs=[tuple(sorted(y.id if isE(y) else ('c',y) for y in r[kind][1])) for r in per]
                if len(set(cs))!=1: raise Unsupported('normal coefficient differs between components')
                co=per[0][kind][1]; v=co[0]
                for y in co[1:]: v=S.mk('*',v,y)
                out[kind]=v
            frame={}
            for r in per:
                fr=r['N'][0][0]; ax='xyz'[Nord.index(leaf(fr))]
                frame[fr.id]='NW.'+ax
                frt=r['T'][0]
                if len(frt)==1: frame[frt[0].id]='TW.'+ax
                frb=r['B'][0]
                if len(frb)==1: frame[frb[0].id]='BW.'+ax
                else:
                    for y in frb:
                        k=leaf(y)
                        if k and k[3]=='f': frame[y.id]='SGN'; frame.setdefault('_bp',{})[ax]=[z for z in frb if z is not y]
            return (out['T'],out['B'],out['N']),frame
        except Unsupported as e: why=str(e)
    raise Unsupported(why)
HDR=['// Read from the original surface program %s by tools/lyr_all.py (tools/lyr_gen.py + tools/sh_trace.py); see ../README.md. Body of a function / custom node.',
     '// M(n): number n of this slot\'s "constants" in layers.json. SMP(Tn, uv): sample texture Tn of the slot (col: sRGB -> linear, all others: linear).',
     '// UV0, UV1, COL1 (0..1 rgba): vertex data. INSTn: per-instance number (0 unless known). Normal: tangent space, sign as stored in the texture.',
     '// NW / TW / BW (only where the program uses the frame itself, e.g. slope layers): normal / tangent / bitangent in program world axes (y up).',
     '// TSS (two-sided programs): Unreal TwoSidedSign, the back-face rule read from the program (lyr_gen.face_rule). SVP: Unreal SvPosition (pixel place).']
def metal_of(O):
    if 2 not in O: return None
    r=[]
    def f(x):
        if x.op=='<<' and num(x.a[1]) and x.a[1]==8 and isE(x.a[0]) and x.a[0].op=='clamp':
            y=x.a[0].a[0]
            if isE(y) and y.op=='+' and num(y.a[1]) and y.a[1]==0.5 and isE(y.a[0]) and y.a[0].op=='*' and num(y.a[0].a[0]) and y.a[0].a[0]==15:
                z=y.a[0].a[1]
                if isE(z) and z.op=='saturate': r.append(z.a[0])
    walk(O[2][0],f)
    return r[0] if len(r)==1 else None
def colour_pictures(roots,cb):
    seen=set(); out=set()
    def f(x):
        if not isE(x) or x.id in seen: return
        seen.add(x.id)
        if x.op.startswith('tex'):
            lb=S.label(x.a[0],cb) if isE(x.a[0]) else None
            if lb and re.match(r'T\d+$',lb): out.add(int(lb[1:]))
            return
        for y in x.a:
            if isE(y): f(y)
            elif isinstance(y,tuple): [f(z) for z in y]
    for r in roots: f(r)
    return sorted(out)
def generate(h,cb,metal=metal_of,leafmap=None,probe=False,vs=None,nothr=False):
    if leafmap is None and vs and not probe: leafmap=vs_leafmap(vs)
    two=('asuint(ff ?' in open(S.H+h+'.hlsl').read()) and face_rule(h)
    O,bad,first=S.run(h,collapse=True)
    if bad: raise Unsupported('%d statements not understood'%bad)
    alb,ao,rg=gbuf(O)
    nrm,frame=normal_terms(O,cb)
    if isinstance(leafmap,_LM): leafmap.clear_for(*ps_reads([y for o in O.values() for y in o]))
    g=Gen(cb,frame,leafmap,probe); g.rel=rel_leaves(list(alb)+[ao,rg]+list(nrm),cb); g.nothr=nothr
    A=[g.e(y) for y in alb]; asl=colour_pictures(alb,cb); Rg=g.e(rg) if rg is not None else None; Ao=g.e(ao) if ao is not None else None
    N=[g.e(y) for y in nrm]
    mo=metal(O) if metal else None; Mt=g.e(mo) if mo is not None else None
    body=list(g.lines)
    if g.cam: body.insert(0,'float3 CAM = CAMin.xzy / 100.0;')
    if g.svp: body.insert(0,'float4 SVP = Parameters.SvPosition;')
    if g.osc: body.insert(0,'float3 OSC = float3(length(OSXin), length(OSZin), length(OSYin));')
    if g.frame_used:
        body.insert(0,'float3 TW = Parameters.TangentToWorld[0].xzy; float3 BW = Parameters.TangentToWorld[1].xzy; float3 NW = Parameters.TangentToWorld[2].xzy;')
    if two:
        if g.frame_used: body.insert(1,'NW = NW * TSS;')
        body.insert(0,'float TSS = Parameters.TwoSidedSign;')
        N=['(TSS * %s)'%N[0],N[1] if two=='B' else '(TSS * %s)'%N[1],N[2]]
    body+=['BaseColor = float3(%s, %s, %s);'%tuple(A),'Roughness = saturate(%s);'%(Rg or '0.5'),'AO = saturate(%s);'%(Ao or '1.0'),
           'Metallic = saturate(%s);'%(Mt or '0.0'),'float3 nn = float3(%s, %s, %s);'%tuple(N),'Normal = normalize(nn);']
    ren={}; cnt=[0,0]
    def rn(m):
        k=m.group(0)
        if k not in ren:
            i=0 if k[0]=='v' else 1; cnt[i]+=1; ren[k]='%s%d'%(k[0],cnt[i])
        return ren[k]
    txt='\n'.join(body); txt=re.sub(r'\b[vs]\d+\b',rn,txt)
    lm=g.leafmap; nm=lambda k: 'LF' if probe else lm[k]
    cols=sorted({nm(k)[5] for k in g.used_leaves if nm(k).startswith('COL1.')})
    return dict(two_sided=bool(two),albedo_slots=asl,body=txt,header='\n'.join(HDR)%h,slots=sorted(g.slots),consts=sorted(g.consts),reads_col1=cols,
                reads_uv1=any(nm(k).startswith('UV1') for k in g.used_leaves),wp=g.wp,cam=g.cam,svp=g.svp,osc=g.osc,time=g.time,inst=sorted(g.inst),frame=g.frame_used,leaves=sorted(g.used_leaves))
