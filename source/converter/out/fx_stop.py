from fx2_game import *
import fx2_sim as SS
from multiprocessing import Pool
J=json.load(open(OUTF)); DS=(.02,.05,.1,.2,.3,.5,.75,1,1.5,2,3,5)
def one(a):
    f,i,nm=a; e=emitters(f)[i]; static(e); P_=par(e); env(e); tb=table(e)
    if any(p.endswith('.cmsh') for p in e['paths']): return f,nm,None
    for k,v in TESTV.items():
        if k in tb and not any(tb[k][2]):
            for j in range(3): P_[tb[k][0]+4*j]=u(float(v[j]))
    for cam in (6.,2.,20.):
        for age in (1.,.1,.3,15.):
            try:
                T={'u':.5,'start':int(1000*(20-age)),'par':P_,'cam':cam,'burst_index':-1,'scale':(1.,1.,1.),'frac':.3}; m,g=spawn(e,20.,T,seed=1,idx=0); P0=pstate(g)
                if not P0: continue
                L=fl(P0[32]); L=L if 0<L<1e4 else 10.; P,o=track(e,20.,T,seed=1,idx=0,dt=L/30,maxs=L*.4)
                if not o: continue
                n2=20+o[-1][0]+1/60; R=[]; q0=None
                for d in (None,)+DS:
                    def pre(m,d=d):
                        mats(dict(T,dt=1/60))(m)
                        if d is not None: m.u(6,200,max(1,int(round((n2-d)*1000))))
                    m,g=go(e,2,n2,part=dict(P),pre=pre); q=SS.quad({a:b for a,b in g.items() if a!='?2700'}); al=any(x for kk,x in g.items() if kk in('?2700','?2400') and (32 in x and 28 in x or 0 in x))
                    if d is None: q0=q; a0=al; 
                    else: R.append((d,al,(q['op']/q0['op'] if q else 0.) if q0 and q0['op']>0 else None))
                if not a0: continue
                if R[0][2] is None:
                    z=[d for d,al,_ in R if not al]; return f,nm,(0 if z and z[0]==DS[0] else z[0] if z else -1)
                if not R[0][1] or R[0][2]<.02: return f,nm,0
                z=[(d,v) for d,al,v in R if .05<v<.93]; 
                if z: return f,nm,round(sum(d/(1-v) for d,v in z)/len(z),3)
                w=[d for d,al,v in R if not al or v<.05]; return f,nm,(w[0] if w else -1)
            except Exception as x: continue
    return f,nm,None
if __name__=='__main__':
    W=[]
    for f,x in J['effects'].items():
        c={}
        for i,e in enumerate(emitters(f)):
            n=e['name']; c[n]=c.get(n,0)+1; nm=n if c[n]==1 else '%s (%d)'%(n,c[n])
            if nm in x['emitters']: W.append((f,i,nm))
    F=json.load(open(OUT+'follow.json'))
    with Pool(12) as p:
        for f,nm,r in p.imap_unordered(one,W,4):
            q=F[f].get(nm); q=q if isinstance(q,list) else (q or {}).get('moves',[]); F[f][nm]=dict(moves=q,fade=r)
    for f,x in F.items():
        k=[min(v['moves'])>.5 for v in x.values() if v['moves']]
        for n,v in x.items(): v['follow']=(min(v['moves'])>.5) if v['moves'] else (f in('turpentine_size1','turpentine_size2','turpentine_size3','turpentine_size4','turpentine_size5','creature_fx_general_soldier_fire_bottle_00601') and any(k))
    json.dump(F,open(OUT+'follow.json','w'),indent=0)
    import collections; print(collections.Counter('unknown' if v['fade'] is None else 'on' if v['fade']<0 else 'at once' if v['fade']==0 else 'fades' for x in F.values() for v in x.values()))
    for f in ('soul_arrow_projectile_01_8x8','loot_core_blue_v5','creature_fx_general_soldier_fire_bottle_00601','player_on_fire','turpentine_size1','arrow_trail_fx_white'): print(f[:24],{n[:14]:(v['follow'],v['fade']) for n,v in F.get(f,{}).items()})
