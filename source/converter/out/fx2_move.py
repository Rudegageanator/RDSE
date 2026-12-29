from fx2_trace import *
from fx2_rates import *
import fx2_rates as RT_
G8=1.0
def mcont(e,age=1.0,v=0.0,cam=3.,par_=None,amount=1.0,h=1e-4,pos=True,first=False):
    T=env(e,None); T['par']=dict(par_ or par(e)); T['u']=.5; start=10.0; L=[]
    def step(iv,dt,now,flag,x):
        T[0]=T[96]=(x,0,0); T[48]=T[144]=(-x,0,0)
        def pre(m):
            mats(T)(m); m.f(4,4,dt); m.u(6,196,10000); m.u(5,196,10000); m.f(4,7644,cam); m.u(5,208,flag); m.f(4,8116,amount); m.f(4,8,1.0/dt); m.f(3,8,G8)
            for r_ in range(3): m.f(5,r_*20,1.)
            for q,(y) in enumerate((12,28,44)): m.f(5,y,(x,0,0)[q])
            m.f(5,212,.5); 
            for q,y in enumerate(iv): m.u(7,4*q,y); m.u(0x19,4*q,y)
            m.u(6,0,0)
        m,g=go(e,0,now,pre=pre); L[:]=sorted({k[1] for k in m.log if k[0]=='FRM' and k[1]>8000}); w=g.get('?1900',{}); return [w.get(4*i,iv[i]) for i in range(4)]
    a=step([0,0,u(1.0),0],1e-6,start+.001,1,0.); burst=fl(a[1]); b=step(a,h,start+age,0,v*h)
    if first: return fl(b[1])
    c=step(b,h,start+age,0,2*v*h)
    d=(fl(c[0])-fl(b[0])+.5)%1-.5; return burst,(0. if abs(d)<1e-7 else d/h),list(L),[fl(x) for x in c]
ALL={}
def born(e,age):
    ALL[0]=1; return mcont(e,age,h=1e-6,first=True)
def births(e):
    G=[.0015,.02,.05,.1,.2,.3,.5,.75,1.,1.5,2.,3.,5.,9.]; V=[born(e,t) for t in G]; O=[[0.0,V[0]]] if V[0] else []; n=[0]
    def split(a,va,b,vb):
        if abs(vb-va)<.5: return
        if b-a<.003: O.append([r((a+b)/2,3),vb-va]); return
        n[0]+=1
        if n[0]>90: return
        m=(a+b)/2; vm=born(e,m); split(a,va,m,vm); split(m,vm,b,vb)
    for a,va,b,vb in zip(G,V,G[1:],V[1:]): split(a,va,b,vb)
    if n[0]>90 or len(O)>14: return dict(total_by_age=[[t,v] for t,v in zip([0.0]+G[1:],V)])
    return O
def rate(e,age,v=0.):
    a=mcont(e,age,v=v,h=1e-4)[1]; b=mcont(e,age,v=v,h=1e-5)[1]
    if abs(b)>1000:
        c=mcont(e,age,v=v,h=2e-6)[1]
        if abs(c-b)>.03*abs(b): return float('%.3g'%c)
    return b if abs(a-b)>max(1.,.02*abs(b)) else a
if __name__=='__main__':
    J=json.load(open('fx2_game_sim.json')); Z=[(f,i,n) for f in J for i,(n,o) in enumerate(J[f]['emitters'].items()) if not o.get('rate_per_s') and not o.get('rate_per_s_by_effect_age') and not o.get('burst')]
    for f,i,n in Z:
        e=emitters(f)[i]
        try: A=mcont(e,.05); A2=mcont(e,.5); B_=mcont(e,.5,v=5.); print(f[:36],'|',n[:28],'burst',r(A[0]),'rate .05s',r(A[1]),'.5s',r(A2[1]),'| at 5 m/s',r(B_[1]),B_[2],[r(x,3) for x in B_[3]])
        except Exception as x: print(f,n,repr(x)[:90])
