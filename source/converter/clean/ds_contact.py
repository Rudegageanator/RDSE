import os,sys,re,glob,math
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
for q_ in(R+'clean',R+'out',R+'tools'):
    if q_ not in sys.path: sys.path.append(q_)
if 'fx2_names' not in sys.modules: import types; m_=types.ModuleType('fx2_names'); m_.rooms=[]; m_.props=lambda *a,**k: {}; sys.modules['fx2_names']=m_
WHO={'c5010':('tower_knight_skinned_collision',(-15.57,48.,430.))}
LAYERS=((0,'smoke_wispy_8x8_softer_pfx',6000.,2.,120,12),(1,'@debris_brick01',30000.,3.,260,20),(2,'@debris_brick04',6000.,7.,90,24),(3,'default_pfx',75000.,4.5,420,14),(5,'splash_2x2_pfx',30000.,9.,130,8))
HZ=60; G={}
def body(c):
    if G.get('c')==c: return
    import numpy as np,ds_fx as F,contextlib
    with contextlib.redirect_stdout(F.quiet):
        g=F.mesher(); import clip_frames as CF,char_mesh as CM; FP=sys.modules['fx2_place']; E=FP.emitters(WHO[c][0]); p=next(p for p in E[0]['paths'] if p.endswith('.cmsh')); I,A,Q=g['mesh'](p); m=CM.read(g['mfile'](p))
    w=m['bw']/np.maximum(1,m['bw'].sum(1,keepdims=True)); X=np.concatenate([m['pos'],np.ones((len(m['pos']),1))],1); q=m['pos'][I]; a=.5*np.linalg.norm(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=1)
    G.update(c=c,g=g,CF=CF,FP=FP,E=E,I=I,Q=Q,w=w,bi=m['bi'],X=X,A=a,T=float(a.sum()),look=g['lookup'](E[3]))
def bones(c,key):
    import numpy as np
    CF=G['CF']; W=CF.pose(c,key)
    if W is None: return None
    W=np.asarray(W,float)
    if W.shape[2]==3: W=np.concatenate([W,np.tile([[[[0,0,0,1.]]]],(W.shape[0],W.shape[1],1,1))],2)
    return (W@CF.skel(c)[1][None])[:,:,:3]
def height(S):
    import numpy as np
    y=np.zeros(len(G['X']))
    for k in range(4): y+=G['w'][:,k]*np.einsum('nj,nj->n',S[G['bi'][:,k],1],G['X'])
    return y
def places(S,V):
    import numpy as np
    o=np.zeros((len(V),3))
    for k in range(4): o+=G['w'][V,k:k+1]*np.einsum('nij,nj->ni',S[G['bi'][V,k]],G['X'][V])
    return o
def when(a):
    import numpy as np
    c,key=a; body(c); S=bones(c,key)
    if S is None: return key,[]
    O=[]; p=None; I=G['I']
    for f in range(len(S)):
        t=height(S[f])[I].mean(1)
        if p is not None:
            v=(t-p)*30; n=((t>-.5)&(t<1.2))|((p>-.5)&(p<1.2)); s=n&(abs(v)>2.); h=float((G['A'][s&(v<-5)]*np.minimum(1,(-v[s&(v<-5)]-5)/35)).sum())/G['T']; d=float(G['A'][s].sum())/G['T']; O.append((f,h,d))
        p=t
    return key,O
def _frame(m,at):
    for b in(0,96,48,144):
        for r in range(3):
            for k in range(3): m.f(6,b+16*r+4*k,1. if r==k else 0.)
            m.f(6,b+16*r+12,at[r]*(1 if b in(0,96) else -1))
    for r in range(3):
        for k in range(4): m.f(44,48+16*r+4*k,1. if r==k else 0.)
    m.f(4,4,1/HZ); m.f(4,8,float(HZ)); m.f(4,7612,at[0]); m.f(4,7628,at[1]); m.f(4,7644,at[2]+8)
def fall(a):
    import numpy as np,contextlib,ds_fx as F
    c,key,f0,f1,L=a; body(c); S=bones(c,key); at=np.array(WHO[c][1]); g=G['g']; FP=G['FP']; fl=FP.fl; I=G['I']; O=[]; import fx_ways as W
    n_ok=n_no=0; err=None; n,_,rate,least,cap,M=L; e=G['E'][n]; model=any(p.endswith('.cmdl') for p in e['paths']); rng=np.random.default_rng(key*16+n+f0)
    with contextlib.redirect_stdout(F.quiet):
        P=FP.par(e)
        for f in range(f0,f1):
            y0,y1=height(S[f]),height(S[f+1])
            for h in range(HZ//30):
                a0,a1=h*30/HZ,(h+1)*30/HZ; t0=(y0+(y1-y0)*a0)[I].mean(1); t1=(y0+(y1-y0)*a1)[I].mean(1); v=(t1-t0)*HZ; s=np.nonzero((((t1>-.5)&(t1<1.2))|((t0>-.5)&(t0<1.2)))&(abs(v)>least))[0]
                if not len(s): continue
                A=np.cumsum(G['A'][s]); k=rate/HZ*A[-1]/G['T']; k=int(k)+(rng.random()<k%1); 
                if not k: continue
                J=s[np.searchsorted(A,rng.random(k)*A[-1])]; V=I[J].reshape(-1); q0,q1=places(S[f],V),places(S[f+1],V); X0=(q0+(q1-q0)*a0+at).reshape(-1,3,3); X1=(q0+(q1-q0)*a1+at).reshape(-1,3,3); now=20.+f/30+a1/30
                for j in range(k):
                    q={sl:np.array(x[I[J[j]]]) for sl,x in G['Q'].items()}; q[1]=X1[j]; q[9]=X0[j]; g['CUR']['t']=q; sd=int(rng.integers(1,1<<30))
                    T=dict(field=G['look'],tex=G['look'],u=.5,start=15000,par=P,scale=(1.,1.,1.),burst_index=-1,cam=20.,frac=float(rng.random()),pre=lambda m:_frame(m,at)); T=g['prep'](e,T,float(rng.random())); T['tex']=T['field']=G['look']
                    try: P0,tr=g['_tr'](e,now,T,seed=sd,idx=int(rng.integers(64)),dt=1/30,maxs=6.)
                    except Exception as x: n_no+=1; err=x; continue
                    n_ok+=1
                    if P0 is None or len(tr)<3: continue
                    Y=[y for y in tr if y[1] and 0 in y[1]]
                    if model:
                        N=[k_ for k_,y in enumerate(Y) if y[3] is not None]
                        if len(N)<3: continue
                        th,ax,q0_,bad=W.turning([Y[k_][3] for k_ in N]); U=dict(zip(N,th)); last=0.; Z=[]
                        for k_,y in enumerate(Y):
                            last=U.get(k_,last); m_=y[3]; z=[float(np.linalg.norm(np.array(m_).reshape(3,4)[:,b])) for b in(0,2,1)] if m_ is not None else None; Z.append((y[0],[fl(y[1][b]) for b in(0,4,8)],(last,0.,1.,*z) if z else None))
                    else: Z=[(y[0],[float(b) for b in y[2]['p']] if y[2] else [fl(y[1][b]) for b in(0,4,8)],(100*y[2]['w'],100*y[2]['h'],y[2]['op'],*y[2]['rgb'][:3]) if y[2] else None) for y in Y]
                    d=[k_ for k_,z in enumerate(Z) if z[2]]
                    if not d or (not model and max(Z[k_][2][2] for k_ in d)<.004): continue
                    if not model and Z[d[-1]][0]<Z[-1][0]-.1: Z=Z[:d[-1]+2]
                    x=np.array([[100*(p[0]-at[0]),100*(p[2]-at[2]),100*(p[1]-at[1]),*(z or ((lambda w:(*w[:2],0.,*w[3:]) if not model else w)(Z[min(d,key=lambda b:abs(b-k_))][2])))] for k_,(t,p,z) in enumerate(Z)]); t=np.array([z[0] for z in Z]); B=np.stack([np.interp(np.linspace(0,t[-1],M),t,x[:,b]) for b in range(9)],1)
                    if model:
                        for k_,b in enumerate((*ax,*q0_)): B[k_,4]=b
                    O.append((f/30+a1/30,float(t[-1]),B.tolist()))
    if n_no>n_ok+3: raise err
    return O
def moves(c):
    import clip_frames as CF
    return sorted({int(m[1])*10000+int(m[2]) for m in(re.search(r'a(\d\d)_(\d{4})\.cani$',p) for p in glob.glob(CF.CH+CF.folder(c)+'/animation/_cmn/a*_*.cani')) if m})
def measure(c='c5010',only=None):
    import ds_fx as F
    K=[k for k in moves(c) if not only or k in only]; Z=[]; H=[]
    for r in sorted(F.pool(when,[(c,k) for k in K],'where his body strikes the floor'),key=lambda x:x[0]):
        key,O=r; g=[]
        for f,h,d in O:
            if h>2e-4 or d>.004: g[-1].append((f,h,d)) if g and f-g[-1][-1][0]<=9 else g.append([(f,h,d)])
        H+=[(key,q[0][0]-1,q[-1][0]+1,sum(x[1] for x in q)) for q in g if sum(x[1] for x in q)>.0015 or max(x[2] for x in q)>.03]
    print(len(K),'moves,',len(H),'blows on the floor',flush=True); J=[]
    for key,a,b,_ in H:
        for L in LAYERS:
            for f in range(a,b,2): J.append((c,key,max(0,f),min(f+2,b),L,(key,a)))
    got={}
    for k,n,r in F.pool(_fall,J,'what flies off'): got.setdefault((k,n),[]).extend(r)
    for key,a,b,h in H:
        S=[]
        for L in LAYERS:
            O=sorted(got.get(((key,a),L[0]),[]),key=lambda x:x[0]); n=len(O)
            if n>L[4]: O=[O[int(q*n/L[4])] for q in range(L[4])]
            if O: S.append((L[1],n,O))
        if S: t0=min(o[0] for _,_,O in S for o in O); Z.append((key,round(max(0.,t0-1/60),4),[(p,n,[(t-t0,l,V) for t,l,V in O]) for p,n,O in S])); print(key,'at %.2f s'%t0,[(p,n) for p,n,_ in S],flush=True)
    return Z
def _fall(a): return a[5],a[4][0],fall(a[:5])
FLASH={3000:(3.1667,5e6),3030:(1.7667,1e6),9920:(5.1667,1e6)}; CURVE=((0.,0.),(.15,1.),(.2,1.),(.35,0.)); BLUE=(.2682,.5204,1.)
TEMPLATE={'smoke_wispy_8x8_softer_pfx':('8','8','1','0'),'splash_2x2_pfx':('2','2','1','0'),'@debris_brick01':('1','1','1','0'),'@debris_brick04':('1','1','1','0'),'default_pfx':('1','1','0','1')}
def blaze(key,t0,S):
    import numpy as np
    if key not in FLASH: return []
    ts,I=FLASH[key]; O=[]; sp=[v for p,_,V in S for v in V if p=='default_pfx' and abs(t0+v[0]-ts)<.4]
    if not sp: return []
    C=np.median([v[2][0][:3] for v in sp],0); C[2]+=40.
    for p,n,V in S:
        if p not in('splash_2x2_pfx','smoke_wispy_8x8_softer_pfx'): continue
        W=[]
        for b,l,X in V:
            Y=[]; top=0.
            for m,x in enumerate(X):
                t=t0+b+l*m/(len(X)-1)-ts; f=float(np.interp(t,[q[0] for q in CURVE],[q[1] for q in CURVE])); r=max(.8,float(np.linalg.norm(np.array(x[:3])-C))/100); e=I*.07958/(r*r)*f/math.pi*min(.5,max(x[6:9])); top=max(top,e*x[5]); Y.append([*x[:6],*[e*q for q in BLUE]])
            if top>4.: W.append((b,l,Y))
        if W: O.append(('&'+p,len(W),W))
    return O
def put(d,Z,c='c5010'):
    rd=lambda n:open(d+n,encoding='utf8').read().split('\n')
    def save(n,L):
        while L and not L[-1].strip(): L.pop()
        open(d+n,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
    F={n:rd(n) for n in('fxg.txt','fxg_all.txt','fxg_tk.txt') if os.path.exists(d+n)}; best={}
    for L in F.values():
        for l in L:
            if l[:2]!='E ': continue
            w=l.split(' '); t=TEMPLATE.get(w[1])
            if t and tuple(w[2:6])==t and len(w)>60 and (w[1] not in best or w[1]=='default_pfx' and w[7]=='6000'): best[w[1]]=w
    assert len(best)==len(TEMPLATE),('no row to go by',set(TEMPLATE)-set(best)); mark='hits_%s_'%c
    L=F['fxg_tk.txt']; O=[]; skip=False
    for l in L:
        if l[:4]=='# >>' and mark in l: skip=True
        if not skip: O.append(l)
        if l[:4]=='# <<' and mark in l: skip=False
    while O and not O[-1].strip(): O.pop()
    P=[]; O.append('# >>> '+mark); C=[]; A=[]
    for n_,(key,t0,S) in enumerate(Z):
        nm=mark+'%d_%d'%(key,n_); O.append('C g:'+nm); ln=0.
        for r,(pic,n,V) in enumerate(list(S)+blaze(key,t0,S)):
            own=pic[0]=='&'; pic=pic.lstrip('&'); w=list(best[pic])
            if own: w[4],w[5]='0','1'
            N=len(V); w[7]=str(N); lf=sorted(v[1] for v in V); w[8],w[9]='%.4g'%lf[0],'%.4g'%max(lf[-1],lf[0]+.01); q=[sorted(v[2][0][j] for v in V) for j in range(3)]
            for j in range(3): w[10+2*j],w[11+2*j]='%.4g'%q[j][0],'%.4g'%q[j][-1]; w[16+2*j]=w[17+2*j]='0'
            w[22]=w[23]='1'; O.append(' '.join(w)); B=[max(0.,v[0]) for v in V]; ln=max(ln,B[-1]+lf[-1]); m=min(8,N); pt=[(0.,1 if B[0]<.02 else 0)]
            for k in range(1,m+1): j=int(k*N/m); pt.append((max(pt[-1][0]+.001,B[j-1]-.012),j))
            O.append('G 0 0 %d 0 0 0 -1 0 %d '%(pic=='default_pfx',len(pt))+' '.join('%.4g %d'%x for x in pt))
            if pic[0]=='@': O.append('Z 0')
            M=len(V[0][2]); P+=['P %s#%d %s %d %d%s'%(nm,r,pic,N,M,' turn' if pic[0]=='@' else '')]+['p %.4g %.4g '%(b,v[1])+' '.join('%.4g'%x for y in v[2] for x in y) for b,v in zip(B,V)]
        O+=['K '+nm,'F g:%s 0 0 0'%nm]; T='%.4f'%t0; T=T.rstrip('0').rstrip('.') or '0'; C.append('clip %s %d %s %s - %.4g'%(c,key,T,nm,ln)); A.append('A %s %d %s %s - - 0 0 0 0 0 0 1'%(c,key,T,nm))
    O.append('# <<< '+mark); F['fxg_tk.txt']=O; save('fxg_tk.txt',O)
    L=[l for l in F['fxg_all.txt'] if not(l[:5]=='clip ' and mark in l)]; i=max(k for k,l in enumerate(L) if l.startswith('clip %s '%c)); L[i+1:i+1]=C; save('fxg_all.txt',L); save('fxframe.txt',A+[l for l in rd('fxframe.txt') if mark not in l])
    p=d+'fxpath.txt'; skip=False
    with open(p,encoding='utf8') as a,open(p+'.t','w',encoding='utf8',newline='\n') as b:
        for l in a:
            if l[:2]=='P ': skip=mark in l
            if not skip and l.strip(): b.write(l)
        b.write('\n'.join(P)+'\n')
    os.replace(p+'.t',p); print('blows on the floor written',len(Z),'layers',sum(len(z[2]) for z in Z),'ways',sum(len(s[2]) for z in Z for s in z[2]))
def main():
    Z=measure(); assert len(Z)>=10,'what flies off the floor could not be measured: %d'%len(Z); put(D,Z)
if __name__=='__main__':
    import ds_contact as M_; put,main=M_.put,M_.main
    a_=sys.argv[1:]
    if len(a_)>1 and a_[0]=='put': import pickle; put(a_[1],pickle.load(open(a_[2],'rb')))
    else: main()
