import sys,random,time,pickle,os,glob,struct; R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools']; A=sys.argv[1:]; M_=6; BORN={}
def load(X,s,name,at=(50.,20.,30.)):
    np,RN,DR,FP=X.np,X.RN,X.DR,X.FP; p=next(q for q in glob.iglob(RN.P+'**/%s.cprt'%s,recursive=True)); p=os.path.relpath(p,RN.P)[:-5].replace('\\','/')
    if p not in RN.F: RN.F.append(p)
    M=np.eye(4); M[:3,3]=at; DR.cfg=lambda seed: dict(at=M[:3,3],R=M[:3,:3],wind=M[:3,3],imp=M[:3,3],light=M[:3,3]); DR.EFF[0]=s; E=FP.emitters(s); return M,E,next(e for e in E if e['name']==name)
def states(X,E,e,age,step=.25):
    FP,DR=X.FP,X.DR; q=E[struct.unpack_from('<I',e['raw'],0x1C)[0]]; T=dict(u=.5,par=FP.par(q),scale=(1.,1.,1.),burst_index=-1,cam=10.,start=19980,frac=.5); FP.env(q); m,g=DR.SP0(q,20.,DR.prep(q,T,1),1,0); P=DR.PS0(g); L=FP.fl(P[32]); _,tr=DR.TR0(q,20.,DR.prep(q,T,1),1,0,step,min(L,age)); return L,[(t,p) for t,p,_,_ in tr if p]
def bind(X,s,p): DR=X.DR; DR.PARENT.clear(); D={o:x for o,x in p.items() if o<256}; [DR.PARENT.__setitem__((s,k),D) for k in range(DR.PN)]; DR.PARENT[s]=True
def xyz(X,M,p): v=100*(X.np.array([X.FP.fl(p.get(o,0)) for o in(0,4,8)])-M[:3,3]); return X.np.array([v[0],v[2],v[1]])
def ways(X,s,part,of,n,nt):
    import fx_ways as FW; np,FP,DR=X.np,X.FP,X.DR; fl=FP.fl; M,E,e=load(X,s,'soul_shape'); L,PS=states(X,E,e,20.); AG=BORN.get(s) or BORN.setdefault(s,[b[1] for b in FW.births(s,e['i'],L,1.)])
    M,E,e=load(X,s,'soul_shape'); FP.env(e); rng=random.Random(17+part); O=[]; Tr=[]; X.ORG[0]=None
    for k in range(part,n,of):
        age=float(AG[int((k+rng.random())/n*len(AG))]); p=min(PS,key=lambda q:abs(q[0]-age))[1]; bind(X,s,p); org=xyz(X,M,p); now=20.+k*.0137; sd=k+1
        T=DR.prep(e,dict(u=.5,par=FP.par(e),scale=(1.,1.,1.),burst_index=-1,cam=10.,start=int(round(1000*(now-age))),frac=rng.random()),sd); m,g=DR.SP0(e,now,T,sd,rng.randrange(64)); P=DR.PS0(g)
        if not P or not fl(P.get(32,0))>0: continue
        life=fl(P[32]); _,t1=DR.TR0(e,now,T,sd,k%64,1/60,.001); t1=[q for _,q,_,_ in t1 if q and 0 in q]
        if not t1: continue
        x=xyz(X,M,t1[0])-org; O.append((age,life,*x))
        if (k//of)%max(1,n//nt)==0:
            _,tr=DR.TR0(e,now,T,sd,k%64,life/10,life+.001); S=[(t,xyz(X,M,q)-org-x,(100*qd['w'],100*qd['h'],qd['op'],*qd['rgb'][:3]) if qd else None) for t,q,qd,_ in tr if q and 0 in q]; dr=[z for z in S if z[2]]
            if len(dr)<2: continue
            u=np.linspace(0,1,M_)*life; ts=np.array([z[0] for z in S]); D=np.stack([np.interp(u,ts,[z[1][i] for z in S]) for i in range(3)],1); td=np.array([z[0] for z in dr]); C=np.stack([np.interp(u,td,[z[2][i] for z in dr]) for i in range(6)],1); C[-1,2]=0 if td[-1]<life*.999 else C[-1,2]; Tr.append((age,x,np.concatenate([D,C],1)))
    return L,O,Tr
def run(s,part,of,n,nt):
    sys.path[:0]=[R+'out']; sys.argv=['x']; import fx_arena as X; X.engine(); L,O,Tr=ways(X,s,part,of,n,nt); pickle.dump((s,L,None,None,X.np.array(O),Tr),open(R+'out/ways/shape_%s_%d.pkl'%(s,part),'wb')); print('done',len(O),len(Tr))
def write(who,s):
    import numpy as np; O=[]; Tr=[]
    for p in sorted(glob.glob(R+'out/ways/shape_%s_*.pkl'%s)): q=pickle.load(open(p,'rb')); O.append(q[4]); Tr+=q[5]
    O=np.concatenate(O); O=O[np.argsort(O[:,0])]; ta=np.array([t[0] for t in Tr]); tx=np.array([t[1] for t in Tr]); D=R+'out/next/%s/src/Content/Ds/Data/'%who; G=lambda v:'%.3g'%v if abs(v)>=1e-3 else '0'; H={}
    for f in ('fxg.txt','fxg_all.txt'):
        st=None; j=-1
        for l in open(D+f,encoding='utf8'):
            if l.startswith('C '): st=l.split()[1]; j=-1
            elif l.startswith('E '):
                j+=1
                if st in ('g:'+s,'g:%s__full'%s) and l.split()[1]=='gradient_circle_pfx' and j==6: H[st]=j
    print(s,len(O),'births',len(Tr),'ways; rows',H); assert H; W=[]
    for a,L,x,y,z in O:
        d=np.abs(ta-a)*60+np.linalg.norm(tx-(x,y,z),axis=1); V=Tr[int(d.argmin())][2].copy(); V[:,:3]+=(x,y,z); W.append('p %.4g %.4g %s'%(a,L,' '.join(G(v) for v in V.ravel())))
    X=open(D+'fxpath.txt',encoding='utf8',newline='').read().split('\n'); K=[]; skip=False
    for l in X:
        if l.startswith('P '): skip=l.split()[1].split('#')[0] in H
        if not skip: K.append(l)
    while K and not K[-1]: K.pop()
    for st,j in H.items(): K+=['P %s#%d gradient_circle_pfx . %d aged'%(st,j,M_)]+W
    open(D+'fxpath.txt','w',encoding='utf8',newline='').write('\n'.join(K)+'\n'); print('fxpath.txt written, %d records'%sum(1 for l in K if l.startswith('P ')))
if __name__=='__main__':
    if A[0]=='run': run(A[1],int(A[2]),int(A[3]),int(A[4]),int(A[5]))
    if A[0]=='write': [write(A[1],s) for s in A[2:]]
