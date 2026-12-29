import sys,pickle,time,os,math,numpy as np
import fx2_two as TT
from fx2_sim import *
from fx2_par import table, par
TESTV={'hitnormal':[0,1,0],'hitvel':[0.,-1.,0.],'wind_is_on':[1.]}
fu=lambda x: struct.unpack('<I',struct.pack('<f',float(x)))[0]
import struct
def pars(e):
    P=dict(par(e))
    try:
        for n,(o,sz,d) in table(e).items():
            v=TESTV.get(n.lower())
            if v and not any(d):
                for j,x in enumerate(v[:sz//4]): P[o+4*j]=fu(x)
    except Exception: pass
    return P
def cam(yaw,pitch):
    y,p=math.radians(yaw),math.radians(pitch); b=np.array([math.sin(y)*math.cos(p),math.sin(p),math.cos(y)*math.cos(p)]); r=np.cross([0,1,0],b); r/=np.linalg.norm(r); u=np.cross(b,r); return [r.tolist(),u.tolist(),b.tolist()]
CA,CB=cam(0,0),cam(70,35); DIST=8.0
SEEDS=((1,0),(1,1),(2,5),(3,9),(4,14))
def one(k):
    s,n=k; w,t,o=TT.FL[k]; t0=time.time(); out=[]; err=None
    try:
        e=TT.nth(s,n); c2,r2=w[6],w[7]; cm=any(p.endswith('.cmsh') for p in e['paths'])
        def pre(m): m.f(10,0,w[2]); m.f(10,4,w[3]); m.f(10,8,1/w[2] if w[2] else 1); m.f(10,12,1/w[3] if w[3] else 1); m.f(10,16,c2); m.f(10,20,r2); m.f(10,24,1/c2 if c2 else 0); m.f(10,28,1/r2 if r2 else 0); m.f(10,64,0.0); m.f(10,68,1.0)
        def q(g):
            x=g.get('?2300')
            if x is None: return None
            f=lambda o:round(fl(x.get(o,0)),5); return tuple(f(o) for o in(0,4,8,32,36,40,48,52,56,28,64,68))
        PP=pars(e)
        for seed,idx in SEEDS:
            row=[]; life=None
            for C,ages in((CA,(.35,.36,.7)),(CB,(.35,))):
                T={'u':.5,'start':9000,'pre':pre,'cam':DIST,'CR':C,'par':PP}; m,g=spawn(e,10.0,T,seed,idx); P=None
                for kk,x in g.items():
                    if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and kk=='?2300'): P=dict(x)
                for kk in('?2400','?2700'):
                    if kk in g and 28 in g[kk] and 32 in g[kk]: P=dict(g[kk])
                if P is None: err='no birth'; break
                life=fl(P.get(32,0))
                if not(0<life<200): life=5.0
                for a in ages:
                    T2=dict(T); T2['dt']=1/60; m,g=go(e,2,10.0+a*life,part=P,pre=lambda m:(mats(T2)(m),pre(m),meshbind(m) if cm else None)); row.append(q(g))
            if len(row)==4: out.append((seed,idx,round(life,3),row[0],row[1],row[3],row[2]))
    except Exception as x: err=repr(x)[:160]
    return k,dict(P=out,err=err,sec=time.time()-t0)
if __name__=='__main__':
    if len(sys.argv)>2:
        k,d=one((sys.argv[1],sys.argv[2])); print(k,d['err'],'%.2f s'%d['sec'])
        for r in d['P']: print(r[:3]); [print('    ',x) for x in r[3:]]
    else:
        from multiprocessing import Pool
        K=sorted({r['layer'] for r in pickle.load(open('_rowlayer.pkl','rb')) if r['layer']}); R={}; t0=time.time()
        with Pool(int(os.environ.get('NP','5'))) as p:
            for i,(k,d) in enumerate(p.imap_unordered(one,K,chunksize=4)):
                R[k]=d
                if i%200==0: print(i,len(K),'%.0f s'%(time.time()-t0),flush=True)
        pickle.dump(R,open('_axes.pkl','wb')); print('done',len(R),'%.0f s'%(time.time()-t0),'errors',sum(1 for d in R.values() if d['err']),flush=True)
