import math,struct,random,sys
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import sh_trace as S
E=S.E; num=S.num
class Bits(int): pass
def fbits(x):
    if isinstance(x,Bits) or (isinstance(x,int) and not isinstance(x,bool)): return int(x)&0xffffffff
    return struct.unpack('<I',struct.pack('<f',float(x)))[0]
def bfloat(x):
    if isinstance(x,Bits): return struct.unpack('<f',struct.pack('<I',int(x)&0xffffffff))[0]
    return x
def F(x):
    x=bfloat(x)
    return float(x) if not isinstance(x,tuple) else x
class Ctx:
    def __init__(s,streams=None,frame=None,mat=None,matrix=None,attrs=None,tex=0.5):
        s.st=streams or {}; s.fr=frame or {}; s.mat=mat or {}; s.m=matrix or [1,0,0,0,0,1,0,0,0,0,1,0]; s.at=attrs or {}; s.tex=tex; s.memo={}
def ptrkind(x):
    if not isinstance(x,E): return None
    if x.op=='ld' and isinstance(x.a[0],E) and x.a[0].op=='ud8' and num(x.a[1]):
        return {0:('streams',),8:('frame',),16:('inst',),24:('mat',)}.get(int(x.a[1]),('ud8',int(x.a[1])))
    if x.op=='ld' and isinstance(x.a[0],E) and x.a[0].op=='ud0' and num(x.a[1]):
        return {8:('frame',),24:('mat',)}.get(int(x.a[1]),('ud0',int(x.a[1])))
    if x.op=='ld' and num(x.a[1]):
        p=ptrkind(x.a[0])
        if p==('streams',): return ('stream',int(x.a[1]))
        if p==('inst',) and int(x.a[1])==16: return ('matrix',)
    return None
def ev(x,c):
    if isinstance(x,bool): return x
    if num(x): return x
    if isinstance(x,S.P2): return ev(x.x,c)
    if isinstance(x,tuple): return tuple(ev(y,c) for y in x)
    if not isinstance(x,E): return 0.0
    if x.id in c.memo: return c.memo[x.id]
    r=_ev(x,c); c.memo[x.id]=r; return r
def _ev(x,c):
    o=x.op; a=x.a
    if o=='ld':
        p=ptrkind(a[0]); off=ev(a[1],c)
        if p is None or not num(off): return 0.0
        off=int(off)
        if p==('frame',): return c.fr.get(off,0.0)
        if p==('mat',): return c.mat.get(off,0.0)
        if p==('matrix',): return c.m[off//4] if off<48 and off%4==0 else 0.0
        return 0.0
    if o=='vfetch':
        p=ptrkind(a[0])
        if p and p[0]=='stream':
            n=ev(a[-1],c); v=c.st.get(p[1],[0.0]*4); return v[int(n)] if num(n) and int(n)<4 else 0.0
        return 0.0
    if re.match(r'i?a\d+$',o): return c.at.get(o,(0.0,0.0,0.0,0.0))
    if o.startswith('.'):
        v=ev(a[0],c); i='xyzw'.index(o[1])
        return F(v[i]) if isinstance(v,tuple) else 0.0
    if o.startswith('tex') or o=='cmp': return (c.tex,)*4
    if o in('ud0','ud8') or o.startswith('ud') or o.startswith('v0_'): return 0.0
    if o=='vtx': return ev(a[0],c)
    if o=='T': return 0.0
    v=[ev(y,c) for y in a]
    try:
        if o in('&','|','^','<<','>>','~'):
            p=[fbits(y) for y in v]
            r={'&':lambda:p[0]&p[1],'|':lambda:p[0]|p[1],'^':lambda:p[0]^p[1],'<<':lambda:(p[0]<<(p[1]&31))&0xffffffff,'>>':lambda:p[0]>>(p[1]&31),'~':lambda:(~p[0])&0xffffffff}[o]()
            return Bits(r)
        f=[F(y) for y in v]
        if o=='+': return f[0]+f[1]
        if o=='-': return f[0]-f[1]
        if o=='*': return f[0]*f[1]
        if o=='/': return f[0]/f[1] if f[1] else 0.0
        if o=='neg': return -f[0]
        if o in('<','<=','>','>=','==','!='): return {'<':f[0]<f[1],'<=':f[0]<=f[1],'>':f[0]>f[1],'>=':f[0]>=f[1],'==':f[0]==f[1],'!=':f[0]!=f[1]}[o]
        if o=='sel': return v[1] if (v[0] if isinstance(v[0],bool) else F(v[0])) else v[2]
        if o=='saturate': return min(1.0,max(0.0,f[0]))
        if o=='rcp': return 1/f[0] if f[0] else 1e30
        if o=='rsqrt': return 1/math.sqrt(f[0]) if f[0]>0 else 1e30
        if o=='sqrt': return math.sqrt(f[0]) if f[0]>0 else 0.0
        if o=='log2': return math.log2(f[0]) if f[0]>0 else -1e30
        if o=='exp2': return 2**min(f[0],120)
        if o=='abs': return abs(f[0])
        if o=='floor': return math.floor(f[0])
        if o in('round','round_ne'): return float(round(f[0]))
        if o in('frac','fract_f32'): return f[0]-math.floor(f[0])
        if o=='max': return max(f)
        if o=='min': return min(f)
        if o=='clamp': return min(max(f[0],f[1]),f[2])
        if o=='med3_f32': return sorted(f)[1]
        if o=='sin': return math.sin(f[0])
        if o=='cos': return math.cos(f[0])
        if o=='sdwa_sel':
            b=fbits(v[0]); k=int(f[1]); signed=bool(v[2]) if len(v)>2 else False
            r=(b>>(8*k))&0xff if k<4 else (b>>(16*(k-4)))&0xffff
            if signed: r=r-(1<<(8 if k<4 else 16)) if r>=(1<<((8 if k<4 else 16)-1)) else r
            return float(r)
    except (OverflowError,ValueError,ZeroDivisionError,TypeError): return 0.0
    return 0.0
import re
QUT=128
CAM=(0x2d0,0x2d4,0x2d8)
TIME=0x300
STREAMS=(32,48,64,80)
def rot(rng):
    q=[rng.gauss(0,1) for i in range(4)]; n=math.sqrt(sum(t*t for t in q)); w,x,y,z=[t/n for t in q]
    return [[1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y)],[2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x)],[2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)]]
def lsq(X,y):
    import numpy as np
    X=np.array(X); y=np.array(y); c,res,rk,sv=np.linalg.lstsq(X,y,rcond=None); err=float(np.abs(X@c-y).max()); return c,err
def frame_words(x):
    out=set(); seen=set(); st=[x]
    while st:
        y=st.pop()
        if not isinstance(y,E) or y.id in seen: continue
        seen.add(y.id)
        if y.op=='ld' and ptrkind(y.a[0])==('frame',) and num(y.a[1]): out.add(int(y.a[1]))
        st.extend(z for z in y.a if isinstance(z,E))
    return out
def classify(h,mat=None,trials=80,seed=1):
    O,bad,first=S.run(h); V=dict(S.VOUT); rng=random.Random(seed)
    outs=[(k,i) for k in sorted(V) if k.startswith('o_a') for i in range(4)]
    FW={o:frame_words(V[o[0]][o[1]]) for o in outs}; wp=set().union(*[w for w in FW.values() if w&set(CAM)])
    SCREEN=set().union(*[frame_words(y) for y in V.get('o_pos',())])-wp-set(CAM)-{TIME}
    def setup(kind,zero=False):
        rows=[]; vals={o:[] for o in outs}
        for t in range(trials):
            st={k:[rng.uniform(-1,1) for i in range(4)] for k in STREAMS}; st[16]=[rng.uniform(-5,5) for i in range(3)]+[1.0]; st[QUT]=[0.5,0.5,0.5,0.75]
            cam=[rng.uniform(-9,9) for i in range(3)]; fr={CAM[i]:cam[i] for i in range(3)}; fr[TIME]=0.0 if zero else rng.uniform(0,50)
            if kind=='A': R=[[1,0,0],[0,1,0],[0,0,1]]; tr=[rng.uniform(-9,9) for i in range(3)]
            else: R=rot(rng); tr=[0,0,0]
            M=sum(([R[i][0],R[i][1],R[i][2],tr[i]] for i in range(3)),[])
            c=Ctx(streams=st,frame=fr,mat={} if zero else (mat or {}),matrix=M)
            feat=st[16][:3]+tr+cam+sum((st[k] for k in STREAMS),[])+[R[i][j] for i in range(3) for j in range(3)]+[1.0]
            rows.append(feat)
            for k,i in outs:
                v=ev(V[k],c); v=v[i] if isinstance(v,tuple) else 0.0; vals[(k,i)].append(F(v) if not isinstance(F(v),tuple) else 0.0)
        return rows,vals
    names=['pos%d'%i for i in range(3)]+['tr%d'%i for i in range(3)]+['cam%d'%i for i in range(3)]+['s%d.%d'%(k,c) for k in STREAMS for c in range(4)]+['R%d%d'%(i,j) for i in range(3) for j in range(3)]+['one']
    def fit(zero):
        A=setup('A',zero); B=setup('B',zero); res={}
        for o in outs:
            ia=[j for j,n in enumerate(names) if not n.startswith('R')]; ib=[j for j,n in enumerate(names) if not n.startswith('tr')]
            ca,ea=lsq([[r[j] for j in ia] for r in A[0]],A[1][o]); cb,eb=lsq([[r[j] for j in ib] for r in B[0]],B[1][o])
            ta={names[ia[j]]:round(float(x),4) for j,x in enumerate(ca) if abs(x)>1e-4}; tb={names[ib[j]]:round(float(x),4) for j,x in enumerate(cb) if abs(x)>1e-4}
            m=None
            if ea<1e-3:
                for i in range(3):
                    if {k:v for k,v in ta.items() if k!='one'}=={'pos%d'%i:1,'tr%d'%i:1,'cam%d'%i:-1}: m=('prel',i)
                    for nm,j in(('tan',0),('bit',1),('nrm',2)) if eb<1e-3 else ():
                        for sg in(1.0,-1.0):
                            if ta=={'one':sg*float(i==j)} or (i!=j and ta=={}):
                                if tb=={'R%d%d'%(i,j):sg}: m=(nm,i) if sg>0 else (nm,i,-1)
                for k in STREAMS if eb<1e-3 else ():
                    for cc in range(4):
                        if ta=={'s%d.%d'%(k,cc):1.0} and tb.get('s%d.%d'%(k,cc))==1.0: m=('str',k,cc)
                if m is None and eb<1e-3 and not FW[o]&SCREEN and set(ta)<={'one'} and set(tb)<={'one'} and abs(ta.get('one',0)-tb.get('one',0))<1e-3: m=('const',ta.get('one',0.0))
            res['a%s.%s'%(o[0][3:],'xyzw'[o[1]])]=m
        return res
    r=fit(False); r0=None
    for k,v in r.items():
        if v is None:
            if r0 is None: r0=fit(True)
            if r0[k] is not None: r[k]=('wave',r0[k])
    return r,bad
if __name__=='__main__':
    for h in sys.argv[1:]:
        r,b=classify(h); print(h,'bad',b); [print('  ',k,v) for k,v in r.items()]
