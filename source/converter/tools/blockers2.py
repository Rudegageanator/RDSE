import sys,json,re
a_=sys.argv[1:]; sys.argv=['x']; src=open('E:/DemonsSouls/source/nexus_ue/tools/blockers.py',encoding='utf8').read(); src=src[:src.index('rows=[]')]; exec(src); w=a_[0]
b=open(R+'NexusUE/Content/Ds/Data/nav_%s.bin'%w,'rb').read(); nv,nt=struct.unpack_from('<ii',b); V=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3).astype(float)/100; T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6)[:,:3]
G=[]; own=[]; part=[]
for k,p in enumerate(W[w]):
    for i in json.load(open(R+F[p]+'/collision.json',encoding='utf8'))['inst']:
        if not placed(i,p) or re.match(r'h\d{4}',i['n']): continue
        g=shape(p,i['m'])
        if g is None: continue
        t=np.array(i['t'],float); q=((g*np.array(i['s'],float))@t[:9].reshape(3,3)+t[9:12])[:,:,[0,2,1]]; G.append(q); own.append((k,i)); part.append(np.full(len(q),len(own)-1))
I=own; G=np.concatenate(G); O=np.concatenate(part); K=np.array([k for k,i in I])[O]; lo,hi=G.min(1),G.max(1)
E1=G[:,1]-G[:,0]; E2=G[:,2]-G[:,0]; Nn=np.cross(E1,E2); L=np.linalg.norm(Nn,axis=1); nz=abs(Nn[:,2])/np.maximum(L,1e-12); D2=E1[:,0]*E2[:,1]-E1[:,1]*E2[:,0]
CS=2.0; cell={}
for t in range(len(G)):
    for x in range(int(lo[t,0]//CS),int(hi[t,0]//CS)+1):
        if hi[t,0]-lo[t,0]>400: break
        for y in range(int(lo[t,1]//CS),int(hi[t,1]//CS)+1): cell.setdefault((x,y),[]).append(t)
cell={k:np.array(v) for k,v in cell.items()}
def near(x,y,r=.5):
    s={(int((x+a)//CS),int((y+b)//CS)) for a in (-r,r) for b in (-r,r)}; L=[cell[c] for c in s if c in cell]; return np.unique(np.concatenate(L)) if L else np.zeros(0,int)
def heights(ix,x,y):
    d=D2[ix]; ok=abs(d)>1e-9; dd=np.where(ok,d,1); px=x-G[ix,0,0]; py=y-G[ix,0,1]; u=(px*E2[ix,1]-py*E2[ix,0])/dd; v=(E1[ix,0]*py-E1[ix,1]*px)/dd; k=ok&(u>=-1e-6)&(v>=-1e-6)&(u+v<=1+1e-6); return (G[ix,0,2]+u*E1[ix,2]+v*E2[ix,2])[k],ix[k]
A8=[(np.cos(q)*.45,np.sin(q)*.45,0.) for q in np.arange(8)*np.pi/4]; DIR=np.array([(x,y,z) for x,y,z in A8]*3+[(0.,0.,1.2)]); HH=np.array([.5]*8+[.9]*8+[1.4]*8+[.4])
def rays(ix,x,y,z):
    S=np.stack([np.full(25,x),np.full(25,y),z+HH],1); e1,e2=E1[ix],E2[ix]; p=np.cross(DIR[:,None],e2[None]); det=(p*e1[None]).sum(2); ok=abs(det)>1e-10; d=np.where(ok,det,1); s0=S[:,None]-G[ix,0][None]; u=(s0*p).sum(2)/d; r=np.cross(s0,e1[None]); v=(DIR[:,None]*r).sum(2)/d; t=(r*e2[None]).sum(2)/d; return ok&(u>=0)&(v>=0)&(u+v<=1)&(t>=0)&(t<=1)
res={}; cnt=0
for q,Q in enumerate(W[w]):
    a,e=END[Q]
    for n in range(a,e):
        A,B,C_=V[T[n]]; l2,h2=np.minimum(np.minimum(A,B),C_),np.maximum(np.maximum(A,B),C_)
        ix=[cell[c] for c in ((x,y) for x in range(int((l2[0]-.5)//CS),int((h2[0]+.5)//CS)+1) for y in range(int((l2[1]-.5)//CS),int((h2[1]+.5)//CS)+1)) if c in cell]
        if not ix: continue
        ix=np.unique(np.concatenate(ix)); f=ix[(K[ix]!=q)&(lo[ix,2]<h2[2]+2.6)&(hi[ix,2]>l2[2]-.4)]
        if not len(f): continue
        d=(B[1]-C_[1])*(A[0]-C_[0])+(C_[0]-B[0])*(A[1]-C_[1])
        if abs(d)<1e-6: continue
        P=[(x,y) for x in np.arange(np.floor(l2[0]/.4)*.4,h2[0]+.01,.4) for y in np.arange(np.floor(l2[1]/.4)*.4,h2[1]+.01,.4)]+[tuple(((A+B+C_)/3)[:2])]
        for x,y in P:
            u=((B[1]-C_[1])*(x-C_[0])+(C_[0]-B[0])*(y-C_[1]))/d; v=((C_[1]-A[1])*(x-C_[0])+(A[0]-C_[0])*(y-C_[1]))/d
            if u<0 or v<0 or u+v>1: continue
            m=u*A[2]+v*B[2]+(1-u-v)*C_[2]; c=near(x,y); c=c[(lo[c,2]<m+3)&(hi[c,2]>m-1.2)]
            if not (K[c]!=q).any(): continue
            z,k=heights(c,x,y); s=(z>m-1)&(z<m+1)&(nz[k]>.6)&(K[k]==q)
            if not s.any(): continue
            z0=z[s].max(); s=(z>=z0)&(z<z0+.4)&(nz[k]>.6); z0=z[s].max(); cnt+=1
            M=rays(c,x,y,z0); mine=(M&(K[c]==q)).any(1); M=M&(K[c]!=q)&~mine[:,None]
            if not M.any(): continue
            for t in set(O[c[M.any(0)]].tolist()): h=res.setdefault(Q,{}).setdefault(t,[0,[]]); h[0]+=1; h[1].append([round(x*100),round(y*100),round(z0*100)])
out={}
print('==',w,'%d places looked at'%cnt)
for Q in res:
    for t,(n,wh) in sorted(res[Q].items(),key=lambda z:-z[1][0]):
        p=W[w][I[t][0]]; i=I[t][1]; at=[round(i['t'][9]*100,2),round(i['t'][11]*100,2),round(i['t'][10]*100,2)]; out.setdefault(Q,{}).setdefault(p,[]).append(dict(n=i['n'],m=i['m'],r=i['r'],at=at,hits=n,where=wh[:400]))
        print('   in %-11s stands %-11s %-34s %-44s %5d places e.g. %s'%(Q,p,i['r'],i['m'][:44],n,wh[len(wh)//2]))
json.dump(out,open(R+'out/block2_%s.json'%w,'w'))
