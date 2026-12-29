import numpy as np,sys
def rule(d,R,cap=1.): return (1-(d/R)**4)**2/np.maximum(cap,d*d)
def places(R): return np.unique(np.concatenate([np.geomspace(min(.12*R,.25),.97*R,90),np.linspace(.05*R,.97*R,40)]))
def shape(d,R,P): r=np.exp(P[0])*R; e=np.exp(P[1]); return np.clip(1-(d[:,None]/r)**2,0,1)**e
def nn(A,t):
    n=A.shape[1]; S=list(range(n))
    while True:
        x=np.linalg.lstsq(A[:,S],t,rcond=None)[0]
        if (x>=0).all() or len(S)==1: break
        S.pop(int(np.argmin(x)))
    o=np.zeros(n); o[S]=np.maximum(x,0); return o
def weights(d,R,g): 
    s=np.log(d); dl=np.gradient(s); w=np.sqrt(dl/dl.sum()); f=d/R; return w/(g+.0*g)*np.where(f>.8,np.clip((g/rule(np.array([.8*R]),R)[0]),0,1),1.)
def cost(P,d,R,g,w,gf,wf,lam=.2):
    S=shape(d,R,P); A=S*w[:,None]; x=nn(A,g*w); y=nn(S*x*wf[:,None],gf*wf) if lam else np.zeros(P.shape[1]); return ((A@x-g*w)**2).sum()+lam*((S@(x*y)*wf-gf*wf)**2).sum(),x
def fit(R,K,tries=6,seed=1,its=1600,emax=12.):
    d=places(R); g=rule(d,R); w=weights(d,R,g); gf=rule(d,R,16.); wf=weights(d,R,gf); rng=np.random.default_rng(seed); top=(9,None,None)
    for t in range(tries):
        z=np.geomspace(1.2,max(R,1.3),K+1)[1:] if K>1 else np.array([R]); P=np.stack([np.log(np.clip(z/R*(1.6 if K>1 else 1.),.012,1.)),np.log(np.exp(rng.normal(size=K)*.4*(t>0))*np.where(np.arange(K)==K-1,2.,4.))]); b,x=cost(P,d,R,g,w,gf,wf); s=.5
        for it in range(its):
            Q=P+rng.normal(size=P.shape)*s*np.array([[.5],[1.]])*(rng.random(P.shape)<.6); Q[0]=np.clip(Q[0],np.log(.01),0.); Q[1]=np.clip(Q[1],np.log(.45),np.log(emax)); c,y=cost(Q,d,R,g,w,gf,wf)
            if c<b: b,P,x=c,Q,y; s=min(.6,s*1.25)
            else: s=max(.004,s*.985)
        if b<top[0]: top=(b,P,x)
    b,P,x=top; o=np.argsort(-np.exp(P[0])/np.sqrt(np.exp(P[1]))); P=P[:,o]; x=x[o]; y=x>0; P,x=P[:,y],x[y]
    q=(shape(d,R,P)@x)/g; m=d<=.85*R; return [(float(np.exp(a)),float(np.exp(e)),float(k)) for (a,e),k in zip(P.T,x)],float(np.abs(q[m]-1).max()),float(np.sqrt(((q[m]-1)**2).mean()))
def lines(R,f,n=400):
    b=np.unique(np.concatenate([np.geomspace(.05*R,.85*R,30),np.linspace(.02*R,.85*R,30)])); o=[]
    for x in b: s=np.linspace(0,np.sqrt(R*R-x*x),n); y=f(np.sqrt(x*x+s*s)).reshape(n,-1); o.append(((y[1:]+y[:-1])/2*np.diff(s)[:,None]).sum(0)*2)
    return b,np.array(o)
def fog(R,parts):
    b,g=lines(R,lambda d:rule(d,R,16.)); g=g[:,0]; A=lines(R,lambda d:np.stack([k*np.clip(1-(d/(a*R))**2,0,1)**e for a,e,k in parts],1))[1]; w=np.sqrt(b)/np.sqrt(b.sum())/g; w=w*np.where(b>.6*R,np.clip(g/np.interp(.6*R,b,g),0,1),1)
    f=nn(A*w[:,None],g*w); q=(A@f)/g; m=b<=.7*R; return f,float(np.abs(q[m]-1).max())
if __name__=='__main__':
    for R in [float(x) for x in sys.argv[1:]] or (1,1.5,2,3,5,8,10,15,20,30,50,115):
        for K in (1,2,3,4):
            if (R<=1.05 and K>1) or (R>12 and K<2): continue
            p,mx,rm=fit(R,K,3); f,fm=fog(R,p); print('reach %5.1f, %d parts: worst %.2f mean %.3f, fog worst %.2f'%(R,K,mx,rm,fm),' '.join('(%.2f %.3g %.3g f %.3g)'%(a,e,k,x) for (a,e,k),x in zip(p,f)),flush=True)
