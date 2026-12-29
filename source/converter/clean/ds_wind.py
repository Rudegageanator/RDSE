import sys,os,re,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; O=R+'out/'; D=R+'NexusUE/Content/Ds/Data/'
SPEED=(4.,10.,25.); GAIN=.4; AT=(.1,.2,.35,.5,.65,.8,.9,1.); FEW=8; SEEN={}
def fnv(s):
    h=0xcbf29ce484222325
    for c in s.encode(): h=((h^c)*0x100000001b3)&0xffffffffffffffff
    return h
def number(st,w): return fnv('%s|%s|%s|%s|%s|%s'%(st,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])))
def begin():
    if SEEN.get('began'): return
    SEEN['began']=1; import ds_fx as F
    g=os.path.dirname(os.path.abspath(F.__file__)).replace('\\','/')+'/gcn'; sys.path.insert(0,g); import shaderconv; sys.path.remove(g); F.machine(); sys.modules['fx_vm'].CUT[0]=True
def fly(e,W,k,now,L=None):
    import numpy as np,fx2_place as FP
    S=sys.modules['fx2_sim']; FP.static(e); FP.env(e); own=struct.unpack_from('<I',e['raw'],0)[0]
    def pre(m):
        m.f(4,7580,GAIN)
        for g in (0,2) if own<=784 else (0,): m.u(g,784,0); m.f(g,1248,1.); m.f(g,1232,float(W)); m.f(g,1236,0.); m.f(g,1240,0.)
    T={'u':.5,'start':5000,'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':(k*.618)%1,'raw':1,'pre':pre}
    if L is None:
        m,g=S.spawn(e,now,T,seed=k+1,idx=(k*37)%64); P=FP.pstate(g)
        if not P: return None
        L=FP.fl(P[32]); L=min(L,30.) if 0<L<1e4 else 10.
    dt=max(1/60,L/400); a,r=S.track(e,now,T,seed=k+1,idx=(k*37)%64,dt=dt,maxs=L)
    if a is None or not len(r): return None
    q=np.array([[FP.fl(x[1].get(c,0)) for c in(0,4,8)] for x in r]) if isinstance(r,list) else r['st'].view(np.float32)[:,:3].astype(float)
    return L,dt,q
def measure(j):
    begin(); import numpy as np,fx2_place as FP
    f=j; o={}
    try: E=FP.emitters(f)
    except Exception: return f,o,[]
    for n,e in enumerate(E):
        try:
            Z=[]
            for k in range(FEW):
                now=20+k*1.737; a=fly(e,0.,k,now)
                if a is None: continue
                L,dt,p0=a; n0=len(p0); T=np.arange(1,n0+1)*dt/L
                if not Z:
                    b=fly(e,SPEED[-1],k,now,L)
                    b=b or (L,dt,p0[:1])
                    m=min(n0,len(b[2]))
                    if not np.isfinite(b[2][:m]).all() or np.abs(b[2][:m]-p0[:m]).max()<.02 and m>.97*n0: break
                row=[]
                for W in SPEED:
                    b,c=[fly(e,q,k,now,L) or (L,dt,p0[:1]) for q in(W,-W)]; m=min(n0,len(b[2]),len(c[2])); x=(b[2][:m,0]-c[2][:m,0])/2; y=(b[2][:m,1]+c[2][:m,1])/2-p0[:m,1]; row.append([2*n0/(len(b[2])+len(c[2]))]+[float(np.interp(t,T[:m],v)) for t in AT for v in(x*100,y*100)])
                Z.append(row)
            if len(Z)>=2:
                q=np.array(Z)
                if np.isfinite(q).all(): o[n]=q.mean(0)
        except Exception as x: o[n]=repr(x)[:120]
    return f,o,[(e['tex'] or ['?'])[0][:-5] for e in E]
SC='E:/DemonsSouls/data/other/scripts/'; FXC=0x688044bc
def base(c): return re.sub('_(live|blaze)$','',c[2:] if c[:2]=='g:' else c)
def mat(x):
    import numpy as np,brk_props as BP
    t,s=BP.xform(x); m=np.eye(4)
    for k in range(3): m[k,:3]=np.array(t[3*k:3*k+3])*s[k]
    m[3,:3]=t[9:12]; return m
def parts(p,d=0):
    import brk_props as BP
    if p in SEEN: return SEEN[p]
    SEEN[p]=[]; o=[]
    try: T=BP.tree(p)
    except Exception: return o
    for x in T:
        fx=[]; pf=[]
        for c in x.c:
            b=c.b[c.o:c.e]
            if c.cls==FXC: fx+=re.findall(rb'(\w+)\.cprt',b)
            elif b'.cgpr' in b and d<4: pf+=re.findall(rb'\$/[\w/\*\.]+?\.cgpr',b)
        if not fx and not pf: continue
        try: m=mat(x)
        except Exception: continue
        o+=[(f.decode(),m) for f in dict.fromkeys(fx)]
        for q in dict.fromkeys(pf):
            q=q.decode()[2:].split('/****/')
            if len(q)==2: o+=[(f,k@m) for f,k in parts(SC+q[0]+'/_cmn/'+q[1],d+1)]
    SEEN[p]=o; return o
def stand(p):
    begin(); return [(f,*[round(float(100*v),1) for v in(m[3,0],m[3,2],m[3,1])]) for f,m in parts(p)]
def names(T,pool):
    import glob
    A=collections.defaultdict(set); V=collections.defaultdict(collections.Counter)
    for r in pool(stand,[p.replace('\\','/') for p in glob.glob(SC+'worlds/**/*.cgpr',recursive=True) if not p.endswith('_low.cgpr')]):
        for q in r: A[round(q[1]/8),round(q[2]/8),round(q[3]/8)].add(q)
    for L in T.values():
        for l in L:
            w=l.split()
            if w[:1]!=['P'] or len(w)<6: continue
            P=[float(v) for v in w[3:6]]; c=[round(v/8) for v in P]; b=set()
            for i in(-1,0,1):
                for j in(-1,0,1):
                    for k in(-1,0,1): b|={q[0] for q in A.get((c[0]+i,c[1]+j,c[2]+k),()) if max(abs(a-z) for a,z in zip(q[1:],P))<1.2}
            for f in b: V[w[2]][f]+=1/len(b)
    return {k:[f for f,_ in v.most_common(8)] for k,v in V.items()}
def tables(d):
    import glob
    T={}
    for p in sorted(glob.glob(d+'fx*.txt')):
        if os.path.basename(p) in('fxwind.txt','fxpath.txt'): continue
        L=open(p,encoding='utf8',errors='replace').read().split('\n')
        if any(l[:2]=='E ' for l in L): T[p]=L
    return T
def main(d=D,to=None):
    import numpy as np; begin(); import ds_fx as F; pool=lambda f,j: F.pool(f,j,'wind',4)
    T=tables(d); N=names(T,pool); S=collections.defaultdict(list)
    for p,L in T.items():
        c=''
        for l in L:
            w=l.split()
            if w[:1]==['C']: c=w[1]
            elif w[:1]==['E'] and len(w)>46: S[p,c].append(w)
    who={}; want=set()
    for _,c in S: who[c]=N.get(c) or [base(c)]; want|=set(who[c])
    G={f:(o,t) for f,o,t in pool(measure,sorted(want))}
    W={}; n=collections.Counter()
    for (p,c),R_ in S.items():
        t=collections.Counter(w[1].lstrip('&%@') for w in R_); best=max(who[c],key=lambda f:(sum((t&collections.Counter(G[f][1])).values()),-abs(len(G[f][1])-len(R_)))); o,tex=G[best]; seen=collections.Counter()
        for w in R_:
            q=w[1].lstrip('&%@'); A=[i for i,x in enumerate(tex) if x==q]; n['rows']+=1
            if not A: n['no such picture']+=1; continue
            v=o.get(A[min(seen[q],len(A)-1)]); seen[q]+=1
            if isinstance(v,str): n['failed']+=1
            elif v is not None and (np.abs(v[:,1:]).max()>=4 or v[:,0].max()>1.04): W[number(c,w)]=v; n['moved']+=1
    with open(to or d+'fxwind.txt','w',encoding='ascii',newline='\n') as h:
        h.write('S %s\n'%' '.join('%g'%x for x in(*SPEED,GAIN))); h.write('A %s\n'%' '.join('%g'%x for x in AT))
        for k in sorted(W): h.write('W %016x %s\n'%(k,' '.join('%.4g'%x for x in W[k].reshape(-1))))
    why=collections.Counter(v for o,_ in G.values() for v in o.values() if isinstance(v,str)); print('not measured',why.most_common(3))
    print('wind: placed effects named',len(N),'effects',len(G),dict(n),'written',len(W)); assert len(W)>1500,'the wind could not be read'
if __name__=='__main__':
    import ds_wind; ds_wind.main()
