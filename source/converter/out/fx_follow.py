from fx2_game import *
from multiprocessing import Pool
J=json.load(open(OUTF))
def mv(T,v):
    T2=dict(T); 
    for b,s in((0,1),(96,1),(48,-1),(144,-1)): T2[b]=tuple(s*q for q in v)
    return T2
def one(a):
    f,i,nm=a; e=emitters(f)[i]; static(e); P=par(e); env(e); o=J['effects'][f]['emitters'].get(nm) or {}
    tb=table(e)
    for k,v in TESTV.items():
        if k in tb and not any(tb[k][2]):
            for j in range(3): P[tb[k][0]+4*j]=u(float(v[j]))
    R=[]
    for age in (.02,.1,.3,.8,2.,15.):
        for seed in (1,17,33):
            T={'u':.5,'start':int(1000*(20-age)),'par':P,'scale':(1.,1.,1.),'burst_index':-1,'cam':4.,'frac':.3}
            try:
                m,g=spawn(e,20.,T,seed=seed,idx=0); P0=pstate(g)
                if not P0: continue
                L=fl(P0[32]); L=L if 0<L<1e4 else 10.; dt=min(L/6,.2); E=[]
                for mo in (0,1):
                    T2=dict(T); T2['mats']=(lambda n,T=T,mo=mo,dt=dt: (lambda m,T=T,n=n: mats(mv(T,(5.*mo,0,0)))(m) or (mats(dict(mv(T,(5.*mo,0,0)),dt=dt))(m))))
                    _,tr=track(e,20.,T2,seed=seed,idx=0,dt=dt,maxs=dt*3.5); q=[y for y in tr[1:4]]; E.append([(y[2] or {}).get('p') or ([y[3][3],y[3][7],y[3][11]] if y[3] else None) for y in q])
                d=[E[1][k][0]-E[0][k][0] for k in range(min(len(E[0]),len(E[1]))) if E[0][k] and E[1][k]]
                if d: R.append(d[-1]/5)
            except Exception as x: err=repr(x)[:80]; continue
            if len(R)>=2: return f,nm,[round(q,2) for q in R]
    return f,nm,[round(q,2) for q in R]
if __name__=='__main__':
    W=[]
    for f,x in J['effects'].items():
        c={}
        for i,e in enumerate(emitters(f)):
            n=e['name']; c[n]=c.get(n,0)+1; nm=n if c[n]==1 else '%s (%d)'%(n,c[n])
            if nm in x['emitters']: W.append((f,i,nm))
    print(len(W)); F={}
    with Pool(12) as p:
        for f,nm,r in p.imap_unordered(one,W,4): F.setdefault(f,{})[nm]=r
    json.dump(F,open(OUT+'follow.json','w'),indent=0)
    import collections; H=collections.Counter(); 
    for f,x in F.items():
        for n,r in x.items(): H['none' if not r else 'follows' if min(r)>.9 else 'stays' if max(map(abs,r))<.1 else 'other']+=1
    print(H)
    for f in ('soul_arrow_projectile_01_8x8','loot_core_blue_v5','creature_fx_general_soldier_fire_bottle_00601','player_bloodstain_self_experience_place_reclaim_000092'): print(f[:30],F.get(f))
