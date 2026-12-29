from fx2_t1 import *
MESHY=0.0
def meshbind(m):
    for o,v in ((0,40),(8,2),(16,43),(24,2),(32,3),(40,4)): m.p(1,o,v)
    def d(seg,o,t,stride,n): m.u(seg,o,0); m.u(seg,o+4,(t<<8)|(stride<<16)); m.u(seg,o+8,n); m.u(seg,o+12,3<<28)
    for o in range(32,320,16): d(40,o,41,12,3)
    d(40,0,45,4,3); d(40,16,42,12,3)
    for i,(p) in enumerate(((0,0,.001),(.001,0,-.001),(-.001,0,-.001))):
        m.u(45,4*i,i)
        for j in range(3): m.f(42,12*i+4*j,p[j]+(MESHY if j==1 else 0)); m.f(41,12*i+4*j,.5)
    for o in range(0,128,16): d(43,o,44,0,256)
    for r in range(3):
        for c in range(4): m.f(44,16*r+4*c,1.0 if r==c else 0.0)
    m.u(3,28,0)
def spawn(e,now,T={},seed=1,idx=0,iv=(0,0,1.0)):
    def pre(m):
        mats(T)(m); m.u(3,0,seed); m.u(7,0,iv[0]); m.u(7,4,iv[1]); m.f(7,8,iv[2]); m.u(25,0,0); m.u(25,4,T.get('burst_index',0)&0xffffffff); m.f(25,8,T.get('frac',0.0)); m.f(4,8080,1.0264); m.f(4,8084,0.57735); T.get('pre',lambda m:0)(m); m.u(5,0,100000)
    import fx2_all as A
    m=setup(e,now=now); m.now=int(round(now*1000)); base(m,e); m.u(4,0,m.now); pre(m); m.st={}; s=[0]*256; s[1]=1<<8; s[2]=idx>>6; v=[0]*256; v[0]=idx&63
    if any(p.endswith('.cmsh') for p in e['paths']): meshbind(m)
    prog(e['prog']+'_1')['run'](s,v,m.LD,m.ST,T.get('tex',lambda q:[.5]*4),{},m.AT); g={}
    for (k,o),x in m.st.items(): g.setdefault(k,{})[o]=x
    return m,g
def mtx(g):
    q=g.get('?2600'); return [fl(q.get(4*i,0)) for i in range(12)] if q and 44 in q else None
def track(e,now,T={},seed=1,idx=0,dt=1/60,maxs=20,every=1):
    m,g=spawn(e,now,T,seed,idx); 
    P=None
    for k,x in g.items():
        if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and k=='?2300'): P=dict(x); K=k
    for k in('?2400','?2700'):
        if k in g and 28 in g[k] and 32 in g[k]: P=dict(g[k]); K=k
    if P is None: return None,[]
    n=0; out=[(0.0,dict(P),quad({k:v for k,v in g.items() if k!=K}),mtx(g))]
    T=dict(T); T['dt']=dt
    while n*dt<maxs:
        n+=1; t=now+n*dt
        def pre(m):
            (T['mats'](n*dt) if 'mats' in T else mats(T))(m); T.get('pre',lambda m:0)(m)
            if any(p.endswith('.cmsh') for p in e['paths']): meshbind(m)
        m,g=go(e,2,t,part=P,pre=pre); N=None
        for k,x in g.items():
            if k=='?2700' and 0 in x or k=='?2400' and 32 in x and 28 in x: N=x
        if not N: break
        P={**P,**N}; out.append((n*dt,dict(P),quad({k:v for k,v in g.items() if k!='?2700'}),mtx(g)))
    return P,out
if __name__=='__main__':
    f,i=sys.argv[1],int(sys.argv[2]); e=emitters(f)[i]; u=float(sys.argv[3]) if len(sys.argv)>3 else 0.0
    for sd in (1,17,33):
        P,o=track(e,10.0,{'u':u,'start':9900},seed=sd)
        print('--- seed',sd,'n',len(o)); 
        for t,p,q,_ in o[::max(1,len(o)//12)]: print(round(t,3),[round(fl(p.get(k,0)),3) for k in sorted(p)][:26]); print('       ',q)
