import os,struct,re
import numpy as np
F=np.float32; bits=lambda h: np.array([h],'<u4').view('<f4')[0]
K1,K,PI=bits(0x3c01f265),bits(0x3f603f85),bits(0x40490fdb)
def fract(x): x=np.asarray(x,F); return np.minimum(x-np.floor(x),F(0.99999994))
def mad(a,b,c): return (np.asarray(a,F).astype(np.float64)*np.asarray(b,F).astype(np.float64)+np.asarray(c,F).astype(np.float64)).astype(F)
if os.environ.get('VEG_CAPTURED'): _T=np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)),'veg_tables.npz')); TAB,SAMP=_T['tab'],_T['samp']
else:
    import sys; sys.path[1:1]=[os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','clean')]
    import points; TAB,SAMP=points.sets()
def count(area,r2pi):
    k=F(-4.4814205)*(np.log2(F(2)*F(r2pi)/np.asarray(area,F)).astype(F)*F(0.6931472)); return np.clip(k,0,38).astype(np.int64)
def paint(C,L):
    p=C[:,L['ch']].astype(F)/F(255); sat=lambda x: np.clip(x,0,1); w=sat((p-F(L['lo']))/F(max(L['hi']-L['lo'],1e-9)))
    if L['two']: w=w*sat((p-F(L['lo2']))/F(max(L['hi2']-L['lo2'],1e-9)))
    return w.astype(F)
def spawn(P,idx,W,M,dens,r,seed=0):
    M=np.asarray(M,F); P=np.asarray(P,F); Q=P@M[:,:3].T.astype(F)+M[:,3]; i0,i1,i2=(idx[:,k].astype(np.int64) for k in range(3))
    A,B,C=Q[i0],Q[i1],Q[i2]; ar=np.sqrt((np.cross(B-A,C-A)**2).sum(1)).astype(F)*F(.5); w=np.stack([W[i0],W[i1],W[i2]],1).astype(F); mx=w.max(1); D=F(dens)*mx
    t=np.where(D*ar>0)[0]
    if not len(t): return None
    i0,i1,i2,ar,w,mx,D=i0[t],i1[t],i2[t],ar[t],w[t],mx[t],D[t]
    k=count(ar,F(np.pi)*F(r)*F(r)); cnt=TAB[k,1].astype(np.int64)
    x=F(3)+mad(fract(K1*i0.astype(F)),PI,fract(F(0.001)*i1.astype(F))); r1=fract(K*(x*x)); y=F(3)+(r1+x); r2=fract(K*(y*y))
    N=np.minimum(mad(D,cnt.astype(F),r2).astype(np.int64),np.minimum(4096,cnt)); wb=np.floor(F(255)*(F(1)/mx)[:,None]*w).astype(F); g=np.repeat(np.arange(len(t)),N)
    if not len(g): return None
    st=np.concatenate([[0],np.cumsum(N)[:-1]]); i=np.arange(len(g))-st[g]; s=SAMP[TAB[k[g],0]+(i0[g]+i)%cnt[g]]; b0,b1=s[:,0],s[:,1]; b2=F(1)-(b0+b1)
    p0,p1,p2=P[i0[g]],P[i1[g]],P[i2[g]]; S=p0+p1+p2; z=fract(mad(S[:,2],F(.7),mad(S[:,1],F(.3),F(.1)*S[:,0])))
    x=F(3)+mad(fract(K1*(seed+i).astype(F)),PI,z); R=[]; b=x; q=x
    for n in range(7): h=fract(K*(q*q)); R.append(h); b=F(3)+b; q=h+b
    keep=R[1]<F(0.003921569)*(wb[g,2]*b2+(wb[g,1]*b1+wb[g,0]*b0)); g,i,b0,b1,b2,p0,p1,p2=[a[keep] for a in (g,i,b0,b1,b2,p0,p1,p2)]; R=[a[keep] for a in R]
    if not len(g): return None
    L=b0[:,None]*p0+b1[:,None]*p1+b2[:,None]*p2; pos=L@M[:,:3].T+M[:,3]; e1,e2=p1-p0,p2-p0; unit=lambda v: v/np.maximum(np.linalg.norm(v,axis=1),1e-20)[:,None]; n=unit(unit(np.cross(e1,e2))@M[:,:3].T)
    return dict(tri=t[g],i=i,pos=pos,n=n,E=(p1+p2)@M[:,:3].T,R=R,f=(i.astype(F)+F(.5))/N[g].astype(F),area=float((ar*mx).sum()))
def fade(f,d,dn):
    D0=[0,d[0],d[1],d[2]]; D1=[d[0],d[1],d[2],2*d[2]]; A=[1,dn[0],dn[1],dn[2]]; B=[dn[0],dn[1],dn[2],0]; m=[((a>=f)&(b<f)).astype(F) for a,b in zip(A,B)]
    t=sum(k*(f-F(a))*F(1/(b-a) if b!=a else 0) for k,a,b in zip(m,A,B)); return sum(k*(t*F(q-p)+F(p)) for k,p,q in zip(m,D0,D1)).astype(F)
def slots(freq):
    left,fr,o=256,int(sum(freq)),np.zeros(256,int); at=0
    for k,f in enumerate(freq):
        n=int(np.ceil(F(int(f)*left)/F(fr))) if fr else 0; o[at:at+n]=k; at+=n; left-=n; fr-=int(f)
    return o
def quat(X,U,Z):
    e=lambda v:np.sqrt(np.maximum(0,v))*.5
    return np.stack([np.copysign(e(1+X[:,0]-U[:,1]-Z[:,2]),U[:,2]-Z[:,1]),np.copysign(e(1-X[:,0]+U[:,1]-Z[:,2]),Z[:,0]-X[:,2]),np.copysign(e(1-X[:,0]-U[:,1]+Z[:,2]),X[:,1]-U[:,0]),e(1+X[:,0]+U[:,1]+Z[:,2])],1)
def mul(a,b):
    x0,y0,z0,w0=a.T; x1,y1,z1,w1=b.T; return np.stack([w0*x1+x0*w1+y0*z1-z0*y1,w0*y1+y0*w1+z0*x1-x0*z1,w0*z1+z0*w1+x0*y1-y0*x1,w0*w1-x0*x1-y0*y1-z0*z1],1)
def turn(o,align,tilt):
    n=o['n']; sg=np.where(n[:,1]>0,1.,np.where(n[:,1]<0,-1.,0.)); U=n*align[:,None]; U[:,1]=sg+(n[:,1]-sg)*align; U=U/np.maximum(np.linalg.norm(U,axis=1),1e-20)[:,None]
    Z=np.cross(o['E'],U); Z/=np.maximum(np.linalg.norm(Z,axis=1),1e-20)[:,None]; X=np.cross(U,Z); q=quat(X,U,Z); R=o['R']
    h=np.pi*R[4]; t=-(2*R[5]-1)*tilt/2; s1,c1,s2,c2=np.sin(h),np.cos(h),np.sin(t),np.cos(t); return mul(q,np.stack([s2*c1,c2*s1,s1*s2,c1*c2],1))
def rows(q):
    x,y,z,w=q.T; return np.stack([1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)],1).reshape(-1,3,3)
