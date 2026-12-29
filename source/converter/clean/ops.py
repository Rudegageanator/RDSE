import re,math,struct,sys,hashlib
import numpy as np
inf=math.inf
IN='UV COL1 COL1RAW WP CAM NW TW BW UP OSC MISC INST PIV LP SVP MW0 MW1 MW2 VD VT WAVE DEPTH SUN WP0'.split()
RES='BaseColor.x BaseColor.y BaseColor.z Roughness AO Metallic Normal.x Normal.y Normal.z Ems.x Ems.y Ems.z Mask'.split()
OPS='MAD LERP MADS SEL SNAP NMIX MUL ADD MAX MIN GE GT DP3 RDP CUBE SMP SMPN SMPM SMP0 NZ MOV SQRT RSQ RCP ABS EXP2 LOG2 FRAC IN SIN'.split(); O={n:i for i,n in enumerate(OPS)}
MODES='xyzw xxxx yyyy zzzz wwww zwxy xyxy zwzw'.split(); MD=[tuple('xyzw'.index(h) for h in m) for m in MODES]
class Cannot(Exception): pass
class G:
    def __init__(s): s.N=[]; s.ix={}
    def node(s,*k):
        if k not in s.ix: s.ix[k]=len(s.N); s.N.append(k)
        return X(s,s.ix[k])
    def c(s,v): return s.node('c',float(v))
class X:
    __slots__=('g','i')
    def __init__(s,g,i): s.g=g; s.i=i
    def w(s,o): return o if isinstance(o,X) else s.g.c(o)
    def __mul__(s,o): return o*s if isinstance(o,Vec) else s.g.node('mul',s.i,s.w(o).i)
    def __rmul__(s,o): return s.w(o)*s
    def __add__(s,o): return o+s if isinstance(o,Vec) else s.g.node('add',s.i,s.w(o).i)
    def __radd__(s,o): return s.w(o)+s
    def __neg__(s): return s*-1.0
    def __sub__(s,o): return (-o)+s if isinstance(o,Vec) else s+(-s.w(o))
    def __rsub__(s,o): return s.w(o)+(-s)
    def __truediv__(s,o): return s*s.g.node('RCP',s.w(o).i)
    def __rtruediv__(s,o): return s.w(o)/s
    def __ge__(s,o): return s.g.node('GE',s.i,s.w(o).i)
    def __le__(s,o): return s.g.node('GE',s.w(o).i,s.i)
    def __gt__(s,o): return s.g.node('GT',s.i,s.w(o).i)
    def __lt__(s,o): return s.g.node('GT',s.w(o).i,s.i)
    def __or__(s,o): return s.g.node('MAX',s.i,s.w(o).i)
    def __and__(s,o): return s*o
    def __invert__(s): return 1.0-s
class Vec:
    def __init__(s,*c): object.__setattr__(s,'c',list(c))
    def __getattr__(s,n):
        k=['xyzw'.find(h) if h in 'xyzw' else 'rgba'.find(h) for h in n]
        if -1 in k: raise AttributeError(n)
        return s.c[k[0]] if len(k)==1 else Vec(*[s.c[i] for i in k])
    def __setattr__(s,n,v): s.c[('xyzw' if n in 'xyzw' else 'rgba').find(n)]=v
    def z_(s,o,f): return Vec(*[f(a,b) for a,b in zip(s.c,o.c if isinstance(o,Vec) else [o]*len(s.c))])
    def __add__(s,o): return s.z_(o,lambda a,b:a+b)
    __radd__=__add__
    def __mul__(s,o): return s.z_(o,lambda a,b:a*b)
    __rmul__=__mul__
    def __sub__(s,o): return s.z_(o,lambda a,b:a-b)
    def __rsub__(s,o): return s.z_(o,lambda a,b:b-a)
    def __truediv__(s,o): return s.z_(o,lambda a,b:a/b)
    def __neg__(s): return s*-1.0
def tern(s):
    out=''; i=0
    while i<len(s):
        if s[i]=='(':
            d=1; j=i+1
            while d: d+={'(':1,')':-1}.get(s[j],0); j+=1
            out+='('+tern(s[i+1:j-1])+')'; i=j
        else: out+=s[i]; i+=1
    d=0; q=-1; start=0
    for k,h in enumerate(out):
        d+={'(':1,')':-1}.get(h,0)
        if h==',' and d==0: start=k+1
        if h=='?' and d==0: q=k; break
    if q<0: return out
    d=0; n=0; p=-1; end=len(out)
    for k in range(q+1,len(out)):
        h=out[k]; d+={'(':1,')':-1}.get(h,0)
        if d==0 and h=='?': n+=1
        if d==0 and h==':':
            if n==0: p=k
            else: n-=1
        if d==0 and h==',' and p>=0: end=k; break
    return out[:start]+'W(%s,%s,%s)'%(out[start:q],out[q+1:p],tern(out[p+1:end]))+(tern(out[end:]) if end<len(out) else '')
def python(body):
    L=[]; body=re.sub(r'//[^\n]*|/\*.*?\*/','',body,flags=re.S); body=re.sub(r'Ems = max\((.*), 0\.0\) \* 1000\.0 \* Nit / max\(Eye, 1e-10\);',r'Ems = \1;',body)
    for st in re.split(r'[;{}\n]',body):
        st=st.strip()
        if not st or st.startswith('#'): continue
        if re.match(r'(float\w*\s+)?(NW|TW|BW|TSS|SVP|PIV|LP|CAM|OSC|MW\d|WP|GLOW|NOISE)\s*=',st) and 'NW * TSS' not in st: continue
        if 'Parameters.' in st: raise Cannot(st[:60])
        st=re.sub(r'^(float[234]?|bool)\s+','',st); m=re.match(r'^([\w.]+)\s*(\*?)=(?!=)\s*(.*)$',st,re.S)
        if not m: raise Cannot('statement '+st[:60])
        r=tern(m[3]); r=r.replace('||','|').replace('&&','&').replace('!(','~('); r=re.sub(r'\bfloat([234])\(',r'f\1(',r); r=re.sub(r'\b(SMP|GRD|CUBE)\(T(\d+)',r'\1(\2',r); r=re.sub(r'(?<![\w.])(\d+\.?\d*(?:e-?\d+)?)f\b',r'\1',r)
        L.append('%s = %s'%(m[1],r if not m[2] else m[1]+'*('+r+')'))
    return '\n'.join(L)
def graph(body,rawpaint=True):
    g=G(); inp=lambda n,k: g.node('IN',IN.index(n),k); V=lambda n,m: Vec(*[inp(n,k) for k in range(m)]); F=lambda x: x if isinstance(x,X) else g.c(x)
    def m1(op):
        def f(a): return Vec(*[f(x) for x in a.c]) if isinstance(a,Vec) else g.node(op,F(a).i)
        return f
    def m2(op):
        def f(a,b):
            if isinstance(a,Vec) or isinstance(b,Vec): n=len((a if isinstance(a,Vec) else b).c); A=a.c if isinstance(a,Vec) else [a]*n; B=b.c if isinstance(b,Vec) else [b]*n; return Vec(*[f(x,y) for x,y in zip(A,B)])
            return g.node(op,F(a).i,F(b).i)
        return f
    def smp(o): return lambda t,uv: Vec(*[g.node(o,t,F(uv.x).i,F(uv.y).i,k) for k in range(4)])
    def lerp(a,b,t):
        if isinstance(a,Vec) or isinstance(b,Vec): n=len((a if isinstance(a,Vec) else b).c); L=lambda q: q.c if isinstance(q,Vec) else [q]*n; return Vec(*[lerp(x,y,z) for x,y,z in zip(L(a),L(b),L(t))])
        a=F(a); return a+(F(b)-a)*F(t)
    dot=lambda a,b: sum((x*y for x,y in zip(a.c[1:],b.c[1:])),a.c[0]*b.c[0]); rsq=m1('RSQ'); mx,mn=m2('MAX'),m2('MIN')
    env=dict(f2=lambda *a:Vec(*map(F,a)),f3=lambda *a:Vec(*map(F,a)),f4=lambda *a:Vec(*map(F,a)),saturate=m1('SAT'),sqrt=m1('SQRT'),rsqrt=rsq,rcp=m1('RCP'),abs=m1('ABS'),exp2=m1('EXP2'),log2=m1('LOG2'),frac=m1('FRAC'),floor=lambda a:a-m1('FRAC')(a),max=mx,min=mn,clamp=lambda a,b,c:mn(mx(a,b),c),
        dot=dot,length=lambda a:m1('SQRT')(dot(a,a)),normalize=lambda a:a*rsq(dot(a,a)),lerp=lerp,W=lambda c,a,b:g.node('SEL',F(c).i,F(a).i,F(b).i),SMP=smp('S'),GRD=lambda t,x:smp('S0')(t,Vec(mn(mx(x,.5/256),255.5/256),g.c(.5))),
        CUBE=lambda t,d,l:Vec(*[g.node('CU',t,F(d.x).i,F(d.y).i,F(d.z).i,F(l).i,k) for k in range(4)]),M=lambda n:g.node('m',n),
        UV0=Vec(inp('UV',0),inp('UV',1)),UV1=Vec(inp('UV',2),inp('UV',3)),COL1=V('COL1RAW' if rawpaint else 'COL1',4),COL0=Vec(*[g.c(1)]*4),WP=V('WP',3),CAM=V('CAM',3),VD=V('VD',4),NW=V('NW',3),TW=V('TW',3),BW=V('BW',3),UP=V('UP',3),OSC=V('OSC',3),
        TSS=inp('MISC',0),TIMEin=inp('MISC',1),GLOW=inp('MISC',2),NOISE=inp('MISC',3),WAVE=V('WAVE',4),InstV=V('INST',4),PIV=V('PIV',3),LP=V('LP',3),SVP=V('SVP',4),MW0=V('MW0',3),MW1=V('MW1',3),MW2=V('MW2',3),
        BaseColor=Vec(*[g.c(0)]*3),Roughness=g.c(.5),AO=g.c(1),Metallic=g.c(0),Normal=Vec(g.c(0),g.c(0),g.c(1)),Ems=Vec(*[g.c(0)]*3),Mask=g.c(1))
    for k,n in enumerate((112,116,120,124)): env['INST%d'%n]=inp('INST',k)
    N_,T_,B_=env['NW'].c,env['TW'].c,env['BW'].c; env['BSG']=env['W'](dot(Vec(N_[1]*T_[2]-N_[2]*T_[1],N_[2]*T_[0]-N_[0]*T_[2],N_[0]*T_[1]-N_[1]*T_[0]),env['BW'])>=0.,1.,-1.)
    try: exec(python(body),env)
    except Cannot: raise
    except Exception as x: raise Cannot('%s %s'%(type(x).__name__,str(x)[:80]))
    out=[]
    for r in RES: a=env[r.split('.')[0]]; out.append(F(getattr(a,r.split('.')[1]) if '.' in r else a).i)
    return g.N,out
def args(n):
    o=n[0]
    return () if o in('c','m','IN') else n[2:4] if o in('S','S0','BM','BN') else n[2:6] if o=='CU' else n[1:8] if o=='NB' else n[1:]
def order(N,out):
    seen=set(); L=[]; st=[(i,0) for i in reversed(out)]
    while st:
        i,d=st.pop()
        if d: L.append(i); continue
        if i in seen: continue
        seen.add(i); st.append((i,1)); st+=[(a,0) for a in reversed(args(N[i])) if a not in seen]
    return L
def _p2(a): return 2.**a if a<1000 else inf
UN={'SAT':lambda a:0. if not a>0 else min(a,1.),'SQRT':lambda a:math.sqrt(a) if a>=0 else math.nan,'RSQ':lambda a:inf if a==0 else 1/math.sqrt(a) if a>0 else math.nan,'RCP':lambda a:math.copysign(inf,a) if a==0 else 1/a,'ABS':abs,'EXP2':_p2,'LOG2':lambda a:-inf if a==0 else math.log2(a) if a>0 else math.nan,'FRAC':lambda a:a-math.floor(a) if abs(a)<inf else math.nan,'SIN':lambda a:math.sin(a) if abs(a)<inf else math.nan}
IRANGE={'WAVE':(0,1),'COL1':(0,1),'COL1RAW':(0,1),'NW':(-1,1),'TW':(-1,1),'BW':(-1,1),'UP':(-1,1),'VT':(-1,1),'OSC':(0,inf),'INST':(0,inf),'DEPTH':(0,inf),'SUN':(-1,1)}
class IR:
    def __init__(s): s.N=[]; s.ix={}; s.R=[]
    def node(s,*k):
        i=s.ix.get(k)
        if i is None: i=s.ix[k]=len(s.N); s.N.append(k); s.R.append(s.rng(k))
        return i
    def c(s,v): v=float(v); return s.node('c',0. if v==0 else v)
    def k(s,i): n=s.N[i]; return n[1] if n[0]=='c' else None
    def rng(s,n):
        o=n[0]; r=lambda i:s.R[i]
        if o=='c': return (n[1],n[1]) if n[1]==n[1] else (-inf,inf)
        if o in('S','S0','GE','GT','NZ','FRAC','SNAP'): return (0.,1.)
        if o in('CU','RSQ','RDP'): return (0.,inf)
        if o=='NF': return (0.,1.)
        if o in('BM','BN'): return (-1.,1.) if n[4]<2 else (0.,1.)
        if o=='SIN': return (-1.,1.)
        if o=='IN': return (0.,inf) if IN[n[1]]=='VD' and n[2]==3 else IRANGE.get(IN[n[1]],(-inf,inf))
        if o=='add': a,b=r(n[1]),r(n[2]); l,h=a[0]+b[0],a[1]+b[1]; return (l if l==l else -inf,h if h==h else inf)
        if o=='mul':
            a,b=r(n[1]),r(n[2])
            if n[1]==n[2]: m=max(abs(a[0]),abs(a[1])); return (0. if a[0]<=0<=a[1] else min(a[0]**2,a[1]**2),m*m)
            q=[x*y if x*y==x*y else 0. for x in a for y in b]; return (min(q),max(q))
        if o in('MAX','MIN'): f=max if o=='MAX' else min; a,b=r(n[1]),r(n[2]); return (f(a[0],b[0]),f(a[1],b[1]))
        if o=='SAT': a=r(n[1]); return (UN['SAT'](a[0]),UN['SAT'](a[1]))
        if o=='SEL': a,b=r(n[2]),r(n[3]); return (min(a[0],b[0]),max(a[1],b[1]))
        if o=='SQRT': a=r(n[1]); return (math.sqrt(max(a[0],0)),math.sqrt(max(a[1],0)))
        if o=='ABS': a=r(n[1]); return (0. if a[0]<=0<=a[1] else min(abs(a[0]),abs(a[1])),max(abs(a[0]),abs(a[1])))
        if o=='EXP2': a=r(n[1]); return (_p2(a[0]) if a[0]>-inf else 0.,_p2(a[1]))
        if o=='RCP':
            a=r(n[1])
            if a[0]>0 or a[1]<0: return tuple(sorted((1/a[0],1/a[1])))
            return (0.,inf) if a[0]>=0 else (-inf,inf)
        if o=='LERP': a,b,t=r(n[1]),r(n[2]),r(n[3]); return (min(a[0],b[0]),max(a[1],b[1])) if t[0]>=0 and t[1]<=1 else (-inf,inf)
        return (-inf,inf)
    def rest(s,a):
        n=s.N[a]
        if n[0] not in('MAX','SAT'): return None
        for q in((n[1],) if n[0]=='SAT' else (n[2],) if s.k(n[1])==0 else (n[1],) if s.k(n[2])==0 else ()):
            q=s.N[q]
            if q[0]=='add' and s.k(q[1])==1:
                m=s.N[q[2]]; w=s.N[m[2]] if m[0]=='mul' and s.k(m[1])==-1 else ()
                if w and w[0]=='add':
                    c,d=s.N[w[1]],s.N[w[2]]
                    if c[0]=='mul' and d[0]=='mul' and c[1]==c[2] and d[1]==d[2]: return tuple(sorted((c[1],d[1])))
        return None
    def un(s,o,a):
        v=s.k(a)
        if v is not None: return s.c(UN[o](v)) if v==v else s.node(o,a)
        n=s.N[a]; l,h=s.R[a]
        if o=='SAT':
            if l>=0 and h<=1: return a
            if h<=0: return s.c(0)
            if l>=1: return s.c(1)
            for i in(1,2):
                if n[0]=='MAX' and s.k(n[i])==0 or n[0]=='MIN' and s.k(n[i])==1: return s.un('SAT',n[3-i])
        if o=='ABS' and l>=0: return a
        if o=='RCP' and n[0]=='RCP': return n[1]
        if o=='RCP' and n[0]=='SQRT': return s.un('RSQ',n[1])
        if o=='SQRT' and n[0]=='mul' and n[1]==n[2]: return s.un('ABS',n[1])
        if o=='SQRT':
            q=s.rest(a)
            if q: return s.node('NZ',*q)
        if o=='RSQ' and n[0]=='add':
            T=[]; st=[a]
            while st:
                j=st.pop(); m=s.N[j]
                if m[0]=='add': st+=[m[1],m[2]]
                else: T.append(j)
            q=[s.N[j] for j in T]
            if len(T)==3:
                for j in range(3):
                    w=[q[i] for i in range(3) if i!=j]
                    if not all(m[0]=='mul' and m[1]==m[2] for m in w): continue
                    x,y=sorted((w[0][1],w[1][1])); z=q[j]
                    if z[0]=='mul' and z[1]==z[2] and s.N[z[1]]==('NZ',x,y): return s.node('NF',x,y)
                    if s.rest(T[j])==(x,y): return s.node('NF',x,y)
        return s.node(o,a)
    def mul(s,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return s.c(x*y if x*y==x*y else 0.)
        if y is not None: a,b,x,y=b,a,y,x
        if x is not None:
            if x==0: return s.c(0)
            if x==1: return b
            n=s.N[b]
            if n[0]=='mul' and s.k(n[1]) is not None and abs(x)<inf and abs(s.k(n[1]))<inf: return s.mul(s.c(x*s.k(n[1])),n[2])
            if n[0]=='add' and s.k(n[1]) is not None and abs(x)<inf: return s.add(s.c(x*s.k(n[1])),s.mul(a,n[2]))
            return s.node('mul',a,b)
        for p,n in((a,s.N[b]),(b,s.N[a])):
            if n[0]=='mul' and s.k(n[1]) is not None: return s.mul(n[1],s.mul(p,n[2]))
        return s.node('mul',*sorted((a,b)))
    def add(s,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return s.c(x+y)
        if y is not None: a,b,x,y=b,a,y,x
        if x is not None:
            if x==0: return b
            n=s.N[b]
            if n[0]=='add' and s.k(n[1]) is not None: return s.add(s.c(x+s.k(n[1])),n[2])
            return s.node('add',a,b)
        na,nb=s.N[a],s.N[b]
        for p,n in((a,nb),(b,na)):
            if n[0]=='add' and s.k(n[1]) is not None: return s.add(n[1],s.add(p,n[2]))
        ka,ra=(s.k(na[1]),na[2]) if na[0]=='mul' and s.k(na[1]) is not None else (1.,a); kb,rb=(s.k(nb[1]),nb[2]) if nb[0]=='mul' and s.k(nb[1]) is not None else (1.,b)
        if ra==rb: return s.mul(s.c(ka+kb),ra)
        for (p,kp,rp),n in(((a,ka,ra),nb),((b,kb,rb),na)):
            if n[0]=='add':
                for i in(1,2):
                    m=s.N[n[i]]; km,rm=(s.k(m[1]),m[2]) if m[0]=='mul' and s.k(m[1]) is not None else (1.,n[i])
                    if rm==rp and km+kp==0: return n[3-i]
        return s.node('add',*sorted((a,b)))
    def mm(s,o,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return s.c((max if o=='MAX' else min)(x,y))
        if a==b: return a
        p,q=s.R[a],s.R[b]
        if o=='MIN': p,q,a,b=(-p[1],-p[0]),(-q[1],-q[0]),a,b
        if p[0]>=q[1]: return a
        if q[0]>=p[1]: return b
        for u,v,ru in((a,b,s.R[b]),(b,a,s.R[a])):
            if o=='MAX' and s.k(u)==0 and ru[1]<=1: return s.un('SAT',v)
        return s.node(o,*sorted((a,b)))
    def cmp(s,o,a,b):
        p,q=s.R[a],s.R[b]
        if p[0]>q[1] or o=='GE' and p[0]>=q[1]: return s.c(1)
        if p[1]<q[0] or o=='GT' and p[1]<=q[0]: return s.c(0)
        return s.node(o,a,b)
    def sel(s,c,a,b):
        x=s.k(c); n=s.N[c]
        if x is not None: return a if x!=0 else b
        if a==b: return a
        if n[0]=='mul' and s.k(n[1]) not in(None,0): return s.sel(n[2],a,b)
        if n[0]=='add' and s.k(n[1])==1:
            m=s.N[n[2]]
            if m[0]=='mul' and s.k(m[1])==-1 and s.N[m[2]][0] in('GE','GT'): return s.sel(m[2],b,a)
        if n[0] in('GE','GT'):
            if s.k(a)==1 and s.k(b)==0: return c
            if s.k(a)==0 and s.k(b)==1: return s.cmp('GT' if n[0]=='GE' else 'GE',n[2],n[1])
            if n[0]=='SEL': pass
            if n[0]=='GE' and s.k(n[1]) is not None and s.k(a)==0 and b==n[2]: return s.node('SNAP',b,n[1],s.c(2))
            if n[0]=='GE' and s.k(n[2]) is not None and s.k(a)==1 and b==n[1]:
                m=s.N[b]
                if m[0]=='SNAP' and s.k(m[3])==2: return s.node('SNAP',m[1],m[2],n[2])
                if m[0]=='SNAP' and s.k(m[3])<=s.k(n[2]): return b
                return s.node('SNAP',b,s.c(-inf) if s.R[b][0]<0 else s.c(-1),n[2])
        return s.node('SEL',c,a,b)
    def lerp(s,a,b,t):
        x=s.k(t)
        if x is not None: return a if x==0 else b if x==1 else s.add(s.mul(s.c(1-x),a),s.mul(t,b))
        if a==b: return a
        p,q=s.k(a),s.k(b)
        if p is not None and q is not None: return s.add(a,s.mul(s.c(q-p),t))
        if p==0: return s.mul(b,t)
        return s.node('LERP',a,b,t)
    def make(s,n,m):
        o=n[0]
        if o in UN: return s.un(o,m[0])
        if o in('mul','add','SEL','LERP'): return {'mul':s.mul,'add':s.add,'SEL':s.sel,'LERP':s.lerp}[o](*m)
        if o in('MAX','MIN'): return s.mm(o,*m)
        if o in('GE','GT'): return s.cmp(o,*m)
        if o in('S','S0','BM','BN'): return s.node(o,n[1],*m,n[4])
        if o=='NB': return s.node(o,*m,n[8])
        if o=='CU': return s.node(o,n[1],*m,n[6])
        return s.node(o,*m)
def fold(N,out,num=None,inst=None):
    g=IR(); at={}; un=lambda i: N[i][0]=='c' and N[i][1]
    def isneg(i,p):
        n=N[i]; return n[0]=='mul' and (n[1]==p and N[n[2]]==('c',-1.) or n[2]==p and N[n[1]]==('c',-1.))
    lp={}
    def aslerp(n):
        for p,q in((n[1],n[2]),(n[2],n[1])):
            m=N[q]
            if m[0]!='mul': continue
            for f,w in((m[1],m[2]),(m[2],m[1])):
                F=N[f]
                if F[0]!='add': continue
                for i in(1,2):
                    if isneg(F[i],p): return p,F[3-i],w
        return None
    for i in order(N,out):
        n=N[i]; o=n[0]
        if o=='c': r=g.c(n[1])
        elif o=='m': r=g.c(num[n[1]//4] if n[1]//4<len(num) else 0.)
        elif o=='IN': r=g.c(inst[n[2]]) if inst and IN[n[1]]=='INST' else g.node(*n)
        else:
            q=aslerp(n) if o=='add' else None
            r=g.lerp(*[at[x] for x in q]) if q else g.make(n,[at[x] for x in args(n)])
        at[i]=r
    return g,[at[i] for i in out]
def rebuild(g,out,rep,extra=()):
    at={}; h=IR()
    def go(i):
        i=rep.get(i,i); st=[i]
        while st:
            j=st[-1]
            if j in at: st.pop(); continue
            n=g.N[j]; q=[rep.get(x,x) for x in args(n)]; w=[x for x in q if x not in at]
            if w: st+=w; continue
            at[j]=h.node(*n) if n[0] in('c','IN') else h.make(n,[at[x] for x in q]); st.pop()
        return at[i]
    return h,[go(i) for i in out],[go(i) for i in extra]
def sample(seed,n=96):
    r=np.random.RandomState(seed); u=lambda a,b,m=4:np.stack([r.uniform(a,b,n) for _ in range(m)]); I={}
    N=r.normal(size=(3,n)); N/=np.linalg.norm(N,axis=0); T=r.normal(size=(3,n)); T-=N*(N*T).sum(0); T/=np.linalg.norm(T,axis=0); s=np.where(r.uniform(size=n)<.5,-1.,1.); B=np.cross(N.T,T.T).T*s; z=np.zeros(n)
    I['UV']=u(-3,4); I['COL1RAW']=u(0,1); I['COL1']=I['COL1RAW']; I['WP']=u(-30,30); I['CAM']=u(-30,30); I['NW']=np.stack([*N,z]); I['TW']=np.stack([*T,z]); I['BW']=np.stack([*B,z]); I['UP']=np.stack([T[1],B[1],N[1],z])
    d=I['WP'][:3]-I['CAM'][:3]; l=np.linalg.norm(d,axis=0); I['VD']=np.stack([*d,l]); I['VT']=np.stack([(-d/l*q).sum(0) for q in(T,B,N)]+[z]); I['OSC']=u(.3,2); I['MISC']=np.stack([np.where(r.uniform(size=n)<.5,-1.,1.),r.uniform(0,40,n),r.uniform(.2,3,n),r.uniform(0,1,n)])
    I['INST']=u(0,1.2); I['PIV']=u(-30,30); I['LP']=u(-3,3); I['SVP']=np.stack([r.uniform(0,3840,n),r.uniform(0,2160,n),r.uniform(0,1,n),r.uniform(50,5000,n)])
    for k in range(3): I['MW%d'%k]=u(-1,1)
    I['WAVE']=u(0,1); I['DEPTH']=np.stack([r.uniform(0,1,n)**2*8,z,z,z]); q=r.normal(size=(3,n)); q/=np.linalg.norm(q,axis=0); I['SUN']=np.stack([*q,z]); I['WP0']=u(-30,30)
    P={}
    def tex(t,u,v,s=0):
        p=P.setdefault(t,np.random.RandomState(seed*1000+t).uniform(.5,3.,(4,4))); 
        with np.errstate(all='ignore'): return np.stack([np.broadcast_to(np.nan_to_num(.5+.5*np.sin(p[i,0]*u+p[i,1]*v+p[i,2])*np.cos(p[i,3]*(u-v)),nan=.5),(n,)) for i in range(4)])
    def cube(t,x,y,z,l): return tex(t+100,x+.3*z,y-.7*z+.1*l)*2
    return dict(I=I,tex=tex,cube=cube,n=n)
def f1(o,a):
    return {'SAT':lambda:np.where(a>0,np.minimum(a,1),0.),'SQRT':lambda:np.sqrt(a),'RSQ':lambda:1/np.sqrt(a),'RCP':lambda:1/a,'ABS':lambda:np.abs(a),'EXP2':lambda:np.exp2(a),'LOG2':lambda:np.log2(a),'FRAC':lambda:a-np.floor(a),'SIN':lambda:np.sin(a)}[o]()
def nz(x,y): return np.sqrt(np.maximum(0,1-(x*x+y*y)))
def nf(x,y): return 1/np.sqrt(np.maximum(1,x*x+y*y))
def bump(q,one=False):
    x,y=2*q[0]-1,2*q[1]-1; z=nz(x,y); f=nf(x,y) if one else 1; return np.stack([x*f,y*f,z*f,q[2]])
def nmix(a,b,k): return np.stack([a[0]*b[2]+b[0]*a[2],a[1]*b[2]+b[1]*a[2],a[2]*b[2]+k,a[2]*0])
def lerp_(a,b,t): return a+(b-a)*t
def snap(a,l,h): return np.where(a<=l,0.,np.where(a>=h,1.,a))
def ev(N,ids,E,num=None):
    V={}; n=E['n']; C={}
    with np.errstate(all='ignore'):
        for i in order(N,ids):
            k=N[i]; o=k[0]; a=[V[x] for x in args(k)]
            if o=='c': v=np.full(n,k[1])
            elif o=='m': v=np.full(n,num[k[1]//4] if k[1]//4<len(num) else 0.)
            elif o=='IN': v=E['I'][IN[k[1]]][k[2]]
            elif o in('S','S0'):
                if k[:4] not in C: C[k[:4]]=E['tex'](k[1],a[0],a[1],o=='S0')
                v=C[k[:4]][k[4]]
            elif o=='CU':
                if k[:6] not in C: C[k[:6]]=E['cube'](k[1],*a)
                v=C[k[:6]][k[6]]
            elif o=='mul': v=a[0]*a[1]
            elif o=='add': v=a[0]+a[1]
            elif o=='MAX': v=np.fmax(a[0],a[1])
            elif o=='MIN': v=np.fmin(a[0],a[1])
            elif o=='GE': v=(a[0]>=a[1])*1.
            elif o=='GT': v=(a[0]>a[1])*1.
            elif o=='SEL': v=np.where(a[0]!=0,a[1],a[2])
            elif o=='LERP': v=lerp_(*a)
            elif o=='NZ': v=nz(*a)
            elif o=='SNAP': v=snap(*a)
            elif o=='NF': v=nf(*a)
            elif o in('BM','BN'):
                q=E['tex'](k[1],a[0],a[1],False); v=bump(q,o=='BN')[k[4]]
            elif o=='NB': v=nmix(a[:3],a[3:6],a[6])[k[8]]
            elif o in('DP3','RDP'): v=a[0]*a[3]+a[1]*a[4]+a[2]*a[5]; v=1/np.sqrt(v) if o=='RDP' else v
            else: v=f1(o,a[0])
            V[i]=v
    return V
def results(x):
    with np.errstate(all='ignore'):
        x=np.array(x,float); x[3:6]=np.where(x[3:6]>0,np.minimum(x[3:6],1),0); l=np.sqrt((x[6:9]**2).sum(0)); x[6:9]/=l; x[9:12]=np.where(x[9:12]>0,x[9:12],0); x[13:]=np.where(x[13:]>0,x[13:],0); return x
def differ(a,b):
    ok=np.isfinite(a).all(0)&np.isfinite(b).all(0)
    if ok.sum()<8: return None
    return float((np.abs(a-b)[:,ok]/(1+np.abs(a[:,ok]))).max())
_E=None
def _tries():
    global _E
    if _E is None: _E=[sample(11,160),sample(12,6000)]
    return _E
def same(g,out,up=True):
    E,E2=_tries(); inp=lambda n,k: g.node('IN',IN.index(n),k); base=len(g.N); ids=order(g.N,out); use=any(g.N[i][0]=='IN' and IN[g.N[i][1]] in('NW','TW','BW','CAM') for i in ids)
    if not use: return {}
    cand=[inp('VT',k) for k in range(3)]+[inp('VD',k) for k in range(4)]+[inp('BW',k) for k in range(3)]+([inp('UP',k) for k in range(3)] if up else []); cand+= [g.mul(g.c(-1),c) for c in cand[:3]]
    V=ev(g.N,ids+cand,E); V2={}; sig={}; rep={}
    def key(v): return tuple(np.round(v[:6]/np.maximum(1e-30,10.**np.floor(np.log10(np.maximum(np.abs(v[:6]),1e-30)))),5)) if np.isfinite(v[:6]).all() else None
    def eq(i,j):
        for W in(V,V2):
            if W is V2 and not V2: V2.update(ev(g.N,ids+cand,E2))
            a,b=W[i],W[j]; ok=np.isfinite(a)&np.isfinite(b)
            if ok.sum()<40 or len(np.unique(a[ok]))<30 or not np.allclose(a[ok],b[ok],rtol=1e-9,atol=1e-10): return False
        return True
    for i in cand+[i for i in ids if i not in cand]:
        n=g.N[i]
        if n[0]=='c' or n[0]=='IN' and i in cand[:0]: continue
        k=key(V[i])
        if k is None: continue
        for j in sig.get(k,()):
            if j!=i and (j in cand or j<i) and eq(i,j): rep[i]=j; break
        else: sig.setdefault(k,[]).append(i)
    return rep
def bumps(g,out):
    rep={}; ids=order(g.N,out); all_=set(ids); K={}
    def red(a,c):
        m=g.N[a]; q=g.N[m[2]] if m[0]=='add' and g.k(m[1])==-1 else (); r=g.N[q[2]] if q and q[0]=='mul' and g.k(q[1])==2 else ()
        return r[1:4] if r and r[0]=='S' and r[4]==c else None
    for i in ids:
        n=g.N[i]
        if n[0] not in('NZ','NF'): continue
        for x,y in((n[1],n[2]),(n[2],n[1])):
            k=red(x,0)
            if k and k==red(y,1): K.setdefault(k,{}).update({n[0]:i,'x':x,'y':y})
    for k,w in K.items():
        f=w.get('NF'); one=False
        for c,j in((0,w['x']),(1,w['y']),(2,w.get('NZ'))):
            if j is None: continue
            p=g.ix.get(('mul',*sorted((f,j)))) if f is not None else None
            if p in all_: rep[p]=g.node('BN',*k,c); one=True
            rep[j]=g.node('BN' if one and c==2 else 'BM',*k,c)
        b=g.ix.get(('S',*k,2)); 
        if b is not None and not any(g.ix.get(('S',*k,c)) in ids for c in(3,)): rep[b]=g.node('BM',*k,3)
    return rep
def units(g,out):
    return {i:g.node('RSQ',g.mm('MAX',g.c(1),g.add(g.mul(g.N[i][1],g.N[i][1]),g.mul(g.N[i][2],g.N[i][2])))) for i in order(g.N,out) if g.N[i][0]=='NF'}
def mixes(g,out):
    rep={}; ids=order(g.N,out); A={}
    for i in ids:
        n=g.N[i]
        if n[0]=='add' and all(g.N[n[k]][0]=='mul' and g.k(g.N[n[k]][1]) is None for k in(1,2)):
            p,q=g.N[n[1]],g.N[n[2]]
            for a,z1 in((p[1],p[2]),(p[2],p[1])):
                for b,z2 in((q[1],q[2]),(q[2],q[1])): A.setdefault((z1,z2),[]).append((a,b,i))
    lane=lambda i: g.N[i][-1] if g.N[i][0] in('BM','BN','S','NB') else None
    for i in sorted(ids,key=lambda i:g.N[i][0]!='add'):
        n=g.N[i]; k=g.c(0); m=n
        if n[0]=='add' and g.k(n[1]) is not None: k=n[1]; m=g.N[n[2]]
        if m[0]!='mul' or g.k(m[1]) is not None: continue
        for az,bz in((m[1],m[2]),(m[2],m[1])):
            L=[x for x in A.get((bz,az),()) if x[2] not in rep]
            if len(L)!=2: continue
            h=[lane(a) if lane(a) is not None else lane(b) for a,b,_ in L]
            if None in h or h[0]==h[1]:
                t=[out.index(x[2]) if x[2] in out else None for x in L]
                if None in t: continue
                h=t
            if h[0]>h[1]: L=L[::-1]
            w=(L[0][0],L[1][0],az,L[0][1],L[1][1],bz,k)
            rep[L[0][2]]=g.node('NB',*w,0); rep[L[1][2]]=g.node('NB',*w,1); rep[i]=g.node('NB',*w,2); break
    return rep
def prod3(g,i):
    n=g.N[i]
    if n[0]!='add': return None
    T=[n[1],n[2]]
    for k in(0,1):
        m=g.N[T[k]]
        if m[0]=='add' and g.k(m[1]) is None: T=[m[1],m[2],T[1-k]]; break
    if len(T)!=3: return None
    P=[g.N[t] for t in T]
    if any(p[0]!='mul' or g.k(p[1]) is not None for p in P): return None
    return [(p[1],p[2]) for p in P]
def dots(g,out):
    rep={}; use={}
    for i in order(g.N,out):
        for a in args(g.N[i]): use[a]=use.get(a,0)+1
    def fam(a):
        n=g.N[a]; return ('IN',n[1]) if n[0]=='IN' else (n[0],n[1:-1]) if n[0] in('S','S0','CU','BM','BN','NB') else (n[0],)
    pos=lambda a: g.N[a][-1] if g.N[a][0] in('IN','S','S0','CU','BM','BN','NB') else None
    for i in order(g.N,out):
        P=prod3(g,i)
        if not P: continue
        if all(a==b for a,b in P): A=[a for a,_ in P]; B=A
        else:
            f0=None
            for f in {fam(x) for p in P for x in p}:
                if all(f in(fam(a),fam(b)) for a,b in P) and f[0]=='IN': f0=f; break
            if f0 is None: continue
            A=[a if fam(b)==f0 else b for a,b in P]; B=[b if fam(b)==f0 else a for a,b in P]
        q=[pos(x) for x in B]
        if None not in q and len(set(q))==3 and max(q)<3: A,B=[A[q.index(k)] for k in range(3)],[B[q.index(k)] for k in range(3)]
        else:
            q=[pos(x) for x in A]
            if None not in q and len(set(q))==3 and max(q)<3: A,B=[A[q.index(k)] for k in range(3)],[B[q.index(k)] for k in range(3)]
        rep[i]=g.node('DP3',*A,*B)
    return rep
def rdots(g,out):
    rep={}
    for i in order(g.N,out):
        n=g.N[i]
        if n[0]=='RSQ' and g.N[n[1]][0]=='DP3': rep[i]=g.node('RDP',*g.N[n[1]][1:])
    return rep
def lengths(g,out):
    E,E2=_tries(); rep={}; ids=order(g.N,out); D=[i for i in ids if g.N[i][0]=='DP3']
    for i in ids:
        n=g.N[i]
        if n[0] not in('RSQ','SQRT'): continue
        P=prod3(g,n[1]) if g.N[n[1]][0]=='add' else [(g.N[n[1]][k],g.N[n[1]][k+3]) for k in(1,2,3)] if g.N[n[1]][0]=='DP3' else None
        if not P or any(a!=b for a,b in P) or any(g.N[a][0]!='DP3' for a,_ in P): continue
        q=g.N[P[0][0]]; w=g.node('DP3',*q[1:4],*q[1:4]); r=g.un(n[0],w)
        if all(np.allclose(*(np.nan_to_num(ev(g.N,[i,r],e)[z]) for z in(i,r)),rtol=1e-8) for e in(E,E2)): rep[i]=r
    return rep
def final(g,out):
    o=list(out); fl=0; ts=g.node('IN',IN.index('MISC'),0)
    for k in(3,4,5):
        while g.N[o[k]][0]=='SAT' or g.N[o[k]][0]=='MAX' and 0 in(g.k(g.N[o[k]][1]),g.k(g.N[o[k]][2])): n=g.N[o[k]]; o[k]=n[1] if n[0]=='SAT' or g.k(n[2])==0 else n[2]
        v=g.k(o[k])
        if v is not None: o[k]=g.c(min(1,max(0,v)))
    for k in(9,10,11):
        n=g.N[o[k]]
        if n[0]=='MAX' and 0 in(g.k(n[1]),g.k(n[2])): o[k]=n[1] if g.k(n[2])==0 else n[2]
        if g.R[o[k]][1]<=0: o[k]=g.c(0)
    for k in range(13,len(o)):
        n=g.N[o[k]]
        if n[0]=='MAX' and 0 in(g.k(n[1]),g.k(n[2])): o[k]=n[1] if g.k(n[2])==0 else n[2]
    def fac(i):
        n=g.N[i]
        if n[0]!='mul': return [i]
        return fac(n[1])+fac(n[2])
    while 1:
        F=[fac(o[k]) for k in(6,7,8)]; com=[f for f in F[0] if f in F[1] and f in F[2] and g.R[f][0]>=0 and g.k(f) is None]
        if not com: break
        for k in(6,7,8):
            L=list(F[k-6]); L.remove(com[0]); r=g.c(1)
            for x in L: r=g.mul(r,x)
            o[k]=r
    F=[fac(o[k]) for k in(6,7,8)]
    if ts not in F[2]:
        for k in(6,7):
            if ts in F[k-6]:
                L=list(F[k-6]); L.remove(ts); r=g.c(1)
                for x in L: r=g.mul(r,x)
                o[k]=r; fl|=1<<(k-6)
    return o,fl
ARITY={'MAD':3,'LERP':3,'MADS':3,'SEL':3,'MUL':2,'MAX':2,'MIN':2,'GE':2,'GT':2,'ADD':2,'SMP':1,'SMPN':1,'SMPM':1,'SMP0':1,'NMIX':3,'NZ':1,'DP3':2,'RDP':2,'SNAP':3,'MOV':1,'SQRT':1,'RSQ':1,'RCP':1,'ABS':1,'EXP2':1,'LOG2':1,'FRAC':1,'SIN':1,'IN':0,'CUBE':2}
SRC=('IN','S','S0','CU','BM','BN','NB')
class VC:
    def __init__(s,g,out,opt):
        s.g=g; s.opt=opt; s.con=[]; s.ops=[]; s.at={}; s.fm={}; s.sk={}; s.one=g.c(1); s.zero=g.c(0)
        s.uv=s.new(); [s.put(g.node('IN',0,k),s.uv,k) for k in range(4)]
        need=set(); st=[i for i in out]; s.users={}
        while st:
            i=st.pop()
            if i in need or g.N[i][0]=='c': continue
            need.add(i)
            for a in s.below(i): s.users.setdefault(a,set()).add(i); st.append(a)
        s.need=need; s.ch={}
        for i in need:
            n=g.N[i]
            if n[0] in SRC: s.ch.setdefault(n[:-1],{})[n[-1]]=i
        s.by={}
        for i in need:
            if g.N[i][0] not in SRC and g.N[i][0]!='NZ': s.by.setdefault(s.form(i)[0],[]).append(i)
    def key(s,i):
        if i not in s.sk:
            n=s.g.N[i]; o=n[0]; k=o+'('+','.join(sorted(s.key(a) for a in args(n)))+')' if o not in SRC and o!='c' else o+(str(n[1]) if o!='c' else ''); s.sk[i]=k if len(k)<300 else o+hashlib.md5(k.encode()).hexdigest()
        return s.sk[i]
    def form(s,i):
        r=s.fm.get(i)
        if r: return r
        g=s.g; n=g.N[i]; o=n[0]
        def lin(j):
            m=g.N[j]
            if m[0]=='add':
                C=[(s.key(p),p,q) for p,q in((m[1],m[2]),(m[2],m[1])) if g.N[p][0]=='mul']
                if C: _,p,q=min(C,key=lambda x:x[0]) if s.opt.get('low',1) else max(C,key=lambda x:x[0]); return ('MAD',(g.N[p][1],g.N[p][2],q))
                return ('ADD',(m[2],m[1]))
            if m[0]=='mul': return ('MUL',(m[2],m[1]))
            return None
        if o in('add','mul'): r=lin(i)
        elif o=='SAT':
            q=lin(n[1]); r=('MADS',(n[1],s.one,s.zero)) if q is None else ('MADS',q[1] if q[0]=='MAD' else (q[1][0],s.one,q[1][1]) if q[0]=='ADD' else (*q[1],s.zero))
        elif o in('DP3','RDP'): r=(o,n[1:])
        elif o=='NZ': r=('NZ',n[1:])
        else: r=(o,args(n))
        if r[0]=='MAD' or r[0]=='MADS' or r[0]=='MUL':
            a,b=r[1][:2]
            if g.k(a) is not None and g.k(b) is None: r=(r[0],(b,a)+tuple(r[1][2:]))
        s.fm[i]=r; return r
    def below(s,i):
        o=s.g.N[i][0]
        return [a for a in (args(s.g.N[i]) if o in SRC or o=='c' else s.form(i)[1]) if s.g.N[a][0]!='c']
    def new(s): s.con.append([None]*4); return len(s.con)-1
    def put(s,i,c,l): s.con[c][l]=i; s.at.setdefault(i,[]).append((c,l))
    def emit(s,op,c,lanes,opr,x=0): s.ops.append([op,c,tuple(sorted(lanes)),opr,x])
    def row(s,T): return ('k',tuple(sorted((l,s.g.k(i)) for l,i in T)))
    def whole(s,T):
        l0,n0=T[0]; best=None
        for c,_ in s.at.get(n0,()):
            q=s.con[c]
            for m in(0,5,6,7):
                if all(q[MD[m][l]]==n and (c,MD[m][l]) in s.at.get(n,()) for l,n in T):
                    if best is None or m==0: best=('r',c,m)
        return best
    def source(s,i):
        n=s.g.N[i]; k=n[:-1]
        if n[0]=='IN': c=s.new(); s.emit('IN',c,list(s.ch[k]),[],n[1]); [s.put(j,c,l) for l,j in s.ch[k].items()]; return
        if n[0]=='CU': d=s.pack([(0,n[2]),(1,n[3]),(2,n[4])]); l_=s.one_(n[5]); c=s.new(); s.emit('CUBE',c,list(s.ch[k]),[d,l_],n[1]); [s.put(j,c,l) for l,j in s.ch[k].items()]; return
        if n[0]=='NB': a=s.pack([(l,n[1+l]) for l in range(3)]); b=s.pack([(l,n[4+l]) for l in range(3)]); k_=s.one_(n[7]); c=s.new(); s.emit('NMIX',c,list(s.ch[k]),[a,b,k_]); [s.put(j,c,l) for l,j in s.ch[k].items()]; return
        uv=s.pack([(0,n[2]),(1,n[3])]); c=s.new(); s.emit({'S':'SMP','S0':'SMP0','BM':'SMPN','BN':'SMPM'}[n[0]],c,list(s.ch[k]),[uv],n[1]); [s.put(j,c,l) for l,j in s.ch[k].items()]
    def one_(s,i):
        if s.g.k(i) is not None: return s.row([(l,i) for l in range(4)])
        if i not in s.at: s.make(i)
        c,l=s.at[i][0]; return ('r',c,1+l)
    def operand(s,T):
        g=s.g; k=[g.k(i) for _,i in T]
        if None not in k: return s.row(T)
        if len({i for _,i in T})==1: return s.one_(T[0][1])
        return s.pack(T)
    def free(s,op,lanes,F):
        a=len(F[lanes[0]]); O=[]
        for j in range(a): O.append(s.operand([(l,F[l][j]) for l in lanes]))
        return O
    def make(s,i):
        g=s.g; n=g.N[i]; o=n[0]
        if o in SRC: return s.source(i)
        op,F=s.form(i)
        if op=='NZ': d=s.pack([(0,F[0]),(1,F[1])]); c=s.new(); s.emit('NZ',c,[2],[d]); s.put(i,c,2); return
        if op in('DP3','RDP'): a=s.pack([(k,F[k]) for k in range(3)]); b=s.pack([(k,F[3+k]) for k in range(3)]); c=s.new(); s.emit(op,c,[0],[a,b]); s.put(i,c,0); return
        for a in F:
            if g.k(a) is None and a not in s.at: s.make(a)
        if i in s.at: return
        var=[j for j,a in enumerate(F) if g.k(a) is None]; best=None
        if s.opt.get('sis',1) and var:
            def lanes_of(q,F2):
                r=set(range(4))
                for j in var:
                    if g.k(F2[j]) is not None: return set()
                    if F2[j]==F[j]: continue
                    r&={l for c,l in s.at.get(F2[j],()) if (c in {x for x,_ in s.at[F[j]]})}
                return r if all(g.k(F2[j]) is not None for j in range(len(F)) if j not in var) else set()
            me=set(range(4))
            for j in var: me&={l for _,l in s.at[F[j]]} if any(1 for _ in()) else set(range(4))
            C=[(q,f_[1]) for q,f_ in((q,s.form(q)) for q in s.by.get(op,()) if q!=i and q not in s.at) if f_[0]==op and len(f_[1])==len(F)]
            C=[(q,F2) for q,F2 in C if all(g.k(a) is not None or a in s.at for a in F2)][:24]
            for c0 in ({c for c,_ in s.at[F[var[0]]]}):
                for l0 in range(4):
                    G={l0:(i,F)}
                    ok=lambda L: all(len({L[l][1][j] for l in L})==1 or any(all(s.con[c][l]==L[l][1][j] for l in L) for c in {x for x,_ in s.at[L[l0][1][j]]}) for j in var)
                    for q,F2 in C:
                        if any(q==x for x,_ in G.values()) or any((g.k(F2[j]) is None)!=(j in var) for j in range(len(F))): continue
                        for l in range(4):
                            if l not in G and ok({**G,l:(q,F2)}): G[l]=(q,F2); break
                    if best is None or len(G)>len(best): best=G
        G=best or {0:(i,F)}; L=sorted(G); c=s.new(); O=s.free(op,L,{l:G[l][1] for l in L}); s.emit(op,c,L,O); [s.put(G[l][0],c,l) for l in L]
    def score(s,a,b):
        g=s.g; x,y=g.N[a],g.N[b]
        if a==b: return 5
        if x[0]=='c' and y[0]=='c': return 5
        if x[0]!=y[0]: return 0
        if x[0] in SRC: return 4 if x[:-1]==y[:-1] else 1
        return 2 if s.key(a)==s.key(b) else 1
    def pack(s,T):
        g=s.g
        if len({i for _,i in T})==1: return s.one_(T[0][1])
        w=s.whole(T)
        if w: return w
        for l,i in T:
            if i not in s.at and g.N[i][0] in SRC: s.make(i)
        w=s.whole(T)
        if w: return w
        best=(0,None)
        for c,q in enumerate(s.con):
            if c==s.uv: continue
            h=[l for l,i in T if q[l]==i and (c,l) in s.at.get(i,())]
            if h and all(q[l] is None or l in h for l,i in T) and len(h)>best[0] and s.opt.get('fill',1): best=(len(h),c)
        c=best[1] if best[1] is not None else s.new(); s.fillup(c,T)
        return ('r',c,0)
    def fillup(s,c,T):
        g=s.g; hold=s.con[c]; todo=[(l,i) for l,i in T if hold[l]!=i]
        for l,i in todo: hold[l]=i
        there=[(l,i) for l,i in todo if i in s.at or g.k(i) is not None]; rest=[x for x in todo if x not in there]
        K=[x for x in there if g.k(x[1]) is not None]; M=[x for x in there if g.k(x[1]) is None]; H={}
        for l,i in rest: H.setdefault(s.form(i)[0] if g.N[i][0]!='NZ' else 'NZ',[]).append((l,i))
        if s.opt.get('mix',1) and 'MAD' in H:
            for o in('MUL','ADD'):
                for l,i in H.pop(o,[]): a=s.form(i)[1]; H['MAD'].append((l,i)); s.fm[i]=('MAD',(a[0],a[1],s.zero) if o=='MUL' else (a[0],s.one,a[1]))
        for op,L in H.items():
            if op=='NZ':
                for l,i in L: d=s.pack([(0,g.N[i][1]),(1,g.N[i][2])]); s.emit('NZ',c,[l],[d]); s.at.setdefault(i,[]).append((c,l))
                continue
            if op in('DP3','RDP'):
                for l,i in L: F=s.form(i)[1]; a=s.pack([(k,F[k]) for k in range(3)]); b=s.pack([(k,F[3+k]) for k in range(3)]); s.emit(op,c,[l],[a,b]); s.at.setdefault(i,[]).append((c,l))
                continue
            L=[x for x in L if x[1] not in s.at] if len(L)==1 else L
            if not L: continue
            F={l:list(s.form(i)[1]) for l,i in L}; l0=L[0][0]
            for l,_ in L[1:]:
                P=[(0,1)] if op in('MAD','MADS','MUL','ADD','MAX','MIN') else []
                for a,b in P:
                    if s.score(F[l0][a],F[l][b])+s.score(F[l0][b],F[l][a])>s.score(F[l0][a],F[l][a])+s.score(F[l0][b],F[l][b]): F[l][a],F[l][b]=F[l][b],F[l][a]
            S={}
            for l,i in L: S.setdefault(tuple(g.k(a) is None for a in F[l]),[]).append((l,i))
            for q in S.values():
                q=[(l,i) for l,i in q]; ls=[l for l,_ in q]
                if len(q)>1 and s.price(F,ls)>=len(q)-1+s.opt.get('greed',0): 
                    for l,i in q: O=s.free(op,[l],F); s.emit(op,c,[l],O); s.at.setdefault(i,[]).append((c,l))
                    continue
                O=s.free(op,ls,F); s.emit(op,c,ls,O); [s.at.setdefault(i,[]).append((c,l)) for l,i in q]
        for l,i in list(rest):
            if (c,l) not in s.at.get(i,()): M.append((l,i))
        if K: s.emit('MOV',c,[l for l,_ in K],[s.row(K)]); [s.at.setdefault(i,[]).append((c,l)) for l,i in K]
        while M:
            best=None
            for l,i in M:
                for d,p in s.at[i]:
                    for m in range(8):
                        h=[(l2,i2) for l2,i2 in M if s.con[d][MD[m][l2]]==i2 and (d,MD[m][l2]) in s.at[i2]]
                        if h and (best is None or len(h)>len(best[0])): best=(h,d,m)
            h,d,m=best; s.emit('MOV',c,[l for l,_ in h],[('r',d,m)]); [s.at[i].append((c,l)) for l,i in h]; M=[x for x in M if x not in h]
    def price(s,F,ls):
        r=0; g=s.g
        for j in range(len(F[ls[0]])):
            T=[(l,F[l][j]) for l in ls]
            if all(g.k(i) is not None for _,i in T) or len({i for _,i in T})==1 or s.whole(T): continue
            K=[g.N[i] for _,i in T]
            if all(k[0] in SRC for k in K):
                if len({k[:-1] for k in K})==1 and all(k[-1]==l or k[0]=='IN' and k[1]==0 and k[-1]==(l+2)%4 for k,(l,_) in zip(K,T)): continue
                r+=len({k[:-1] for k in K}); continue
            f={s.form(i)[0] if g.N[i][0] not in SRC and g.N[i][0] not in('c','NZ') else g.N[i][0] for _,i in T}; ready=sum(i in s.at for _,i in T)
            if len(f)==1 and not ready and next(iter(f)) not in SRC and next(iter(f)) not in('DP3','RDP','NZ'): r+=.5*s.price({l:s.form(i)[1] for l,i in T},ls) if len({len(s.form(i)[1]) for _,i in T})==1 else 1; continue
            r+=max(1,len(f)-1+ready)
        return r
def live(ops,con):
    return ops
def plan(g,out,opt):
    s=VC(g,out,opt); m=0; k=g.k
    if k(out[12]) is None: s.one_(out[12]); m=len(s.ops)
    P=[]
    for i in sorted(s.need):
        n=g.N[i]
        if n[0] in('S','S0','BM','BN'): q=(n[2],n[3]); P.append(q) if q not in P else 0
    if opt.get('uv2',1):
        U=[q for q in P if all(g.N[a][0] in('mul','add') and all(g.k(x) is not None or g.N[x][0]=='IN' for x in s.form(a)[1]) for a in q) and s.whole([(0,q[0]),(1,q[1])]) is None]
        for a in range(0,len(U)-1,2):
            q=U[a]+U[a+1]
            if len(set(q))==4 and len({s.form(x)[0] for x in q})==1 and all(x not in s.at for x in q): s.pack(list(enumerate(q)))
    def trip(ks): return s.operand(list(enumerate(out[a] for a in ks)))
    R={}
    if opt.get('nfirst',1): R['N']=trip((6,7,8))
    if opt.get('rough4',0) and k(out[3]) is None: R['C']=s.pack(list(enumerate(out[a] for a in(0,1,2,3))))
    R['C']=trip((0,1,2)); R['N']=trip((6,7,8)); R['E']=trip((9,10,11))
    for n,a in(('R',3),('A',4),('M',5),('H',12)): R[n]=s.one_(out[a])
    R['N']=trip((6,7,8)); R['C']=trip((0,1,2))
    if len(out)>13: R['X']=trip((13,14,15)); R['Y']=trip((16,17,18)); R['N']=trip((6,7,8)); R['C']=trip((0,1,2)); R['X']=trip((13,14,15))
    return s,R,m
def RL(op,j,L):
    return (0,1) if op in('SMP','SMP0','SMPN','SMPM','NZ') else (0,1,2) if op in('DP3','RDP') or op in('CUBE','NMIX') and j<2-(op=='CUBE') else (0,) if op in('CUBE','NMIX') else L
def clean(s,R,m):
    ops=s.ops; used={}
    def rd(o,lanes):
        if o[0]=='r': used.setdefault(o[1],set()).update(MD[o[2]][l] for l in lanes)
    for n,o in R.items(): rd(o,(0,1,2) if n in 'CNEXY' else (0,))
    keep=[]
    for t in range(len(ops)-1,-1,-1):
        op,c,L,O,x=ops[t]; q=[l for l in L if l in used.get(c,())]
        if not q: continue
        ops[t][2]=tuple(q); keep.append(t); used[c]-=set(q)
        for j,o in enumerate(O): rd(o,RL(op,j,q))
    keep=sorted(keep); return [ops[t] for t in keep],sum(t<m for t in keep)
def schedule(ops,m,uv,R):
    n=len(ops); rds=[{o[1] for o in q[3] if o[0]=='r'} for q in ops]; wr=[q[1] for q in ops]; dep=[set() for _ in ops]; last={}; 
    W={}
    for t,c in enumerate(wr): W.setdefault(c,[]).append(t)
    L=[]
    lanew={}
    for t,q in enumerate(ops):
        for j,o in enumerate(q[3]):
            if o[0]!='r': continue
            ln=set(MD[o[2]][l] for l in RL(q[0],j,q[2]))
            for l in ln:
                w=lanew.get((o[1],l))
                if w is not None: dep[t].add(w)
        for l in q[2]: lanew[q[1],l]=t
    outc={o[1] for o in R.values() if o[0]=='r'}; users={}
    for t in range(n):
        for c in rds[t]|{wr[t]}: users.setdefault(c,set()).add(t)
    done=set(); order_=[]; livec={uv} if uv in users else set()
    for seg in(range(0,m),range(m,n)):
        todo=set(seg)
        while todo:
            best=None
            for t in todo:
                if not dep[t]<=done: continue
                c=wr[t]; new=c not in livec; fr=sum(1 for x in (rds[t]|{c}) if (x in livec or x==c) and x not in outc and users[x]<=done|{t}); k=(new-fr,t)
                if best is None or k<best[0]: best=(k,t)
            t=best[1]; todo.discard(t); done.add(t); order_.append(t); livec.add(wr[t]); livec-={x for x in livec if x not in outc and users.get(x,set())<=done}
    return [ops[t] for t in order_]
def places(ops,uv,R):
    first={}; last={}
    for t,q in enumerate(ops):
        for o in q[3]:
            if o[0]=='r': last[o[1]]=t
        first.setdefault(q[1],t); last[q[1]]=max(last.get(q[1],t),t)
    for o in R.values():
        if o[0]=='r': last[o[1]]=len(ops)
    first[uv]=-1; reg={uv:0}; busy={0:last.get(uv,-1)}; top=1
    for t,q in enumerate(ops):
        c=q[1]
        if c in reg: continue
        r=0
        while busy.get(r,-1)>t: r+=1
        reg[c]=r; busy[r]=last[c]; top=max(top,r+1)
    return reg,top
def encode(ops,reg,R,m,fl,default=(1.,1.,1.,1.)):
    rows=[]
    def krow(o):
        w=dict(o[1])
        for i,r in enumerate(rows):
            if all(r[l] is None or r[l]==v for l,v in w.items()):
                for l,v in w.items(): r[l]=v
                return 256+i
        rows.append([w.get(l) for l in range(4)]); return 256+len(rows)-1
    code=lambda o: krow(o) if o[0]=='k' else reg[o[1]]*8+o[2]
    Q=[]
    for op,c,L,O,x in ops:
        q=[O_[op]|reg[c]<<5|sum(1<<l for l in L)<<10|x<<14]+[code(o) for o in (O if op!='IN' or IN[x]!='INST' else [('k',tuple(enumerate(default)))])]; Q.append(q+[0]*(4-len(q)))
    r=[code(R[k]) for k in('CNEXRAMY' if 'X' in R else 'CNEHRAM')]
    if any(o[0]!='k' or any(v for _,v in o[1]) for o in(R['E'],)): fl|=4
    return [[len(Q),len(rows),m,fl],r[:4],(r[4:]+[0])[:4]]+[[0. if v is None else v for v in k] for k in rows]+Q
O_=O
OPTS=[dict(),dict(rough4=1),dict(low=0),dict(rough4=1,low=0),dict(nfirst=0,rough4=1),dict(greed=1,rough4=1),dict(fill=0),dict(mix=0,rough4=1)]
SIZES=(5,8,16,32)
COST={'SMP':1.2,'SMPN':1.3,'SMPM':1.3,'SMP0':1.2,'CUBE':1.5,'IN':.8,'MOV':.8,'MUL':.85,'ADD':.85}
def build(N,out,num,inst=None,opts=OPTS,test=True,default=(1.,1.,1.,1.),pics=()):
    g,o=fold(N,out,num,inst); bad=[]
    want=None; best=None
    for up in(True,False):
        h,q=g,o; rep=same(h,q,up)
        if not rep and not up: break
        if rep: h,q,_=rebuild(h,q,rep)
        q,fl=final(h,q)
        for f in(bumps,units,mixes,dots,lengths,rdots):
            rep=f(h,q)
            if rep: h,q,_=rebuild(h,q,rep)
        for opt in opts:
            s,R,m=plan(h,q,opt); ops,m=clean(s,R,m); ops=schedule(ops,m,s.uv,R); reg,top=places(ops,s.uv,R); cost=sum(COST.get(x[0],1) for x in ops)*(1 if top<=5 else 1.17 if top<=8 else 1.5 if top<=16 else 2.2)
            if top>32: bad.append('places %d'%top); continue
            if best is None or cost<best[0]: best=(cost,ops,reg,top,R,m,fl)
    if not best: raise Cannot(bad[0] if bad else 'no list')
    cost,ops,reg,top,R,m,fl=best; pics=[*pics,*sorted({x[4] for x in ops if x[0] in('SMP','SMPN','SMPM','SMP0')}-set(pics))]; cubes=sorted({x[4] for x in ops if x[0]=='CUBE'})
    if len(pics)>16: raise Cannot('%d pictures'%len(pics))
    if len(cubes)>1: raise Cannot('%d six-sided pictures'%len(cubes))
    ops=[(a,b,c,d,pics.index(x) if a in('SMP','SMPN','SMPM','SMP0') else 0 if a=='CUBE' else x) for a,b,c,d,x in ops]
    rows=encode(ops,reg,R,m,fl,default); p=dict(rows=rows,places=next(k for k in SIZES if top<=k),top=top,pics=pics,cube=cubes[0] if cubes else None,flags=int(rows[0][3]),ops=len(ops),mask=m,cost=cost,kinds=[x[0] for x in ops],wet=len(out)>13)
    rd=set()
    for a,b,c,d,x in ops:
        if a=='IN': rd.add(IN[x])
    p['reads']=rd|({'UV1'} if any(o[0]=='r' and o[1]==0 and MD[o[2]][l]>1 for a,b,c,d,x in ops for j,o in enumerate(d) for l in RL(a,j,c)) else set())
    if test:
        d=check(N,out,num,p,inst); p['diff']=d
        if d is None or d>2e-4: p['bad']=d
    return p
def run(p,E):
    D=[tuple(np.float32(v) for v in r) for r in p['rows']]; n=E['n']; R=np.zeros((32,4,n)); R[0]=E['I']['UV']; nq,nk,_,fl=[int(x) for x in D[0]]; base=3
    def rd(o):
        o=int(o)
        if o>=256: return np.repeat(np.array(D[base+o-256],float)[:,None],n,1)
        return R[o>>3][list(MD[o&7])]
    with np.errstate(all='ignore'):
        for q in D[base+nk:base+nk+nq]:
            w=int(q[0]); op=OPS[w&31]; d=w>>5&31; mk=[l for l in range(4) if w>>10+l&1]; x=w>>14; a=rd(q[1]) if op!='IN' else None; b=rd(q[2]) if ARITY[op]>1 else None; c=rd(q[3]) if ARITY[op]>2 else None
            if op=='MAD': r=a*b+c
            elif op=='MADS': r=f1('SAT',a*b+c)
            elif op=='LERP': r=lerp_(a,b,c)
            elif op=='SEL': r=np.where(a!=0,b,c)
            elif op=='SNAP': r=snap(a,b,c)
            elif op=='MUL': r=a*b
            elif op=='ADD': r=a+b
            elif op=='MAX': r=np.fmax(a,b)
            elif op=='MIN': r=np.fmin(a,b)
            elif op=='GE': r=(a>=b)*1.
            elif op=='GT': r=(a>b)*1.
            elif op=='MOV': r=a
            elif op in('SMP','SMP0','SMPN','SMPM'):
                r=E['tex'](p['pics'][x],a[0],a[1],op=='SMP0')
                if op in('SMPN','SMPM'): r=bump(r,op=='SMPM')
            elif op=='CUBE': r=E['cube'](p['cube'],a[0],a[1],a[2],b[0])
            elif op=='NMIX': r=nmix(a,b,c[0])
            elif op=='NZ': r=np.repeat(nz(a[0],a[1])[None],4,0)
            elif op=='DP3': r=np.repeat((a[:3]*b[:3]).sum(0)[None],4,0)
            elif op=='RDP': r=np.repeat(1/np.sqrt((a[:3]*b[:3]).sum(0))[None],4,0)
            elif op=='IN': r=E['I'][IN[x]]
            else: r=f1(op,a)
            R[d][mk]=r[mk]
        A=[rd(x) for x in D[1]]; B=[rd(x) for x in D[2]]; ts=E['I']['MISC'][0]; wet=p.get('wet')
        N=np.array(A[1][:3]); N[0]*=ts if fl&1 else 1; N[1]*=ts if fl&2 else 1
        return np.stack([*A[0][:3],B[0][0],B[1][0],B[2][0],*N,*(A[2][:3] if fl&4 else np.zeros((3,n))),*([np.ones(n),*A[3][:3],*B[3][:3]] if wet else [A[3][0]])])
_S={}
def check(N,out,num,p,inst=None,seeds=(5,)):
    d=0
    for s in seeds:
        if s not in _S: _S[s]=sample(s,1500)
        E=_S[s]
        if inst: E=dict(E,I=dict(E['I'],INST=np.repeat(np.array(inst,float)[:,None],E['n'],1)))
        V=ev(N,out,E,num); x=differ(results([V[i] for i in out]),results(run(p,E)))
        if x is None: return None
        d=max(d,x)
    return d

def material(places,hlsl,holes=False,cube=False,forward=0,move=False):
    W=' '.join('case %du: R%d=select(m,r,R%d); break;'%(k,k,k) for k in range(places)); C=' '.join('case %du: v=R%d%s; break;'%(k*8+m,k,'' if m==0 else '.'+MODES[m]) for k in range(places) for m in range(8))
    D=dict({'OP_'+n:'%du'%i for n,i in O.items()},OP_THREE='%du'%O['NMIX'],OP_TWO='%du'%O['CUBE'],OPS_HOLES=str(int(holes)),OPS_CUBE=str(int(cube)),OPS_FORWARD=str(forward),OPS_MOVE=str(int(move)),WAVEK='-1' if forward else '-2')
    return ''.join('#undef %s\n#define %s %s\n'%(k,k,x) for k,x in D.items())+'#undef RCASES\n#define RCASES(v) %s\n'%C+hlsl.replace('RDECL',','.join('R%d=0'%k for k in range(places))).replace('WCASES',W)
