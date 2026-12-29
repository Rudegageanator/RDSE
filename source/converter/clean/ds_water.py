import os,sys,re,math,collections
import numpy as np
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
for _p in(H_,H_+'../tools'):
    if _p not in sys.path: sys.path.append(_p)
import ds_surf as SU, ops as V
class No(Exception): pass
PI_INV=0.31831
S=E=W=None
def tools():
    global S,E,W
    if S is None: S=SU.tools()['S']; E=S.E; import w2_eval as W_; W=W_
    return S
class Masks:
    def __enter__(s):
        P=S.P2; s.old=(P.__and__,P.__invert__); on=lambda x: x is True or isE(x) and x.op=='exec'
        def und(a,b):
            b=getattr(b,'x',b); return P(b if on(a.x) else a.x if on(b) else S.mk('and',a.x,b))
        P.__and__=und; P.__invert__=lambda a: P(S.mk('not',a.x)) if isE(a.x) and not on(a.x) else a
    def __exit__(s,*a): S.P2.__and__,S.P2.__invert__=s.old
isE=lambda x: isinstance(x,E)
num=lambda x: isinstance(x,(int,float)) and not isinstance(x,bool)
def kids(x):
    for y in x.a:
        if isE(y): yield y
        elif isinstance(y,S.P2) and isE(y.x): yield y.x
        elif isinstance(y,tuple):
            for z in y:
                if isE(z): yield z
def walk(x,f,stop=None):
    seen=set(); st=[x]
    while st:
        y=st.pop()
        if not isE(y) or y.id in seen: continue
        seen.add(y.id); f(y)
        if stop and stop(y): continue
        st+=list(kids(y))
terms=lambda x: terms(x.a[0])+terms(x.a[1]) if isE(x) and x.op=='+' else [x]
factors=lambda x: factors(x.a[0])+factors(x.a[1]) if isE(x) and x.op=='*' else [x]
FRAME={792:1.,796:0.,720:('CAM',0),724:('CAM',1),728:('CAM',2),768:('MISC',1),2400:('SUN',0),2404:('SUN',1),2408:('SUN',2)}
MOVING={'FRM+2912','FRM+2944','FRM+2560'}
def halves(x):
    if isE(x) and x.op=='h': return [('.lo',x.a[0]),('.hi',0.)]
    if isE(x) and x.op=='|':
        for a,b in((x.a[0],x.a[1]),(x.a[1],x.a[0])):
            if isE(a) and a.op=='&' and any(num(m) and int(m)&0xffff==0xffff for m in a.a) and isE(b) and b.op=='<<':
                q=first([b],lambda y: y.op=='*' and num(y.a[0]) and y.a[0]==255); return halves(next(y for y in a.a if isE(y)))[:1]+([('.b2',q[-1].a[1])] if q else [])
            if isE(a) and a.op=='h' and (isE(b) and b.op=='<<' or num(b)): return [('.lo',a.a[0]),('.hi',b.a[0].a[0] if isE(b) and isE(b.a[0]) and b.a[0].op=='h' else 0.)]
    return []
def vertex(h,mat,trials=80):
    S.run(h); VO=dict(S.VOUT); rng=__import__('random').Random(1); outs={}
    for k in sorted(VO):
        if k.startswith('o_a'):
            for i,y in enumerate(VO[k]):
                n='a%s.%s'%(k[3:],'xyzw'[i]); outs[n]=y; [outs.__setitem__(n+a,b) for a,b in halves(y)]
    FW={o:W.frame_words(y) for o,y in outs.items()}; wp=set().union(*[w for w in FW.values() if w&set(W.CAM)]); scr=set().union(*[W.frame_words(y) for y in VO.get('o_pos',())])-wp-set(W.CAM)-{W.TIME}
    def setup(A,zero):
        rows=[]; val={o:[] for o in outs}
        for t in range(trials):
            st={k:[rng.uniform(-1,1) for _ in range(4)] for k in W.STREAMS}; st[16]=[rng.uniform(-5,5) for _ in range(3)]+[1.]; st[W.QUT]=[.5,.5,.5,.75]; cam=[rng.uniform(-9,9) for _ in range(3)]; fr=dict(zip(W.CAM,cam)); fr.update({0x6e0:1.,0x6f4:1.,0x708:1.}); fr[W.TIME]=0. if zero else rng.uniform(0,50)
            R=[[1,0,0],[0,1,0],[0,0,1]] if A else W.rot(rng); tr=[rng.uniform(-9,9) for _ in range(3)] if A else [0,0,0]; c=W.Ctx(streams=st,frame=fr,mat={} if zero else mat,matrix=sum(([*R[i],tr[i]] for i in range(3)),[]))
            rows.append(st[16][:3]+tr+cam+sum((st[k] for k in W.STREAMS),[])+[R[i][j] for i in range(3) for j in range(3)]+[1.])
            for o,y in outs.items(): v=W.ev(y,c); v=W.F(v); val[o].append(0. if isinstance(v,tuple) or v!=v or abs(v)>1e20 else v)
        return rows,val
    names=['pos%d'%i for i in range(3)]+['tr%d'%i for i in range(3)]+['cam%d'%i for i in range(3)]+['s%d.%d'%(k,c) for k in W.STREAMS for c in range(4)]+['R%d%d'%(i,j) for i in range(3) for j in range(3)]+['one']
    ia=[j for j,n in enumerate(names) if n[0]!='R']; ib=[j for j,n in enumerate(names) if n[:2]!='tr']
    def fit(zero):
        A=setup(True,zero); B=setup(False,zero); r={}
        for o in outs:
            q=[]
            for I,D in((ia,A),(ib,B)): c,e=W.lsq([[w[j] for j in I] for w in D[0]],D[1][o]); q+=[{names[I[j]]:round(float(x),4) for j,x in enumerate(c) if abs(x)>1e-4},e]
            ta,ea,tb,eb=q; m=None
            if ea<1e-3:
                for i in range(3):
                    if {k:v for k,v in ta.items() if k!='one'}=={'pos%d'%i:1,'tr%d'%i:1,'cam%d'%i:-1}: m=('prel',i)
                    if {k:v for k,v in ta.items() if k!='one'}=={'pos%d'%i:1}: m=('loc',i)
                    for nm,j in(('tan',0),('bit',1),('nrm',2)) if eb<1e-3 else ():
                        for sg in(1.,-1.):
                            if (ta=={'one':sg*float(i==j)} or i!=j and ta=={}) and tb=={'R%d%d'%(i,j):sg}: m=(nm,i) if sg>0 else (nm,i,-1)
                for k in W.STREAMS if eb<1e-3 else ():
                    for cc in range(4):
                        if ta=={'s%d.%d'%(k,cc):1.} and tb.get('s%d.%d'%(k,cc))==1.: m=('str',k,cc)
                if m is None and eb<1e-3 and not FW[o]&scr and set(ta)<={'one'} and set(tb)<={'one'} and abs(ta.get('one',0)-tb.get('one',0))<1e-3: m=('const',ta.get('one',0.))
            r[o]=m
        return r
    r=fit(False); r0=None
    for k,v in r.items():
        if v is None:
            if halves(outs[k]): continue
            r0=r0 or fit(True)
            if r0[k] is not None: r[k]=('wave',r0[k])
    return r,outs
def links(hv,hp):
    import struct
    def table(h,at,n): p=struct.unpack_from('<Q',h,at)[0]; return [struct.unpack_from('<I',h,at+p+4*i)[0] for i in range(n)] if p else []
    o={x&255:x>>8&255 for x in table(hv,0x38,struct.unpack_from('<H',hv,0x56)[0])}; return {i:o.get(x&255) for i,x in enumerate(table(hp,0x30,struct.unpack_from('<I',hp,0x50)[0]))}
class Prog:
    def __init__(s,h,cb,tn,vm):
        s.cb=cb; s.tn=tn; s.vm=vm; s.O,s.bad,s.first=S.run(h,collapse=True); s._mo={}; s._tx={}
    def attr(s,x):
        if x.op.startswith('.') and len(x.op)==2:
            b=x.a[0]
            if isE(b) and b.op=='vtx': b=b.a[0]
            if isE(b) and re.match(r'i?a\d+$',b.op): return '%s.%s'%(b.op.lstrip('i'),x.op[1])
        if x.op=='&' and num(x.a[1]) and x.a[1]==255 and isE(x.a[0]) and x.a[0].op=='>>' and x.a[0].a[1]==16: a=s.attr(E('lo16',x.a[0].a[0])); return a[:-2]+'b2' if a else None
        if x.op in('lo16','hi16') and isE(x.a[0]):
            y=x.a[0]
            if y.op.startswith('.') and isE(y.a[0]):
                b=y.a[0]
                if b.op=='vtx': b=b.a[0]
                if isE(b) and re.match(r'i?a\d+$',b.op): return '%s.%s.%s'%(b.op.lstrip('i'),y.op[1],x.op[:2])
        return None
    def slot(s,t):
        l=S.label(t,s.cb) if isE(t) else None
        return int(l[1:]) if l and re.match(r'T\d+$',l) else None
    def moving(s,t): return (S.label(t.a[0],s.cb) if isE(t.a[0]) else None) in MOVING
    def mo(s,x):
        if not isE(x): return True
        if x.id in s._mo: return s._mo[x.id]
        s._mo[x.id]=True; r=s._mo_(x); s._mo[x.id]=r; return r
    def _mo_(s,x):
        if x.op=='dpp16': return s.mo(x.a[0])
        a=s.attr(x)
        if a: return s.vm.get(a) is not None
        l=S.label(x,s.cb)
        if l:
            if l.startswith('MAT+'): return int(l[4:])<s.cb
            if l[0]=='T' and l[1:].isdigit(): return True
            if l.startswith('FRM+'): return int(l[4:]) in FRAME
            return False
        if x.op=='T': return s.moving(x)
        if x.op.startswith('tex') and isE(x.a[0]) and x.a[0].op=='T' and s.slot(x.a[0]) is None: return s.moving(x.a[0])
        if x.op in('fpos','frontface','lane','exec','scc','bary','vindex','ld','vfetch','read_lane','texload','fmt_load','cmp') or x.op.startswith(('ud','v0_')) or re.match(r'i?a\d+$',x.op): return False
        return all(s.mo(y) for y in kids(x))
    def tex(s,x):
        if not isE(x): return False
        if x.id in s._tx: return s._tx[x.id]
        s._tx[x.id]=False
        if x.op.startswith('tex'):
            k=s.slot(x.a[0])
            if k is not None and not s.tn[k].split('/')[-1].startswith('default_water'): s._tx[x.id]=True; return True
        r=any(s.tex(y) for y in kids(x)); s._tx[x.id]=r; return r
def split_lerp(o):
    F=[]
    def f(x):
        for i in(0,1):
            p,v=x.a[i],x.a[1-i]
            if isE(p) and p.op=='*':
                for j in(0,1):
                    d,w=p.a[j],p.a[1-j]
                    if isE(d) and (d.op=='-' and d.a[1] is v): F.append((w,d.a[0],v,x)); return
    def chain(x):
        if isE(x) and x.op=='+':
            f(x)
            if not F: chain(x.a[0])
            if not F: chain(x.a[1])
    chain(o)
    if not F: return None
    w,l,v,n=F[0]; own=terms(n); return w,l,v,[t for t in terms(o) if t is not n and not any(t is u for u in own)]
def volume(P,v):
    A=[]; C=[]
    def f(x):
        if x.op=='exp2' and isE(x.a[0]) and x.a[0].op=='*' and num(x.a[0].a[0]) and abs(x.a[0].a[0]+1.4427)<1e-3:
            q=[y for y in factors(x.a[0].a[1]) if P.mo(y)]
            if q: A.append((q,x))
        if x.op=='*':
            for i in(0,1):
                r,q=x.a[i],x.a[1-i]
                if isE(r) and r.op=='rcp' and isE(q) and q.op=='+': C.append((r.a[0],q.a[1] if isE(q.a[0]) and q.a[0].op=='*' else q.a[0]))
    walk(v,f)
    if len(A)!=1 or len(A[0][0])!=1: raise No('volume: thickness found %d times'%len(A))
    e=A[0][0][0]; q=[b for a,b in C if a is e]
    if len(q)!=1: raise No('volume: scattered light found %d times'%len(q))
    sc=None; G=[]
    for t in terms(q[0]):
        if P.mo(t): G.append(t); continue
        fs=[y for y in factors(t) if isE(y) and P.mo(y)]
        if not fs or sc is not None: raise No('volume: scattered light has other terms')
        sc=fs
    if sc is None: raise No('volume: no scattered light')
    return e,sc,G,A[0][1]
def albedo(P,l):
    com=None; node={}; memo={}
    def pi(x):
        if num(x): return abs(x-PI_INV)<1e-4
        if not isE(x): return False
        if x.id in memo: return memo[x.id]
        memo[x.id]=False; memo[x.id]=any(pi(y) for y in x.a if num(y) or isE(y)); return memo[x.id]
    def f(x):
        nonlocal com
        if x.op!='*': return
        fs=factors(x); m=collections.Counter(y.id for y in fs if isE(y) and P.mo(y)); o=[y for y in fs if not(isE(y) and P.mo(y))]
        for y in fs:
            if isE(y): node[y.id]=y
        if m and o and any(pi(y) for y in o): com=m if com is None else com&m
    walk(l,f,stop=P.mo)
    return [node[i] for i in sorted(com.elements())] if com else None
def first(roots,test):
    o={}
    for r in roots: walk(r,lambda x: o.setdefault(x.id,x) if test(x) else None)
    return [o[i] for i in sorted(o)]
def rough_spec(P,o):
    rg=first(o,lambda x: x.op=='max' and num(x.a[0]) and abs(x.a[0]-.06)<1e-6 and P.mo(x.a[1])); sp=first(o,lambda x: x.op=='*' and num(x.a[0]) and abs(x.a[0]-.08)<1e-6 and P.mo(x.a[1]))
    if sp: return (rg[0].a[1] if rg else None),sp[0].a[1]
    f0=first(o,lambda x: x.op=='+' and num(x.a[1]) and 0<x.a[1]<.2 and any(num(y) and abs(y-(1-x.a[1]))<1e-6 for y in factors(x.a[0])))
    return (rg[0].a[1] if rg else None),(f0[0].a[1]/.08 if f0 else None)
def direction(P,o):
    C={}
    def f(x):
        if x.op=='rsqrt' and isE(x.a[0]):
            t=terms(x.a[0])
            if len(t)==3 and all(isE(y) and y.op=='*' and y.a[0] is y.a[1] for y in t):
                v=tuple(y.a[0] for y in t)
                if all(P.mo(y) for y in v) and any(P.tex(y) for y in v): C[x.id]=(x,v)
    for r in o: walk(r,f)
    if not C: return None
    inner=set()
    for i,(x,v) in C.items():
        for j,(y,_) in C.items():
            if i!=j and any(first([z],lambda q: q is y) for z in v if isE(z)): inner.add(j)
    top=[c for i,c in C.items() if i not in inner]
    if len(top)!=1: raise No('bump direction: %d of them'%len(top))
    return top[0][1]
def shore(P,w):
    o=[]
    def f(x):
        if x.op=='saturate' and isE(x.a[0]) and x.a[0].op=='*':
            a,b=x.a[0].a
            for r,d in((a,b),(b,a)):
                if isE(r) and r.op=='rcp' and isE(r.a[0]) and (S.label(r.a[0],P.cb) or '').startswith('MAT+') and isE(d) and not P.mo(d): o.append(d)
    walk(w,f); return o
class Put:
    still=False
    def __init__(s,P): s.P=P; s.g=V.G(); s.at={}; s.sub={}; s.notes=set(); s.stream=set()
    def inp(s,n,k): return s.g.node('IN',V.IN.index(n),k)
    def bit(s,c): return s.x(c)
    def x(s,x):
        g=s.g
        if isinstance(x,bool): return g.c(1. if x else 0.)
        if isinstance(x,int) and abs(x)>=1<<23: x=S.asfloat(x)
        if num(x): return g.c(float(x))
        if isinstance(x,S.P2): return s.x(x.x)
        if not isE(x): raise No(type(x).__name__)
        if x.id in s.at: return s.at[x.id]
        r=s.at[x.id]=s.x_(x); return r
    def x_(s,x):
        g=s.g; P=s.P
        if x.id in s.sub: return s.sub[x.id]
        a=P.attr(x)
        if a:
            m=P.vm.get(a)
            if a[-2:]=='b2' and m and m[0]=='str': s.stream.add(m[1]); return s.inp('COL1RAW',m[2])*255.
            if m is None: raise No('vertex value %s'%a)
            if m[0]=='vx' or m[0]=='wave' and m[1][0]!='prel' and not s.still:
                try: v=PutV(g,P,s.stream); v.at=s.__dict__.setdefault('vat',{}); r=v.x(P.vo[a]); s.notes.add('waves'); return r
                except (No,KeyError) as e:
                    if m[0]=='vx': raise No('vertex value %s: %s'%(a,e))
                    s.notes.add('waves of the mesh left out: %s'%e); m=m[1]
            if m[0]=='wave': m=m[1]
            if m[0]=='prel': return s.inp('VD',m[1])
            if m[0]=='loc': s.notes.add('round'); return s.inp('VD',m[1])/s.inp('OSC',0)
            if m[0] in('nrm','tan','bit'): r=s.inp({'nrm':'NW','tan':'TW','bit':'BW'}[m[0]],m[1]); return -r if len(m)>2 else r
            if m[0]=='const': return g.c(float(m[1]))
            if m[0]=='str':
                k,c=m[1],m[2]
                if k in(32,48): s.stream.add(k); return s.inp('COL1RAW',c)
                if k in(64,80): s.stream.add(k); return s.inp('UV',c+2*(k==80)) if c<2 else g.c(0)
            raise No('vertex value %s %s'%(a,m))
        l=S.label(x,P.cb)
        if l:
            if l.startswith('MAT+'): return g.node('m',int(l[4:]))
            if l.startswith('FRM+') and int(l[4:]) in FRAME: f=FRAME[int(l[4:])]; return g.c(f) if num(f) else s.inp(*f)
            raise No(l)
        o=x.op; q=x.a
        if o=='dpp16': return s.x(q[0])
        if o=='-' and isE(q[1]) and q[1].op=='|' and first([q[1]],lambda y: y.op=='dpp16'): return s.x(q[0])
        if o.startswith('.'):
            t=q[0]
            if not(isE(t) and t.op.startswith('tex')): raise No('part of %s'%(t.op if isE(t) else t))
            c='xyzw'.index(o[1]); k=P.slot(t.a[0])
            if k is None:
                w=S.label(t.a[0].a[0],P.cb) if isE(t.a[0]) and isE(t.a[0].a[0]) else None
                if w=='FRM+2912': return s.inp('WAVE',c)
                if w in MOVING: return g.c(.5)
                raise No('picture of the frame')
            if P.tn[k].split('/')[-1].startswith('default_water'): return g.c(.5)
            w=first(t.a[1:],lambda y: y.op=='cube_sc')
            if w: return g.node('CU',k,*(s.x(y).i for y in w[-1].a[:3]),(s.x(t.a[-1]) if t.op=='texl' else g.c(0)).i,c)
            return g.node('S',k,s.x(t.a[1]).i,s.x(t.a[2]).i,c) if t.op in('tex','texb','texg') and not first(t.a[1:3],lambda y: y.op=='dpp16') else g.node('S0',k,s.x(t.a[1]).i,s.x(t.a[2]).i,c)
        if o=='sel':
            if isinstance(q[0],bool): return s.x(q[1])
            return g.node('SEL',s.x(q[0]).i,s.x(q[1]).i,s.x(q[2]).i)
        if o=='and': return g.node('MIN',s.x(q[0]).i,s.x(q[1]).i)
        if o=='not': return 1.-s.x(q[0])
        if o in('|','&'):
            def part(z,m): return isE(z) and z.op=='&' and any(num(t) and (int(t)&0xffffffff)==m for t in z.a)
            oth=lambda z: z.a[1] if num(z.a[0]) else z.a[0]
            if o=='|' and (part(q[0],0x7fffffff) or part(q[1],0x7fffffff)):
                b,a_=(q[0],q[1]) if part(q[0],0x7fffffff) else (q[1],q[0])
                if part(a_,0x80000000): u=g.node('ABS',s.x(oth(b)).i); return g.node('SEL',g.node('GT',g.c(0).i,s.x(oth(a_)).i).i,(-u).i,u.i)
            if o=='&' and part(x,0x7fffffff): return g.node('ABS',s.x(oth(x)).i)
            if all(isE(z) and z.op in('<','<=','>','>=','==','!=','|','&','and','not') or isinstance(z,(bool,S.P2)) for z in q): return g.node('MAX' if o=='|' else 'MIN',s.x(q[0]).i,s.x(q[1]).i)
            raise No("bits %s"%[(z.op,[y if num(y) else y.op for y in z.a]) if isE(z) else z for z in q])
        A=[s.x(y) for y in q]
        if o=='+': return A[0]+A[1]
        if o=='-': return A[0]-A[1]
        if o=='*': return A[0]*A[1]
        if o=='/': return A[0]/A[1]
        if o=='neg': return -A[0]
        if o in('<','<=','>','>='): return {'<':A[0]<A[1],'<=':A[0]<=A[1],'>':A[0]>A[1],'>=':A[0]>=A[1]}[o]
        if o in('==','!='): e=g.node('MIN',(A[0]<=A[1]).i,(A[0]>=A[1]).i); return e if o=='==' else 1.-e
        U={'saturate':'SAT','sqrt':'SQRT','rsqrt':'RSQ','rcp':'RCP','abs':'ABS','exp2':'EXP2','log2':'LOG2','frac':'FRAC','fract_f32':'FRAC','sin':'SIN'}
        if o in U: return g.node(U[o],A[0].i)
        if o=='cos': return g.node('SIN',(A[0]+math.pi/2).i)
        if o=='floor': return A[0]-g.node('FRAC',A[0].i)
        if o in('round','round_ne'): r=A[0]+.5; return r-g.node('FRAC',r.i)
        if o in('max','min'): return g.node(o.upper(),A[0].i,A[1].i)
        mx=lambda a,b: g.node('MAX',a.i,b.i); mn=lambda a,b: g.node('MIN',a.i,b.i)
        if o=='clamp': return mn(mx(A[0],A[1]),A[2])
        if o=='med3_f32': return mx(mn(A[0],A[1]),mn(mx(A[0],A[1]),A[2]))
        raise No(o)
    def prod(s,L):
        r=s.x(L[0])
        for y in L[1:]: r=r*s.x(y)
        return r
class PutV(Put):
    def __init__(s,g,P,stream): s.P=type('P',(),dict(cb=P.cb,vm={},attr=lambda q,x: None))(); s.tn=P.tn; s.g=g; s.at={}; s.sub={}; s.notes=set(); s.stream=stream; s.cb=P.cb
    def x_(s,x):
        g=s.g; o=x.op; q=x.a
        if o=='ld':
            p=W.ptrkind(q[0]); k=q[1]
            if not num(k): raise No('vertex: place worked out')
            k=int(k)
            if p==('mat',) and k<s.cb: return g.node('m',k)
            if p==('matrix',): return g.c(1. if k in(0,20,40) else 0.)
            if p==('inst',): return g.c(0.)
            if p==('frame',) and k in FRAME: f=FRAME[k]; return g.c(f) if num(f) else s.inp(*f)
            raise No('vertex: number %s %s'%(p,k))
        if o=='vfetch':
            p=W.ptrkind(q[0]); c=q[-1]
            if p and p[0]=='stream' and num(c):
                k,c=p[1],int(c)
                if k==16: return s.inp('WP0',c) if c<3 else g.c(1.)
                if k==W.QUT: return g.c(.75 if c==3 else .5)
                if k in(32,48): s.stream.add(k); return s.inp('COL1RAW',c)
                if k in(64,80): s.stream.add(k); return s.inp('UV',c+2*(k==80)) if c<2 else g.c(0.)
            raise No('vertex: stream')
        if o in('.x','.y','.z','.w') and isE(q[0]) and q[0].op.startswith('tex'):
            t=q[0]; d=t.a[0].a[0] if isE(t.a[0]) and t.a[0].op=='T' else None; k=int(d.a[1])-s.cb if isE(d) and d.op=='ld' and W.ptrkind(d.a[0])==('mat',) and num(d.a[1]) else -1
            if k<0: return g.c(.5) if isE(d) and d.op=='ld' and W.ptrkind(d.a[0])==('frame',) else s.no('vertex: picture')
            if s.tn[k//32].split('/')[-1].startswith('default_water'): return g.c(.5)
            return g.node('S0',k//32,s.x(t.a[1]).i,s.x(t.a[2]).i,'.x.y.z.w'.index(o)//2)
        if o in('+','-','*','/','neg','sel','|','&','and','not','<','<=','>','>=','==','!=') or o in('saturate','sqrt','rsqrt','rcp','abs','exp2','log2','frac','fract_f32','sin','cos','floor','round','round_ne','max','min','clamp','med3_f32'):
            if o in('|','&') and not all(isE(z) and z.op in('<','<=','>','>=','==','!=','|','&','and','not') or isinstance(z,(bool,S.P2)) for z in q): raise No('vertex: bits')
            return Put.x_(s,x)
        raise No('vertex: '+o)
    def no(s,t): raise No(t)
def axes(s,n,num):
    q=Put(s.P); q.still=True; q.sub={k:q.inp('DEPTH',0) for k in s.sub}; o=order_(q,[q.x(y) for y in n],num); X=[s.x(y) for y in n]; return [X[i] for i in o]
def order_(s,X,num):
    g=s.g; ids=[x.i for x in X]; n=60; r=np.random.RandomState(4); E_=V.sample(4,n); I=E_['I']
    def lean(t,u,v,q=0): z=np.full((4,n),.5); z[0]=.62; return z
    E_['tex']=lean; I['WAVE'][:]=.5; I['UV'][:]=.3; I['WP'][:]=2.; I['VD'][:]=1.; I['CAM'][:]=1.; I['MISC'][1][:]=.3; I['COL1RAW'][:]=.6; I['DEPTH'][:]=1.; I['VT'][:]=.5
    for up in(False,True):
        N=r.normal(size=(3,n))
        if up: N[:]=np.array([0.,1.,0.])[:,None]
        N/=np.linalg.norm(N,axis=0); T=r.normal(size=(3,n)); T-=N*(N*T).sum(0); T/=np.linalg.norm(T,axis=0); B=np.cross(N.T,T.T).T
        for k,w in(('NW',N),('TW',T),('BW',B)): I[k][:3]=w
        v=V.ev(g.N,ids,E_,num); w=np.array([v[i] for i in ids]); w=w/np.linalg.norm(w,axis=0); R=np.zeros((3,3))
        for i in range(3):
            for k in range(3): A=np.stack([T[k],N[k],np.zeros(n)+1e-9],1); c=np.linalg.lstsq(A,w[i],rcond=None)[0]; R[i,k]=np.abs(A@c-w[i]).max()
        o=[int(np.argmin(R[:,k])) for k in range(3)]
        if sorted(o)==[0,1,2] and max(R[o[k],k] for k in range(3))<1e-3: return o
    raise No('axes of the bump direction')
def water(P,num_):
    o=list(P.O[0][:3]); T=[split_lerp(y) for y in o]
    if all(p is None for p in T): T=[(0.,None,y,[]) for y in o]
    elif None in T: raise No('colour is not sun + lerp(volume, layers, cover)')
    c=T[0][0]
    if any(p[0] is not c for p in T): raise No('another cover in each colour')
    vol=[volume(P,p[2]) for p in T]; alb=[albedo(P,p[1]) if p[1] is not None else None for p in T]; rg,sp=rough_spec(P,o); n=direction(P,o)
    if rg is None or sp is None: raise No('roughness or specular not found')
    s=Put(P); g=s.g; D=s.inp('DEPTH',0)
    for r in o:
        for d in shore(P,r): s.sub[d.id]=D
    zero=g.c(0.); cov=s.x(c); A=[s.prod(a) if a else zero for a in alb]; ex=[s.x(v[0]) for v in vol]; sc=[s.prod(v[1]) for v in vol]
    G=[zero]*3
    if any(v[2] for v in vol):
        for k,v in enumerate(vol):
            if v[2]: q=s.x(v[2][0]); [q:=q+s.x(t) for t in v[2][1:]]; G[k]=q*(1.-s.x(v[3]))/g.node('MAX',ex[k].i,g.c(1e-6).i)
    N=axes(s,n,num_) if n else [s.inp('NW',k) for k in range(3)]
    k=4*math.pi/100; ab=[g.node('MAX',(e/100.-q*k).i,g.c(1e-5).i) for e,q in zip(ex,sc)]
    return s,'water',[*A,s.x(rg),s.x(sp),cov,*N,*G,g.c(1.),*[q*k for q in sc],*ab]
def own_light(P,x):
    o=[]
    fog=lambda y: isE(y) and y.op in('.w','.x','.y','.z') and isE(y.a[0]) and y.a[0].op=='texl' and isE(y.a[0].a[0]) and P.slot(y.a[0].a[0]) is None and not P.moving(y.a[0].a[0])
    def go(fs,d=0):
        fs=[y for y in fs if not fog(y)]
        if not fs: return
        if all(P.mo(y) for y in fs): o.append(fs); return
        k=[y for y in fs if not P.mo(y)]
        if len(k)==1 and isE(k[0]) and k[0].op=='+' and d<40:
            for t in terms(k[0]): go([y for y in fs if y is not k[0]]+factors(t),d+1)
    for t in terms(x):
        if not fog(t): go(factors(t))
    return o
def total(s,L):
    r=s.g.c(0.)
    for fs in L: r=r+s.prod(fs)
    return r
def light(P,num_):
    s=Put(P); g=s.g; o=P.O[0]; L=[own_light(P,y) for y in o[:3]]
    if not any(L): raise No('no light of its own')
    if not P.mo(o[3]): raise No('cover')
    a=s.x(o[3]); c=[total(s,q) for q in L]
    if P.sky: a=1.-a
    else: c=[x*a for x in c]
    if P.mix==2: a=g.c(0.)
    z=g.c(0.); return s,'light',[z,z,z,g.c(1.),z,a,z,g.c(1.),z,*c,g.c(1.)]
def glass(P,num_):
    o=P.O[0]; alb=[albedo(P,y) for y in o[:3]]
    if not any(alb): return light(P,num_)
    rg,sp=rough_spec(P,o[:3]); n=direction(P,o[:3]); s=Put(P); g=s.g
    if not P.mo(o[3]): raise No('cover')
    N=axes(s,n,num_) if n else [s.inp('NW',k) for k in range(3)]
    if rg is None: s.notes.add('roughness not found: 1'); rg=1.
    return s,'glass',[*(s.prod(a) if a else g.c(0.) for a in alb),s.x(rg),s.x(.5 if sp is None else sp),s.x(o[3]),*N,*(total(s,own_light(P,y)) for y in o[:3]),g.c(1.)]
KINDS={'water':water,'skybox':light,'pbr':glass,'simple':light}
MIX={0:'solid',1:'over',2:'added',7:'over'}
def head(cm):
    import struct
    if cm not in _H:
        with open(SU.res(cm) if os.path.exists(SU.res(cm)) else SU.where(cm),'rb') as f: _H[cm]=struct.unpack('<8I',f.read(32))
    w=_H[cm]; return dict(queue=w[1],cut=w[2]&1,mix=w[3])
_H={}
_L={}
def side(L,i,c):
    with Masks(): return side_(L,i,c)
def side_(L,i,c):
    vs,ps=SU.text(L,i,True),SU.text(L,i+1,True); vm,vo=vertex(vs,{4*k:x for k,x in enumerate(c['num'])}); ln=links(L[i][1],L[i+1][1]); at=lambda d: {'a%d%s'%(n,k[k.index('.'):]):v for n,o in ln.items() for k,v in d.items() if k.split('.')[0]=='a%s'%o}
    P=Prog(ps,len(c['num'])*4,c['tex'],at(vm)); P.vo=at(vo)
    for a,m in P.vm.items():
        if m is None and '.'==a[-2]:
            try: PutV(V.G(),P,set()).x(P.vo[a]); P.vm[a]=('vx',)
            except (No,KeyError,TypeError): pass
    return P,P.vo,ps
def moved(P,s):
    w={m[1][1]:a for a,m in P.vm.items() if m and m[0]=='wave' and m[1][0]=='prel'}
    if len(w)<3: return None
    g=V.G(); v=PutV(g,P,set())
    try: d=[v.x(P.vo[w[k]])+v.inp('CAM',k)-v.inp('WP0',k) for k in range(3)]
    except No as e: s.notes.add('mesh stands still: %s'%e); return None
    z=g.c(0.); return g.N,[*(x.i for x in d),*(x.i for x in(g.c(1.),g.c(1.),z,z,z,g.c(1.),z,z,z,g.c(1.)))]
def lifted(cm):
    c=SU.read(cm); h=head(cm); key=(c['csdr'],tuple(c['num']),h['mix'],h['cut'])
    if key in _L: return _L[key]
    tools(); r=_L[key]={}
    try:
        L=SU.parts(c['csdr']); sh=c['csdr'].split('/')[4]; hole=None; k0=2 if sh=='skybox' and len(L)>=6 else 4 if sh=='pbr' and len(L)>=8 and h['mix'] else 0
        if sh not in KINDS or sh!='water' and not h['mix'] and sh!='skybox': raise No('kind %s, solid'%sh)
        if k0 and h['cut']:
            P,_,ps=side(L,0,c); s=Put(P); s.bit; T=SU.tools()['K'].tests(ps,len(c['num'])*4); hole=[s.g,[s.x(x).i for x in T]]
        P,vo,_=side(L,k0,c); P.sky=sh=='skybox'; P.mix=h['mix']; s,kind,out=KINDS[sh](P,c['num'])
        if hole:
            g=s.g; at={}; N=hole[0].N
            for i in V.order(N,hole[1]): n=N[i]; m={x:at[x].i for x in V.args(n)}; at[i]=g.node(*((n[0],n[1],m[n[2]],m[n[3]],n[4]) if n[0] in('S','S0') else (n[0],*(m[x] for x in n[1:])) if n[0] not in('c','m','IN') else n))
            for x in hole[1]: out[12]=out[12]*(1.-at[x])
            if hole[1]: kind+='_cut'
        mv=moved(P,s) if kind=='water' else None; r.update(kind=kind,N=s.g.N,out=[x.i for x in out],notes=sorted(s.notes),stream=sorted(s.stream),bad=P.bad,sky=P.sky,move=mv)
    except (No,V.Cannot,SU.No) as x: r['why']=str(x)[:160]
    except (KeyError,ValueError,IndexError,TypeError,AttributeError,FileNotFoundError) as x: r['why']=type(x).__name__+' '+str(x)[:140]
    return r
SIZES={'water':(16,),'water_move':(16,),'glass':(8,16),'glass_cube':(16,),'light':(8,16),'sky':(8,16),'sky_cut':(8,)}
FAMS=['','water','glass','light','sky']; MOVE=16
SKY=8
def shape(p):
    c=SU.read(p); r=lifted(p)
    if 'why' in r: return None
    tx=c['tex']; one={i:tx.index(t) for i,t in enumerate(tx) if tx.index(t)!=i}; same=lambda N: [(n[0],one.get(n[1],n[1]))+tuple(n[2:]) if n[0] in('S','S0','CU') else n for n in N]
    cut=r['kind'].endswith('_cut'); fam=r['kind'].split('_')[0]; fam='sky' if fam=='light' and r['sky'] else fam; b=V.build(same(r['N']),r['out'],c['num'],(1.,)*4)
    if b.get('bad') is not None and b['bad']>.02: raise V.Cannot('the list gives other numbers (%.3g)'%b['bad'])
    rows=[list(x) for x in b['rows']]; pics=list(b['pics']); top=b['top']; rows[0][3]=int(rows[0][3])|(SKY if r['sky'] else 0)
    if not cut: rows[0][2]=0
    if r.get('move'):
        m=V.build(same(r['move'][0]),r['move'][1],c['num'],(1.,)*4,pics=pics); rows[0][2]=len(rows); rows+=[list(x) for x in m['rows']]; pics=list(m['pics']); top=max(top,m['top']); b['diff']=max(b['diff'] or 0,m['diff'] or 0); b['reads']|=m['reads']; b['ops_move']=m['ops']
    var=fam+('_move' if r.get('move') else '')+('_cut' if cut else '')+('_cube' if b['cube'] is not None else ''); size=next((k for k in SIZES.get(var,()) if top<=k),None)
    if size is None: raise V.Cannot('no machine M_ops_%s with %d places'%(var,top))
    return dict(b,rows=rows,pics=pics,places=size,top=top,family=fam,machine='M_ops_%s%d'%(var,size),cut=cut,kind=r['kind'],notes=r['notes'],stream=r['stream'],sky=r['sky'])
def recipe(p):
    import hashlib
    c=SU.read(p); b=shape(p)
    if b is None: return None
    n='ops_'+hashlib.md5(repr((b['rows'],b['machine'])).encode()).hexdigest()[:12]; mk=(b['cube'] is not None)+2*FAMS.index(b['family'])+MOVE*('_move' in b['machine']); SU.LISTS[n]=(b['places'],mk,[tuple(float(x) for x in r) for r in b['rows']])
    o=dict(master=n,pictures={'T%d'%i:c['tex'][t] for i,t in enumerate(b['pics']) if t<len(c['tex'])},numbers={},colours={},cut=b['cut'],two_sided=c['two'],glow=bool(int(b['rows'][0][3])&4),paint='COL1RAW' in b['reads'],uv1='UV1' in b['reads'],own4=False,cubes=[],known=True,why='',diff=b['diff'],steps=b['ops'],places=b['places'],
        machine=b['machine'],stream=b['stream'],notes=b['notes'],sun='SUN' in b['reads'])
    if b['cube'] is not None and b['cube']<len(c['tex']): o['pictures']['C0']=c['tex'][b['cube']]; o['cubes']=['C0']
    return o
