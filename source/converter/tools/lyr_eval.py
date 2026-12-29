import re,numpy as np
np.seterr(all='ignore')
class V:
    def __init__(s,*c):
        c=list(c)+[0.0]*(4-len(c)); object.__setattr__(s,'c',[np.asarray(x,dtype=np.float64)*1.0 for x in c[:4]])
    def __getattr__(s,n):
        if len(n)==1 and n in 'xyzwrgba': return s.c['xyzw'.find(n) if n in 'xyzw' else 'rgba'.find(n)]
        if all(ch in 'xyzwrgba' for ch in n): return V(*[getattr(s,ch) for ch in n])
        raise AttributeError(n)
    def __setattr__(s,n,v):
        i='xyzw'.find(n) if n in 'xyzw' else 'rgba'.find(n); s.c[i]=np.asarray(v,dtype=np.float64)
    def _op(s,o,f):
        if isinstance(o,V): return V(*[f(a,b) for a,b in zip(s.c,o.c)])
        return V(*[f(a,o) for a in s.c])
    __add__=lambda s,o: s._op(o,lambda a,b:a+b); __radd__=__add__
    __sub__=lambda s,o: s._op(o,lambda a,b:a-b); __rsub__=lambda s,o: s._op(o,lambda a,b:b-a)
    __mul__=lambda s,o: s._op(o,lambda a,b:a*b); __rmul__=__mul__
    __truediv__=lambda s,o: s._op(o,lambda a,b:a/b)
    __neg__=lambda s: V(*[-a for a in s.c])
def f2(a,b): return V(a,b)
def f3(a,b,c): return V(a,b,c)
def f4(a,b,c,d): return V(a,b,c,d)
def _m(f):
    def g(*a):
        if any(isinstance(x,V) for x in a):
            n=max(len(x.c) for x in a if isinstance(x,V)); return V(*[f(*[x.c[i] if isinstance(x,V) else x for x in a]) for i in range(4)])
        return f(*a)
    return g
FN=dict(saturate=_m(lambda x: np.clip(x,0,1)),abs=_m(np.abs),max=_m(np.maximum),min=_m(np.minimum),sqrt=_m(np.sqrt),rsqrt=_m(lambda x: 1/np.sqrt(x)),
        rcp=_m(lambda x: 1/x),exp2=_m(np.exp2),log2=_m(np.log2),floor=_m(np.floor),round=_m(np.round),frac=_m(lambda x: x-np.floor(x)),
        clamp=_m(lambda x,a,b: np.clip(x,a,b)),lerp=_m(lambda a,b,t: a+(b-a)*t),sin=_m(np.sin),cos=_m(np.cos),
        W=lambda c,a,b: np.where(np.asarray(c).astype(bool),a,b))
def dot(a,b): return sum(x*y for x,y in zip(a.c[:3],b.c[:3]))
def normalize(a):
    l=np.sqrt(dot(a,a)); return V(a.x/l,a.y/l,a.z/l)
FN.update(dot=dot,normalize=normalize,f2=f2,f3=f3,f4=f4)
FN['length']=lambda a: np.sqrt(dot(a,a))
def tern(e):
    def conv(s):
        out=''; i=0
        while i<len(s):
            if s[i]=='(':
                d=1; j=i+1
                while d:
                    d+= {'(':1,')':-1}.get(s[j],0); j+=1
                out+='('+conv(s[i+1:j-1])+')'; i=j
            else: out+=s[i]; i+=1
        d=0; q=-1
        for k,ch in enumerate(out):
            d+= {'(':1,')':-1}.get(ch,0)
            if ch=='?' and d==0: q=k; break
        if q<0: return out
        d=0; cpos=-1; depth_t=0
        for k in range(q+1,len(out)):
            ch=out[k]; d+= {'(':1,')':-1}.get(ch,0)
            if ch=='?' and d==0: depth_t+=1
            if ch==':' and d==0:
                if depth_t==0: cpos=k; break
                depth_t-=1
        return 'W(%s, %s, %s)'%(out[:q],out[q+1:cpos],conv(out[cpos+1:]))
    return conv(e)
def compile_body(body):
    L=[]
    for l in body.split('\n'):
        l=re.sub(r'//.*$','',l).strip()
        if not l or l.startswith('#') or 'Parameters.' in l: continue
        for st in l.split(';'):
            st=st.strip()
            if not st: continue
            st=re.sub(r'^(float4|float3|float2|float)\s+','',st)
            st=re.sub(r'\bfloat2\(','f2(',st); st=re.sub(r'\bfloat3\(','f3(',st); st=re.sub(r'\bfloat4\(','f4(',st)
            st=st.replace('||',' | ').replace('&&',' & ')
            m=re.match(r'^([\w\.]+)\s*=\s*(.*)$',st)
            if not m: raise ValueError(st)
            lhs,rhs=m.groups(); rhs=tern(rhs)
            rhs=re.sub(r'\bSMP\((T\d+),','SMP("\\1",',rhs); rhs=re.sub(r'\bM\((\d+)\)',r'M_(\1)',rhs)
            L.append('%s = %s'%(lhs,rhs))
    return compile('\n'.join(L),'<body>','exec')
def textures(seed=1):
    r=np.random.RandomState(seed); P={}
    def SMP(t,uv):
        if t not in P: P[t]=r.uniform(0.5,3.0,(4,4))
        p=P[t]; u=uv.x; v=uv.y
        return V(*[0.5+0.45*np.sin(p[i,0]*u+p[i,1]*v+p[i,2])*np.cos(p[i,3]*(u-v)) for i in range(4)])
    return SMP
def run(code,env):
    g=dict(FN); g.update(env); g['BaseColor']=V(0,0,0); g['Roughness']=0.5; g['AO']=1.0; g['Metallic']=0.0; g['Normal']=V(0,0,1)
    exec(code,g)
    return g
