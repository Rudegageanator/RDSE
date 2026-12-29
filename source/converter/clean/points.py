import numpy as np
N=39
def sets(seed=20261225):
    g=np.random.Generator(np.random.PCG64(seed)); T=[]; S=[]; at=0; H=np.sqrt(3)/2
    for k in range(N):
        q=1.25**k; n=max(k+1+(k>2),int(q+0.8*q**.5))
        n=max(n,T[-1][1]+1 if T else 1); d=0.84*np.sqrt(0.5/n); X=np.empty((0,2)); miss=0
        cell=lambda q,c: (q/c).astype(int); grid={}; c=d; P=[]
        while len(P)<n:
            u=g.random((256,2)); f=u.sum(1)>1; u[f]=1-u[f]; Q=np.stack([u[:,0]+u[:,1]/2,u[:,1]*H],1)
            for (b0,b1),(x,y) in zip(u,Q):
                i,j=int(x/c),int(y/c); r=int(np.ceil(d/c)); ok=True
                for a in range(i-r,i+r+1):
                    for b in range(j-r,j+r+1):
                        for (px,py) in grid.get((a,b),()):
                            if (px-x)**2+(py-y)**2<d*d: ok=False; break
                        if not ok: break
                    if not ok: break
                if ok:
                    grid.setdefault((i,j),[]).append((x,y)); P.append((b0,b1)); miss=0
                    if len(P)==n: break
                else:
                    miss+=1
                    if miss>400: d*=0.985; miss=0
        T.append((at,n)); at+=n; P=np.array(P); S.append(P[g.permutation(n)])
    return np.array(T,'<u4'),np.concatenate(S).astype('<f4')
if __name__=='__main__':
    import time; t=time.time(); T,S=sets(); print('%.1f s, %d points, sizes %s'%(time.time()-t,len(S),T[:,1].tolist()))
    Z=np.load('E:/DemonsSouls/source/nexus_ue/tools/veg_tables.npz')
    def look(T,S,k):
        a,n=T[k]; q=S[a:a+n].astype(float); X=q[:,0]+q[:,1]/2; Y=q[:,1]*np.sqrt(3)/2; d=np.sqrt((X[:,None]-X)**2+(Y[:,None]-Y)**2)+9*np.eye(n); m=d.min(1)*np.sqrt(n); e=np.minimum(np.minimum(q[:,0],q[:,1]),1-q.sum(1))
        return 'n %4d  spacing least %.3f middle %.3f most %.3f  near edge %.3f'%(n,m.min(),np.median(m),m.max(),(e<0.03).mean())
    for k in (8,16,20,25,30,35): print(k,'captured:',look(Z['tab'],Z['samp'],k),'\n   ours:    ',look(T,S,k))
