import sys,pickle,time,os,math,numpy as np
import _axes as A1
from _axes import *
SM=[(1+i//2,(i*37)%64) for i in range(24)]
RY=[[0.,0.,1.],[0.,1.,0.],[-1.,0.,0.]]
def one(k,sm=SM):
    s,n=k; w,t,o=TT.FL[k]; t0=time.time(); out=[]; err=None
    try:
        e=TT.nth(s,n); c2,r2=w[6],w[7]; cm=any(p.endswith('.cmsh') for p in e['paths'])
        def pre(m): m.f(10,0,w[2]); m.f(10,4,w[3]); m.f(10,8,1/w[2] if w[2] else 1); m.f(10,12,1/w[3] if w[3] else 1); m.f(10,16,c2); m.f(10,20,r2); m.f(10,24,1/c2 if c2 else 0); m.f(10,28,1/r2 if r2 else 0); m.f(10,64,0.0); m.f(10,68,1.0)
        def q(g):
            x=g.get('?2300')
            if x is None: return None
            return tuple(round(fl(x.get(o,0)),5) for o in(0,4,8,32,36,40,48,52,56,28,64,68))
        PP=pars(e)
        for j,(seed,idx) in enumerate(sm):
            r={}; life=None
            for tag,C,ages,Rm in(('A',CA,(.02,.35,.7),None),('B',CB,(.35,),None))+((('T',CA,(.35,),RY),) if j<8 else ()):
                T={'u':.5,'start':9000,'pre':pre,'cam':DIST,'CR':C,'par':PP}
                if Rm: T['R']=Rm
                m,g=spawn(e,10.0,T,seed,idx); P=None
                for kk,x in g.items():
                    if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and kk=='?2300'): P=dict(x)
                for kk in('?2400','?2700'):
                    if kk in g and 28 in g[kk] and 32 in g[kk]: P=dict(g[kk])
                if P is None: err='no birth'; break
                life=fl(P.get(32,0))
                if not(0<life<200): life=5.0
                for a in ages:
                    T2=dict(T); T2['dt']=1/60; m,g=go(e,2,10.0+a*life,part=P,pre=lambda m:(mats(T2)(m),pre(m),meshbind(m) if cm else None)); r[tag,a]=q(g)
            if r: r['life']=life; r['id']=(seed,idx); out.append(r)
    except Exception as x: err=repr(x)[:160]
    return k,dict(P=out,err=err,sec=time.time()-t0)
if __name__=='__main__':
    if len(sys.argv)>2:
        k,d=one((sys.argv[1],sys.argv[2])); print(k,d['err'],'%.2f s'%d['sec'])
        for r in d['P'][:8]:
            print(r['id'],r['life']); [print('    ',a,x) for a,x in r.items() if isinstance(a,tuple)]
    else:
        from multiprocessing import Pool
        K=sorted({o[3] for o in pickle.load(open('_axes_bad.pkl','rb'))}|{k for k in pickle.load(open('_axes.pkl','rb')) if k[0]=='wing'}); R={}; t0=time.time()
        with Pool(int(os.environ.get('NP','5'))) as p:
            for i,(k,d) in enumerate(p.imap_unordered(one,K,chunksize=2)):
                R[k]=d
                if i%100==0: print(i,len(K),'%.0f s'%(time.time()-t0),flush=True)
        pickle.dump(R,open('_axes2.pkl','wb')); print('done',len(R),'%.0f s'%(time.time()-t0),'errors',sum(1 for d in R.values() if d['err']),flush=True)
