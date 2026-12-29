import sys, pickle, struct, time, math, glob, os
import fx2_run as RR
from fx2_sim import *
FL,MISS=pickle.load(open('_flags.pkl','rb')); PATH={}
for f in glob.glob(RR.P+'**/*.cprt',recursive=True): f=f.replace('\\','/'); PATH[f.split('/')[-1][:-5]]='./'+f[len(RR.P):-5]
def ems(s):
    p=PATH[s]
    if p not in RR.F: RR.F.insert(0,p)
    return RR.emitters(p[2:])
def nth(s,n):
    seen={}
    for x in ems(s):
        seen[x['name']]=seen.get(x['name'],0)+1
        if n==(x['name'] if seen[x['name']]==1 else '%s (%d)'%(x['name'],seen[x['name']])): return x
def one(k):
    import json
    s,n=k; w,t,o=FL[k]; t0=time.time(); out=[]; err=None
    try:
        e=nth(s,n); c2,r2=w[6],w[7]; cm=any(p.endswith('.cmsh') for p in e['paths'])
        def pre(m): m.f(10,0,w[2]); m.f(10,4,w[3]); m.f(10,8,1/w[2]); m.f(10,12,1/w[3]); m.f(10,16,c2); m.f(10,20,r2); m.f(10,24,1/c2 if c2 else 0); m.f(10,28,1/r2 if r2 else 0); m.f(10,64,0.0); m.f(10,68,1.0)
        for seed,idx in ((1,0),(1,1),(1,2),(1,3),(2,5),(3,9)):
            T={'u':.5,'start':9000,'pre':pre}; m,g=spawn(e,10.0,T,seed,idx); P=None
            for kk,x in g.items():
                if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and kk=='?2300'): P=dict(x)
            for kk in('?2400','?2700'):
                if kk in g and 28 in g[kk] and 32 in g[kk]: P=dict(g[kk])
            if P is None: err='no birth'; continue
            life=fl(P.get(32,0)); rows=[]
            def rec(g,a):
                q=g.get('?2300')
                if q is None: return
                f=lambda o:fl(q.get(o,0)); rows.append((round(a,4),)+tuple(round(f(o),5) for o in(88,92,96,100,64,68,72,76,112,28)))
            rec({k_:v for k_,v in g.items()},0.0)
            if not(0<life<100): out.append((seed,idx,life,rows)); continue
            for j in range(1,9):
                a=life*j/8.5; T2=dict(T); T2['dt']=1/60
                m,g=go(e,2,10.0+a,part=P,pre=lambda m:(mats(T2)(m),pre(m),meshbind(m) if cm else None)); rec(g,a)
            out.append((seed,idx,round(life,3),rows))
    except Exception as x: err=repr(x)[:160]
    return k,dict(w=w,t=t,L=out,err=err,sec=time.time()-t0)
if __name__=='__main__':
    if sys.argv[1]!='all':
        k,d=one((sys.argv[1],sys.argv[2])); print(k,d['t'],'%x'%d['w'][14],d['w'][2:10],d['err'],'%.1f s'%d['sec'])
        for sd,i,life,r in d['L']:
            print('seed',sd,'idx',i,'life',life)
            for x in r: print('   ',x)
    else:
        from multiprocessing import Pool
        K=[k for k,v in FL.items() if (v[0][14]>>14)&3]; R={}
        with Pool(int(os.environ.get('NP','4'))) as p:
            for i,(k,d) in enumerate(p.imap_unordered(one,K)): R[k]=d; print(i,len(K),k,d['err'],'%.1f'%d['sec'],flush=True)
        pickle.dump(R,open('_two.pkl','wb'))
