import sys,os,re,struct,math,collections
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; AGES=97
def begin():
    import types
    if 'fx2_names' not in sys.modules: m=types.ModuleType('fx2_names'); m.rooms=[]; m.props=lambda *a,**k: {}; sys.modules['fx2_names']=m
    import ds_wind as W
    W.begin(); return W
def sheet(m,c,r):
    for o,v in zip(range(0,32,4),(c,r,1/c,1/r,1.,1.,1.,1.)): m.f(10,o,v)
    m.f(10,64,0.); m.f(10,68,1.)
def block(e):
    b=e['raw']
    for m in re.finditer(rb'\.csdr\0',b):
        i=m.end()+4
        if i+88>len(b): continue
        w=struct.unpack_from('<2I8f12I',b,i)
        if 0<w[2]<65 and 0<w[3]<65 and abs(w[4]*w[2]-1)<.01: return w
def kinds(f):
    begin(); import fx2_place as FP
    o=[]
    try: E=FP.emitters(f)
    except Exception: return f,o
    for i,e in enumerate(E):
        w=block(e); c,r,fl=(round(w[2]),round(w[3]),w[14]) if w else (1,1,0); t=[x.rsplit('.',1)[0] for x in e['tex']]
        k='strip' if fl&1 and not fl&0x200 else 'flow' if len(t)>1 and 'flowpfx' in t[0] and c*r>1 else ''
        o.append((i,e['name'],t,c,r,k))
    return f,o
def states(e,c,r,par,L,ages,now=20.,seed=1,idx=0,start=5000):
    import fx2_place as FP; from fx2_t1 import mats; S=sys.modules['fx2_sim']; fl=FP.fl
    def pre(m):
        sheet(m,c,r)
        for o,v in par.items(): m.f(27,o,v)
    T={'u':.5,'start':start,'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':6.,'frac':0.,'raw':1,'pre':pre}; m,g=S.spawn(e,now,T,seed=seed,idx=idx); P=FP.pstate(g)
    if not P: return None,[]
    L=fl(P[32]); O=[]; T2=dict(T,dt=1/60)
    if not 0<L<60: return None,[]
    for a in ages:
        m,g=S.go(e,2,now+a*L,part=P,pre=lambda m:(mats(T2)(m),pre(m))); q=next((x for k,x in g.items() if k=='?2300'),None)
        if q is None: O.append(None); continue
        w=lambda o:fl(q.get(o,0)); O.append((a,100*w(32),w(72)*c,round(w(76)*r-.5),w(112)))
    return L,O
def run(z,n):
    v=[z[0]]
    for x in z[1:]: v.append(v[-1]+(x-v[-1]+n/2)%n-n/2)
    return v
def line(x,y):
    n=len(x); a=sum(x)/n; b=sum(y)/n; k=sum((p-a)*(q-b) for p,q in zip(x,y))/max(1e-12,sum((p-a)**2 for p in x)); return k,b-k*a
def measure(a):
    f,i,k,c,r=a; import io,contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        try: return a,_measure(f,i,k,c,r)
        except Exception as x: return a,repr(x)[:160]
def _measure(f,i,k,c,r):
    begin(); import fx2_place as FP; e=FP.emitters(f)[i]; FP.static(e); FP.env(e); G=[(q+.02)/(AGES-1+.05) for q in range(AGES)]
    if k=='flow':
        L,_=states(e,c,r,{},0,[.4]); 
        if not L: return 'no births'
        B=[.4+.002*q/L for q in range(24)]; L,O=states(e,c,r,{},0,B); O=[x for x in O if x]
        if len(O)<8: return 'not drawn'
        h=run([x[3]*c+math.floor(x[2]+1e-3)+x[4] for x in O],c*r); v,_=line([x[0]*L for x in O],h); s=(h[0]-v*O[0][0]*L)%(c*r); return dict(life=L,fps=v,first=0. if s>c*r-.15 else s)
    L,O=states(e,c,r,{},0,G); O=[x for x in O if x]
    if not L or len(O)<AGES//2: return 'not drawn'
    z=run([x[2]%1. for x in O],1.); t=[x[0] for x in O]; a,b=line(t,z)
    if max(abs(a*p+b-q) for p,q in zip(t,z))>.2: return 'no even run'
    col=[round(x[2]-(a*p+b)) for x,p in zip(O,t)]; h=run([(x[3]*c+q%c+x[4])%(c*r) for x,q in zip(O,col)],c*r); v,s=line([p*L for p in t],h); W=[x[1] for x in O]; d=0.; w1=0.
    L2,Q=states(e,c,r,{44:1.},0,[.3]); q0=states(e,c,r,{},0,[.3])[1]
    if Q and Q[0] and q0 and q0[0]:
        d=Q[0][2]-q0[0][2]
        if abs(d)>1e-3 and abs(a)<.02:
            g=min(1.,max(0.,d+b-math.floor(b+.5))); w1=q0[0][1]+(Q[0][1]-q0[0][1])/max(1e-3,1-(1-g)**2)
        else: d=0.
    g=0.
    if d:
        y=[states(e,c,r,{},0,[.02],start=q)[1] for q in(19900,19800)]
        if all(q and q[0] for q in y): h=[x[3]*c+(math.floor(x[2]+.5)%c)+x[4] for x in(y[0][0],y[1][0])]; g=(h[1]-h[0])*10
    return dict(life=L,fps=v,first=s%(c*r),t=t,w=W,run=(round(a,2),b-math.floor(b+.5) if d else b%1.,d,g),wide=w1)
def calm(a):
    f,i=a; import io,contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        try: return a,_calm(f,i)
        except Exception as x: return a,None
def _calm(f,i):
    begin(); import fx2_place as FP,statistics as Q; S=sys.modules['fx2_sim']; ST=sys.modules['fx2_stat']; e=FP.emitters(f)[i]; FP.static(e); T=ST.env(e); O=[]
    for s in range(1,40):
        if len(O)>=20 or s>12 and not O: break
        T2=dict(T,frac=(s*.618)%1)
        g=S.spawn(e,20.+s*.13,T2,seed=s,idx=(s*37)%64)[1]; P=FP.pstate(g)
        if not P: continue
        L=FP.fl(P[32])
        if not .02<L<30: continue
        dt=max(1/120,L/14); _,t=S.track(e,20.+s*.13,T2,seed=s,idx=(s*37)%64,dt=dt,maxs=L*.6); q=[(x[0],x[2]['p']) for x in t if x[2]]
        if len(q)<3: continue
        n,p=q[-1]; o=q[0][1]; k=2/(1-math.exp(-2*(n-q[0][0]))); O.append([100*k*(p[z]-o[z]) for z in(0,2,1)])
    return [1.732*Q.pstdev(x) for x in zip(*O)] if len(O)>=8 and all(math.isfinite(v) for x in O for v in x) else None
def goes(a):
    f,i=a; import io,contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        try: return a,_goes(f,i)
        except Exception as x: return a,None
def _goes(f,i):
    begin(); import fx2_place as FP; from fx2_t1 import mats; S=sys.modules['fx2_sim']; e=FP.emitters(f)[i]; FP.static(e); FP.env(e); o=[]; at=lambda T,p:{**T,0:(p,0,0),96:(p,0,0),48:(-p,0,0),144:(-p,0,0)}
    for cam in(4.,10.,30.):
        for seed in range(1,9):
            T={'u':.5,'start':19700,'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':cam,'frac':(.618*seed)%1}; g=S.spawn(e,20.,T,seed=seed,idx=seed)[1]; P=FP.pstate(g)
            if not P: continue
            L=FP.fl(P[32]); L=L if 0<L<1e4 else 10.; dt=min(L/6,.2); X=[]
            for x in(0.,5.):
                t=S.track(e,20.,dict(T,mats=lambda n,x=x,T=T,dt=dt:mats(dict(at(T,x),dt=dt))),seed=seed,idx=seed,dt=dt,maxs=dt*3.5)[1]; X.append([(y[2] or {}).get('p') for y in t[1:4]] if t else [])
            d=[q[0]-p[0] for p,q in zip(*X) if p and q]
            if d: o.append(d[-1]/5)
        if len(o)>2: return sum(o)/len(o)
    return None
PF=('E:/DemonsSouls/data/other/scripts/','E:/DemonsSouls/data/other/particles/')
def stands(p):
    begin(); import ds_wind as W
    return os.path.basename(p)[:-5],[(f,[round(float(100*v),2) for v in(m[3,0],m[3,2],m[3,1])]) for f,m in W.parts(p)]
def offsets(d,pool):
    import glob
    T={p:open(p,encoding='utf8',errors='replace').read().split('\n') for p in sorted(glob.glob(d+'fx*.txt')) if os.path.basename(p) not in('fxpath.txt','fxstream.txt','fxwind.txt')}; want={l.split()[1] for L in T.values() for l in L if l[:2]=='K ' and len(l.split())>1 and 'auto_face' not in l}
    P={}
    for r in PF:
        for p in glob.glob(r+'**/*.cgpr',recursive=True):
            k=os.path.basename(p)[:-5]
            if k in want: P.setdefault(k,p.replace('\\','/'))
    A=dict(pool(stands,sorted(P.values()),'offsets',8)); n=0
    for p,L in T.items():
        k=None; old=list(L)
        for i,l in enumerate(L):
            w=l.split()
            if w[:1]==['K']: k=w[1] if len(w)>1 else None
            elif w[:1] in(['C'],['E']): k=None
            elif w[:1]==['F'] and k in A and len(w)==5 and all(abs(float(x))<1e-6 for x in w[2:]):
                f=w[1].split(':')[-1]; q=[a for g,a in A[k] if g==f]
                if len(q)==1 and max(map(abs,q[0]))>3: L[i]='F %s %g %g %g'%(w[1],*q[0]); n+=1
        if L!=old: open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L)); print('written',os.path.basename(p))
    print('parts of effect groups put in their places',n,'prefabs',len(A)); assert n>10,'the places of the parts could not be read'
def main(d=D):
    W=begin(); import ds_fx as F; T=W.tables(d); have={f.split('/')[-1]:f for f in F.all_effects()}; want=sorted({W.base(l.split(' ')[1].strip()) for L in T.values() for l in L if l[:2]=='C '}&set(have)); K=dict(F.pool(kinds,want,'kinds',16)); J=[(f,i,k,c,r) for f,o in K.items() for i,_,_,c,r,k in o if k]; M={}; left=collections.Counter()
    for a,o in F.pool(measure,J,'strips'):
        if isinstance(o,str): left[a[2]+' '+o.split('(')[0]]+=1
        else: M[a[0],a[1]]=(a[2],a[3],a[4],o)
    fly=set(); import ds_stream; fly=set(ds_stream.jobs()[0])&set(have); near={a:v for a,v in F.pool(goes,[(f,i) for f in sorted(fly) for i,_,_,_,_,k in K.get(f,()) if not k],'along') if v is not None}; n=collections.Counter(); spell={f for f in want if f in K and ('/magic/' in '/'+have[f] or f in fly)}; still={a:v for a,v in F.pool(calm,[(f,i) for f in sorted(spell) for i,_,_,_,_,k in K[f] if k!='strip'],'calm',4) if v}; G=set()
    for p,L in T.items():
        out=[]; f=''; seen=None; j=0
        while j<len(L):
            l=L[j]; w=l.split(' ')
            if w[0]=='C': f=W.base(w[1].strip()); seen=collections.Counter()
            if w[0]!='E' or len(w)<46 or f not in K: out.append(l); j+=1; continue
            q=j+1
            while q<len(L) and L[q][:2] not in('E ','C ','K ') and L[q].strip(): q+=1
            more=L[j+1:q]; t=w[1].lstrip('&%@~'); A=[x for x in K[f] if t in x[2]]; A=[x for x in A if x[2][-1 if x[5]=='flow' else 0]==t] or A; x=A[min(seen[t],len(A)-1)] if A else None; seen[t]+=1; m=M.get((f,x[0])) if x else None; lay=next((z for z in more if z[:2]=='X '),'')
            if m and m[0]=='flow':
                if (int(float(w[2])),int(float(w[3])))!=tuple(m[1:3]) or abs(float(w[24])-m[3]['fps'])>.08*abs(m[3]['fps']): w[2],w[3]=str(m[1]),str(m[2]); w[24]=w[25]='%.4g'%m[3]['fps']; w[26]=w[27]='%.4g'%m[3]['first']; more=[z for z in more if z[:3]!='St ']; n['sheet']+=1
            elif m and lay[:4]!='X 3 ':
                o=m[3]; w[2],w[3]=str(m[1]),str(m[2]); nk=int(float(w[39]))
                for z in range(nk):
                    s=40+10*z; at=float(w[s]); g=min(range(len(o['t'])),key=lambda y:abs(o['t'][y]-at)); w[s+1]='%.4g'%o['w'][g]; w[s+2]='%.4g'%(o['wide'] or o['w'][g])
                w[22]=w[23]='1'
                if abs(o['fps'])>.05: w[24]=w[25]='%.4g'%o['fps']; w[26]=w[27]='%.4g'%o['first']; more=[z for z in more if z[:3]!='St ']
                else: w[24]=w[25]='0'
                more=[z for z in more if z[:2]!='X ']; g=next((y for y,z in enumerate(more) if z[:2]=='G '),-1); more.insert(g+1,'X 4 %.4g %.4g %.4g %.4g 0 0 0 0'%o['run']); n['strip']+=1
            elif x and not m:
                v=near.get((f,x[0]))
                if v is not None and v>.6 and not any(z[:2]=='Y ' for z in more): g=next((y for y,z in enumerate(more) if z[:2]=='G '),-1); more.insert(g+1,'Y 1 -1'); n['goes along']+=1; print('goes along',f,x[1],'%.2f'%v)
            v=still.get((f,x[0])) if x else None
            if v and os.path.basename(p).startswith(('fxg','fxmore')):
                Z=[]
                for z in range(3): h=(float(w[17+2*z])-float(w[16+2*z]))/2; Z.append(v[z]/h if h>1.4*v[z]+4 else 1.); G.add((f,x[1],round(h),round(v[z]))) if Z[-1]<1 else 0
                more=[z for z in more if z[:3]!='Vs ']
                if min(Z)<1: g=next((y for y,z in enumerate(more) if z[:2]=='G '),-1); more.insert(g+1,'Vs %.3g %.3g %.3g'%tuple(Z))
            out+=[' '.join(w)]+more; j=q
        T[p]=out
    for z in sorted(G): print('calmer',*z)
    print('strips',dict(n),'measured',len(M),'left',dict(left)); assert n['strip']>15 and n['sheet']>1,'the strips could not be read'
    keep={p:'\n'.join(L) for p,L in T.items()}
    for p,L in T.items():
        s=keep[p]
        if s!=open(p,encoding='utf8',errors='replace').read(): open(p,'w',encoding='utf8',newline='\n').write(s); print('written',os.path.basename(p))
    offsets(d,F.pool)
if __name__=='__main__':
    import ds_strip; ds_strip.main(*sys.argv[1:])
