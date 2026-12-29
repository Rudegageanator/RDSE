import sys,os,json,numpy as np
from multiprocessing import Pool
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out/fire']; D=R+'NexusUE/Content/Ds/Data/'
KEEP={'Storms':(933,-39329,10683,7500),'Latria':(-58000,-16500,20643,6000)}
WORLDS=['Tutorial','TutorialDragon','Boletaria','Storms','Latria','Stonefang','Valley']
SKIP=('occluder','shadowcaster','shadow_caster','mountain','collision','sky')
def away(L):
    import collections; f=R+'clean/rules/lamps_kept.txt'; W={}; n=collections.Counter(); o=[]
    if os.path.exists(f):
        for l in open(f,encoding='utf8'):
            a=l.split()
            if len(a)==6 and a[0]!='#': W[a[0],a[1],int(a[2])]=' '.join(a[3:])
    for l in L:
        a=l.rstrip('\n').split()
        if a[:1]==['N'] and a[6]=='2':
            k=(a[1],a[2]); w=W.get((*k,n[k])); n[k]+=1
            if w: l=' '.join(a[:9])+' '+w+('\n' if l.endswith('\n') else '')
        o.append(l)
    return o
def lamps(w):
    for l in open(D+'look_%s.txt'%w,encoding='utf8'):
        a=l.split()
        if a and a[0]=='L' and len(a)>23 and a[2]=='0': yield a
S=None; K=None
def init(w):
    global S,K,C,Q
    import look as K; K.EX.setdefault('TutorialDragon',['export_void/tut/m08_02'])
    S=[s for s in K.scene(w) if not any(k in s[1] for k in SKIP)]; C=np.array([s[5] for s in S]); Q=np.array([s[6] for s in S])
def near(a):
    P=np.array([float(a[6]),float(a[8]),float(a[7])])/100; Dv=np.array([float(a[9]),float(a[11]),float(a[10])]); n=160; i=np.arange(n)+.5; z=1-2*i/n; ph=i*np.pi*(1+5**.5); d=np.stack([np.cos(ph)*np.sqrt(1-z*z),z,np.sin(ph)*np.sqrt(1-z*z)],1)
    if a[1]=='1':
        co=np.cos(np.radians(float(a[17]))); z=1-(1-co)*i/n; r=np.sqrt(np.maximum(0,1-z*z)); ax=Dv/np.linalg.norm(Dv); u=np.cross(ax,[0,1.,0] if abs(ax[1])<.9 else [1.,0,0]); u/=np.linalg.norm(u); v=np.cross(ax,u); d=ax*z[:,None]+u*(np.cos(ph)*r)[:,None]+v*(np.sin(ph)*r)[:,None]
    best=np.full(n,9.)
    for j in np.where(np.linalg.norm(C-P,axis=1)<Q+1.)[0]:
        ex,m,M,t,s,c,q=S[j]
        for name,V,I in K.glb(ex,m):
            if any(k in name for k in SKIP): continue
            W=(V*s)@M+t; A,B,E=W[I[:,0]],W[I[:,1]],W[I[:,2]]; k=(np.minimum(np.minimum(A,B),E)<=P+1).all(1)&(np.maximum(np.maximum(A,B),E)>=P-1).all(1)
            if not k.any(): continue
            A,B,E=A[k],B[k],E[k]; e1=B-A; e2=E-A; T=P-A; qv=np.cross(T,e1)
            for f in range(0,n,40):
                h=np.cross(d[f:f+40][:,None],e2[None]); dt=(e1[None]*h).sum(2); g=np.where(abs(dt)>1e-14,1/np.where(abs(dt)>1e-14,dt,1),0); u=g*(T[None]*h).sum(2); v=g*(d[f:f+40]@qv.T); L=g*(qv*e2).sum(1)[None]
                y=(abs(dt)>1e-14)&(u>=0)&(v>=0)&(u+v<=1)&(L>.005); L=np.where(y,L,9.); best[f:f+40]=np.minimum(best[f:f+40],L.min(1))
    return float((best<1).mean()),float(best.min())
if __name__=='__main__':
    A=[a for a in sys.argv[1:] if not a.startswith('-')] or WORLDS; o={}
    old=[l.rstrip('\n') for l in open(R+'out/lampfall.txt')] if os.path.exists(R+'out/lampfall.txt') else []
    for w in WORLDS: o[w]=[l for l in old if l.startswith('N '+w+' ')]
    for w in A:
        L=list(lamps(w)); 
        with Pool(int(os.environ.get('NP','6')),init,(w,)) as p: F=p.map(near,L,chunksize=4)
        o[w]=[]; c=[0,0,0]; fog=0
        for a,(s,b) in zip(L,F):
            q=list(map(float,a[6:9])); kp=w in KEEP and abs(q[2]-KEEP[w][2])<3000 and sum((q[i]-KEEP[w][i])**2 for i in range(3))**.5<KEEP[w][3]
            k=2 if kp else 1 if s>.01 or a[4]=='1' else 0; c[k]+=1; fog+=k==1 and s<=.01; o[w].append('N %s %s %s %s %s %d %.2f %.0f'%(w,a[23],a[6],a[7],a[8],k,s,min(b,9)*100))
        print(w,len(L),'lamps: free %d, parts %d (%d only for the fog), kept %d'%(c[0],c[1],fog,c[2]),flush=True)
    import fallfit; Rr=[]; S=set()
    for w in WORLDS: S|={round(max(1.,float(a[16])/100),3) for a in lamps(w)}
    r=1.
    while r<160:
        if not any(abs(np.log(r/x))<.05 for x in S): S.add(round(r,3))
        r*=1.09
    for x in sorted(S):
        p,mx,rm=fallfit.fit(x,1 if x<=1.25 else 2 if x<=11 else 3 if x<=31 else 4,5); f,fm=fallfit.fog(x,p); Rr.append('R %.5g %d '%(x,len(p))+' '.join('%.4g %.4g %.4g %.4g'%(a,e,k,g) for (a,e,k),g in zip(p,f))); print('reach %.2f: %d parts, worst %.2f, mean %.3f, fog worst %.2f'%(x,len(p),mx,rm,fm),flush=True)
    Rr+=['K %s %g %g %g %g'%(w,*v) for w,v in KEEP.items()]
    T='\n'.join(away(Rr+[l for w in WORLDS for l in o[w]]))+'\n'; open(R+'out/lampfall.txt','w',newline='\n').write(T)
    if '--live' in sys.argv: open(D+'lampfall.txt','w',newline='\n').write(T)
    print(len(Rr),'reaches,',sum(map(len,o.values())),'lamps')
