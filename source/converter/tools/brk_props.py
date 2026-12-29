import struct,re,os,sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cgpr, bol_scene as B
from leave import parser
def fnv(s):
    h=0x811c9dc5
    for c in s.encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
H=fnv
def fields(b,o,e):
    if e-o<2: return None
    n,=struct.unpack_from('<H',b,o); o+=2; d={}
    for _ in range(n):
        if o+5>e: return None
        h,=struct.unpack_from('<I',b,o); z,p=cgpr.varint(b,o+4)
        if p+z>e: return None
        d[h]=(p,z); o=p+z
    return d if o==e else None
class Comp:
    def __init__(s,b,c,g):
        s.b=b; s.g=g; s.cls=struct.unpack('<I',bytes.fromhex(c[0]))[0]; p=c[1]; s.end=p+c[2]; s.sub,=struct.unpack_from('<I',b,p); z,o=cgpr.varint(b,p+4); s.o,s.e=o,o+z; s.f=fields(b,s.o,s.e) or {}
    def is_(s,a,t=None): return s.cls==H(a) and (t is None or s.sub==H(t))
    def get(s,*path):
        o,e=s.o,s.e
        for k in path:
            f=fields(s.b,o,e)
            if f is None:
                z,p=cgpr.varint(s.b,o+4); f=fields(s.b,p,p+z) or {}
            h=k if isinstance(k,int) else H(k)
            if h not in f: return None
            o,z=f[h]; e=o+z
        return s.b[o:e]
    def flt(s,*p,d=None): x=s.get(*p); return d if x is None else struct.unpack('<f',x)[0]
    def int(s,*p,d=None): x=s.get(*p); return d if x is None else int.from_bytes(x,'little',signed=len(x)==4)
    def bit(s,*p,d=False): x=s.get(*p); return d if x is None else bool(x[0])
    def txt(s,*p): x=s.get(*p); return None if x is None else x[1:].decode('latin1')
    def links(s):
        b=s.b; z,o=cgpr.varint(b,s.e); end=o+z; L=[]
        if z<=8: return L
        for part in(0,1):
            n,=struct.unpack_from('<I',b,o); o+=4
            for _ in range(n):
                ev,=struct.unpack_from('<I',b,o); g=b[o+4:o+20]; m,=struct.unpack_from('<I',b,o+29); z,p=cgpr.varint(b,o+37); L.append((part,ev,g,m,b[p:p+z])); o=p+z
        if o!=end: raise ValueError('links end %d instead of %d'%(o,end))
        return L
class Ent: pass
def path(room):
    p=B.W+room+'/_cmn/'+room+'.cgpr'; return p if os.path.exists(p) else B.W+'_cmn/'+room+'.cgpr'
@parser
def tree(p):
    b=open(p,'rb').read(); c,o,_=cgpr.comps(b); L=[]
    def ent(o,par):
        x=Ent(); x.g=b[o:o+16]; ln,q=cgpr.varint(b,o+16); x.n=b[q:q+ln].decode('latin1'); o=q+ln; x.fl,k=struct.unpack_from('<II',b,o); o+=8; x.c=[]; x.ch=[]; x.p=par; x.i=len(L); L.append(x)
        for _ in range(k): x.c.append(Comp(b,c[struct.unpack_from('<I',b,o+16)[0]],b[o:o+16])); o+=20
        if par>=0: L[par].ch.append(x.i)
        n,=struct.unpack_from('<I',b,o); o+=4
        for _ in range(n): o=ent(o,x.i)
        return o
    n,=struct.unpack_from('<I',b,o); o+=4
    for _ in range(n): o=ent(o,-1)
    return L
def comp(x,a,t=None): return next((c for c in x.c if c.is_(a,t)),None)
def xform(x):
    c=comp(x,'RequiredGameComponent')
    if not c: return None,[1,1,1]
    t=c.get('BaseProperties','Transform'); s=c.get('BaseProperties','Scale')
    return (list(struct.unpack('<12f',t)) if t else None),(list(struct.unpack('<3f',s)) if s else [1,1,1])
