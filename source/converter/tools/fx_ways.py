import sys,os,io,contextlib,glob,struct,math,time
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out']
PLACE={}
DICE=[0.]
def dice(DR):
    if getattr(DR,'_dice',0): return
    P0=DR.prep; DR._dice=1; import random
    def prep(e,T,seed):
        q=P0(e,T,seed); n=None if 'tex' in q else flow(e)
        if n: q['tex']=field(n)
        old=q['pre']; cb=struct.unpack_from('<I',e['raw'],0)[0]; f0=DICE[0]; rnd=random.Random(f0); k=[0]
        def pre(m):
            old(m)
            for z in range(cb,cb+4096,4): m.u(2,z,0)
            m.f(3,0,f0 if k[0]==0 else rnd.random()); k[0]+=1
        q['pre']=pre; return q
    DR.prep=prep
FIELD={}
def field(name,wrap=True):
    if name not in FIELD:
        import numpy as np
        p=next((q for q in(R[:3]+'DemonsSouls/data/textures_dds/'+d+'_ps5/%s.dds'%name for d in('particles/vector_fields/','textures/vfx/vector_field/')) if os.path.exists(q)),None)
        if not p: FIELD[name]=None
        else:
            b=open(p,'rb').read(); h,w=struct.unpack_from('<2I',b,12); d=struct.unpack_from('<I',b,24)[0]; v=np.frombuffer(b,np.uint8,w*h*d*4,148).reshape(d,h,w,4).astype(np.float64)/255; S=(w,h,d)
            def f(q):
                if len(q)<3: return [.5]*4
                o=[0.]*4; I=[]; G=[]
                for k in range(3):
                    if q[k]!=q[k] or abs(q[k])>1e7: return [.5]*4
                    x=q[k]*S[k]-.5; i=math.floor(x); G.append(x-i); I.append((i%S[k],(i+1)%S[k]) if wrap else (min(max(i,0),S[k]-1),min(max(i+1,0),S[k]-1)))
                for a in(0,1):
                    for b_ in(0,1):
                        for c in(0,1):
                            g=(G[0] if a else 1-G[0])*(G[1] if b_ else 1-G[1])*(G[2] if c else 1-G[2]); t=v[I[2][c],I[1][b_],I[0][a]]
                            for k in range(4): o[k]+=g*float(t[k])
                return o
            FIELD[name]=f
    return FIELD[name]
def flow(e): return next((x[:-5] for x in e['tex'] if field(x[:-5])),None)
def prepare(s):
    a=sys.argv; sys.argv=['x']; os.chdir(R+'out')
    with contextlib.redirect_stdout(io.StringIO()):
        import fx_arena as FA, numpy as np
        FA.engine()
    sys.argv=a; FP,DR,RN=FA.FP,FA.DR,FA.RN; p=next(glob.iglob(RN.P+'**/%s.cprt'%s,recursive=True)); p=os.path.relpath(p,RN.P)[:-5].replace('\\','/')
    if p not in RN.F: RN.F.append(p)
    at=np.array(PLACE.get(s,(0.,0.,0.))); DR.cfg=lambda seed: dict(at=at,R=np.eye(3),wind=at,imp=at,light=at); DR.EFF[0]=s; FA.ORG[0]=None; dice(DR); return FA,FP,DR,FP.emitters(s)
def birth(a):
    s,i,B=a
    with contextlib.redirect_stdout(io.StringIO()): FA,FP,DR,E=prepare(s)
    e=E[i]; fl=FP.fl; O=[]
    with contextlib.redirect_stdout(io.StringIO()):
        for n,t,nr,fs,fr in B:
            DICE[0]=fs; T={'u':.5,'start':20000,'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':fr}; FP.env(e)
            try: P=FP.pstate(DR.SP0(e,20.+t,DR.prep(e,T,n+1),n+1,nr)[1])
            except Exception as x: continue
            if P and 0 in P: O.append((n,t,nr,fs,fr,fl(P[32]),fl(P[4])))
    return len(B),O
def pool(A,cap):
    import heapq; H=[]; O=[]; no=0
    for x in sorted(A,key=lambda x:(x[1],x[2])):
        while H and H[0]<=x[1]: heapq.heappop(H)
        if len(H)>=cap: no+=1; continue
        heapq.heappush(H,x[1]+max(0.,x[5])); O.append(x)
    return O,no
def quat(R):
    import numpy as np
    w=math.sqrt(max(0.,1+R[0,0]+R[1,1]+R[2,2]))/2; x=math.sqrt(max(0.,1+R[0,0]-R[1,1]-R[2,2]))/2; y=math.sqrt(max(0.,1-R[0,0]+R[1,1]-R[2,2]))/2; z=math.sqrt(max(0.,1-R[0,0]-R[1,1]+R[2,2]))/2
    k=int(np.argmax((w,x,y,z)))
    if k==0: return np.array(((R[2,1]-R[1,2])/(4*w),(R[0,2]-R[2,0])/(4*w),(R[1,0]-R[0,1])/(4*w),w))
    if k==1: return np.array((x,(R[0,1]+R[1,0])/(4*x),(R[0,2]+R[2,0])/(4*x),(R[2,1]-R[1,2])/(4*x)))
    if k==2: return np.array(((R[0,1]+R[1,0])/(4*y),y,(R[1,2]+R[2,1])/(4*y),(R[0,2]-R[2,0])/(4*y)))
    return np.array(((R[0,2]+R[2,0])/(4*z),(R[1,2]+R[2,1])/(4*z),z,(R[1,0]-R[0,1])/(4*z)))
def turning(Q):
    import numpy as np
    A=[]
    for x in Q:
        m=np.array(x).reshape(3,4)[:,:3]; m=m/np.maximum(np.linalg.norm(m,axis=0),1e-9); A.append(m[[0,2,1]][:,[0,2,1]])
    V=[]
    for a,b in zip(A,A[1:]):
        R=b@a.T; an=math.acos(max(-1.,min(1.,(np.trace(R)-1)/2))); v=np.array((R[2,1]-R[1,2],R[0,2]-R[2,0],R[1,0]-R[0,1])); V.append(v*(an/max(2*math.sin(an),1e-9)) if an>1e-5 else v*.5)
    if not V: return [0.],np.array((0.,0.,1.)),quat(A[0]),0.
    k=max(range(len(V)),key=lambda q:float(np.linalg.norm(V[q]))); ax=sum(v*(1 if float(v@V[k])>=0 else -1) for v in V); l=float(np.linalg.norm(ax)); ax=ax/l if l>1e-6 else np.array((0.,0.,1.))
    th=[0.]
    for v in V: th.append(th[-1]+math.degrees(float(v@ax)))
    K_=np.array(((0,-ax[2],ax[1]),(ax[2],0,-ax[0]),(-ax[1],ax[0],0))); bad=0.
    for q in range(0,len(A),max(1,len(A)//25)):
        t=math.radians(th[q]); R=np.eye(3)+math.sin(t)*K_+(1-math.cos(t))*K_@K_; E_=A[q]@(R@A[0]).T; bad=max(bad,math.degrees(math.acos(max(-1.,min(1.,(np.trace(E_)-1)/2)))))
    return th,ax,quat(A[0]),bad
def job(a):
    s,i,B,M,low=a
    with contextlib.redirect_stdout(io.StringIO()): FA,FP,DR,E=prepare(s)
    import numpy as np; e=E[i]; fl=FP.fl; O=[]; model=any(p.endswith('.cmdl') for p in e['paths'])
    with contextlib.redirect_stdout(io.StringIO()):
        for n,t,nr,fs,fr,L,_y in B:
            now=20.+t; DICE[0]=fs; T={'u':.5,'start':20000,'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':fr}; FP.env(e)
            try: _,tr=DR.track(e,now,T,seed=n+1,idx=nr,dt=1/60,maxs=L)
            except Exception as x: continue
            if model: S=[(t_,[100*fl(P_[c]) for c in(0,8,4)],(1.,1.,1.,*[float(np.linalg.norm(np.array(x).reshape(3,4)[:,c])) for c in(0,2,1)]) if x is not None else None) for t_,P_,_,x in tr if P_ and 0 in P_]
            else: S=[(t_,[100*fl(P_[c]) for c in(0,8,4)],(100*q['w'],100*q['h'],q['op'],*q['rgb'][:3]) if q else None) for t_,P_,q,_ in tr if P_ and 0 in P_]
            if not S or not any(v for _,_,v in S) or max(p[2] for _,p,_ in S)<100*low: continue
            if model:
                g=[k for k,(t_,P_,_,x) in enumerate((y for y in tr if y[1] and 0 in y[1])) if x is not None]; Y=[y for y in tr if y[1] and 0 in y[1]]; th,ax,q0,bad=turning([Y[k][3] for k in g]); D_=dict(zip(g,th)); c=[*ax,*q0]; last=0.
                for k in range(len(S)): last=D_.get(k,last); S[k]=(S[k][0],S[k][1],(last,0.,1.,*S[k][2][3:]) if S[k][2] else None)
            dr=[k for k,x in enumerate(S) if x[2]]; F=[]
            for k,(t_,p,v) in enumerate(S):
                if v is None: k2=min(dr,key=lambda d:abs(d-k)); v=(*S[k2][2][:2],0.,*S[k2][2][3:])
                F.append((t_,p+list(v)))
            W=[]
            for m_ in range(M):
                t_=L*(m_/(M-1))**(2 if s in EARLY else 1)
                if t_<=F[0][0]: W.append(F[0][1]); continue
                if t_>=F[-1][0]: W.append(F[-1][1]); continue
                j=next(j for j in range(1,len(F)) if F[j][0]>=t_); (t0,a_),(t1,b_)=F[j-1],F[j]; u_=(t_-t0)/max(t1-t0,1e-9); W.append([x+(y-x)*u_ for x,y in zip(a_,b_)])
            if model:
                for m_ in range(min(7,M)): W[m_][4]=float(c[m_])
            O.append((t,L,W,bad if model else 0.))
    return O
def births(s,i,sec,share):
    import _emit_tab as ET; a=ET.totals(s,i,sec); O=[]; p=0
    if not a:
        with contextlib.redirect_stdout(io.StringIO()):
            FA,FP,DR,E=prepare(s); import fx2_move as MV; e=E[i]; Q=[(k/10,max(0.,MV.rate(e,k/10+1e-3))) for k in range(int(sec*10)+2)]
        b=0.; a=[]
        for k in range(int(sec*60)):
            t=k/60; j=min(int(t*10),len(Q)-2); b+=(Q[j][1]+(Q[j+1][1]-Q[j][1])*(t*10-j))/60; a.append((t,b))
        print('rate a second at whole and half seconds',[int(Q[k][1]) for k in range(0,len(Q),5)],'altogether %.0f'%b)
    import random; rnd=random.Random('%s %d'%(s,i))
    for t,b in a:
        fs=rnd.random(); n0=int(p+.5)
        n1=int(b+.5)
        for n in range(n0,n1): O.append((n,t,n-n0,fs,(n-n0+.5)/(n1-n0)))
        p=b
    if share<1: O=[x for x in O if (x[0]*0.6180339887)%1<share]
    return O
RAYS={('shockwave',4)}
EARLY={'scn020000_dragon_landing_dust_01','scn020000_dragon_landing_dust_02'}
def write(who,s,pairs):
    RAY={}
    import numpy as np; D=R+'out/next/%s/src/Content/Ds/Data/'%who; import fx_world as W; S,_,_=W.tables(who); T={}; L=[]
    p=D+'fxpath.txt'; old=open(p,encoding='utf8',newline='').read(); keep=[]; skip=False
    for l in old.split('\n'):
        if l.startswith('P '): skip=l.split()[1].split('#')[0]==s
        if not skip: keep.append(l)
    old='\n'.join(keep).rstrip('\n')+'\n'
    for q in pairs.split(','):
        i,n=map(int,q.split('=')); z=np.load(R+'out/ways/%s_%d.npz'%(s,i)); x=S[s][n]; w=x['l'].split(); V=z['V']; K,M=V.shape[:2]; o=np.argsort(z['born'],kind='stable')
        if (s,i) in RAYS:
            V=V.copy(); d=V[:,0,:3].copy(); d[:,2]=np.abs(d[:,2]); d/=np.maximum(np.linalg.norm(d,axis=1,keepdims=True),1e-6); pj=np.maximum(np.sqrt(np.maximum(0,1-d[:,1]**2)),.1)[:,None]; V[:,:,4]=V[:,:,3]+np.maximum(0,V[:,:,4]-V[:,:,3])/pj; RAY[i]=(n,d)
        L.append('P %s#%d %s . %d%s%s'%(s,n,w[1],M,' early' if s in EARLY else '',' turn' if 'turn' in z and z['turn'] else ''))
        for k in o: L.append('p %.4g %.4g '%(z['born'][k],z['life'][k])+' '.join('%.4g'%v for v in V[k].ravel()))
        f=T.setdefault(x['f'],open(D+x['f'],encoding='utf8',newline='').read().split('\n')); assert f[x['n']-1]==x['l']; w[7]=str(K); w[8]='%.4g'%z['life'].min(); w[9]='%.4g'%z['life'].max(); f[x['n']-1]=' '.join(w); g=f[x['n']].split(); assert g[0]=='G',(s,n); b=np.sort(z['born']); q=np.unique(np.round(np.quantile(b,np.linspace(0,1,40)),4)); f[x['n']]=' '.join(['G','0','0']+g[3:9]+[str(len(q)+1),'0' if q[0]>0 else '-1','0']+['%.4g %d'%(t,int((b<=t+1e-4).sum())) for t in q]); print(s,'layer',i,'row',n,w[1],'particles',K,'samples',M)
    open(p,'w',encoding='utf8',newline='').write(old+'\n'.join(L)+'\n')
    for f,l in T.items(): open(D+f,'w',encoding='utf8',newline='').write('\n'.join(l))
    if RAY:
        import fxlit as KL; q=D+'fxturn.txt'; old=[l for l in open(q,encoding='utf8').read().split('\n') if l] if os.path.exists(q) else []
        for i,(n,d) in RAY.items():
            x=S[s][n]; w=T[x['f']][x['n']-1].split(); h='%016x'%KL.fnv('g:%s|%s|%s|%s|%s|%s'%(s,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47]))); old=[l for l in old if l.split()[1]!=h]+['T %s 5 3 1 1 1 0 0 0 %d %s .'%(h,len(d),' '.join('0 0 0 %.3g %.3g %.3g'%tuple(v) for v in d))]; print('rays',h,len(d))
        open(q,'w',encoding='utf8',newline='\n').write('\n'.join(old)+'\n')
if __name__=='__main__':
    import fx_arena_sets as Z_; PLACE.update(Z_.PLACE)
    if sys.argv[1]=='write': write(sys.argv[2],sys.argv[3],sys.argv[4]); sys.exit()
    from multiprocessing import Pool; import numpy as np
    s=sys.argv[1]; i=int(sys.argv[2]); sec=float(sys.argv[3]); share=float(sys.argv[4]) if len(sys.argv)>4 else 1.; low=float(sys.argv[5]) if len(sys.argv)>5 else -.6; M=int(sys.argv[6]) if len(sys.argv)>6 else 13
    B=births(s,i,sec,share); parts=lambda B,k:[B[q::max(1,len(B)//k)] for q in range(max(1,len(B)//k))]; t0=time.time(); O=[]; A=[]; NP=int(os.environ.get('NP','7'))
    with contextlib.redirect_stdout(io.StringIO()): cap=struct.unpack_from('<I',prepare(s)[3][i]['raw'],0x18)[0]
    with Pool(NP,maxtasksperchild=20) as p:
        for a,o in p.imap_unordered(birth,[(s,i,c) for c in parts(B,200)],1): A+=o
        A1,no=pool(A,cap*share); A2=[x for x in A1 if 0<x[5]<60 and x[6]>=low-1.5]
        print(s,i,'wished %d, accepted %d, dropped because the pool of %d was full %d, not under the floor %d, %.0f s'%(len(B),len(A),cap,no,len(A2),time.time()-t0),flush=True)
        for o in p.imap_unordered(job,[(s,i,c,M,low) for c in parts(A2,20)],1): O+=o
    n=len(B)
    os.makedirs(R+'out/ways',exist_ok=True); O.sort(key=lambda x:x[0]); V=np.array([x[2] for x in O],np.float32); born=np.array([x[0] for x in O]); life=np.array([x[1] for x in O]); np.savez_compressed(R+'out/ways/%s_%d.npz'%(s,i),born=born,life=life,V=V,share=share,turn=any(p.endswith('.cmdl') for p in prepare(s)[3][i]['paths']))
    print(s,i,'asked %d, kept %d, %.0f s'%(n,len(O),time.time()-t0),'life %.2f..%.2f'%(life.min(),life.max()) if len(O) else ''); 
    if len(O) and V.shape[1]>7 and max(x[3] for x in O)>0: print('  turning about one axis: worst error %.2f degrees, median %.3f; turned %.0f..%.0f degrees'%(max(x[3] for x in O),np.median([x[3] for x in O]),V[:,-1,3].min(),V[:,-1,3].max()))
    if len(O): al=[int(((born<=t)&(born+life>t)).sum()) for t in np.arange(0,sec,.5)]; print('  alive each .5 s',al,'height median %.0f 95%% %.0f cm, w %.0f h %.0f, peak op %.2f, radius max %.0f'%(np.median(V[:,0,2]),np.percentile(V[:,:,2],95),np.median(V[:,M//2,3]),np.median(V[:,M//2,4]),np.median(V[:,:,5].max(1)),np.hypot(V[:,:,0],V[:,:,1]).max()))
