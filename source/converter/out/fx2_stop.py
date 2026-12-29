from fx2_place import *
import fx2_sim as SS
def stopcurve(a):
    f,i,cam,age=a; e=emitters(f)[i]; T={'u':.5,'start':5000,'par':par(e),'cam':cam,'burst_index':-1}; now=20.; R={}
    Q=lambda g:SS.quad({a:b for a,b in g.items() if a!='?2700'})
    for k in range(4):
        m,g=spawn(e,now,T,seed=k+1,idx=k*7); P0=pstate(g)
        if not P0: continue
        L=fl(P0[32]); L=L if 0<L<1e4 else 10.; t=min(age,L*.4); _,o=track(e,now,T,seed=k+1,idx=k*7,dt=max(1/60,t/30),maxs=t)
        if not o: continue
        P=o[-1][1]; n2=now+o[-1][0]+1/30; q0=None
        for d in(None,0,.1,.2,.3,.4,.5,.6,.75,1,1.25,1.5,2,2.5,3,4,5,6,8,10,15,20,30):
            def pre(m):
                mats(dict(T,dt=1/30))(m)
                if d is not None: m.u(6,200,max(1,int((n2-d)*1000)))
            if any(p.endswith('.cmsh') for p in e['paths']): continue
            m,g=go(e,2,n2,part=dict(P),pre=pre); alive=any(x for kk,x in g.items() if kk in('?2700','?2400') and (32 in x and 28 in x or 0 in x)); q=Q(g)
            if d is None: q0=q; continue
            R.setdefault(d,[]).append((alive,(q['op']/q0['op'] if q and q0 and q0['op'] else 0.0 if q0 and q0['op'] else None),(q['w']/q0['w'] if q and q0 and q0['w'] else None),(max(q['rgb'])/max(q0['rgb']) if q and q0 and max(q0['rgb'])>0 else None)))
    O=[]
    for d,v in R.items():
        z=[x[1] for x in v if x[1] is not None]; w=[x[2] for x in v if x[2] is not None]; b=[x[3] for x in v if x[3] is not None]; O.append(dict(s_after_stop=d,alive=round(sum(x[0] for x in v)/len(v),2),opacity_factor=r(ST.mean(z),3) if z else None,size_factor=r(ST.mean(w),3) if w else None,brightness_factor=r(ST.mean(b),3) if b else None))
    if O and all(x['alive']==1 and x['opacity_factor'] in(None,1) for x in O): return 'no reaction: living particles finish their own life, only the spawning ends'
    K=[]
    for x in O:
        K.append(x)
        if x['alive']==0 or (x['opacity_factor']==0 and x['s_after_stop']>0): break
    return K or None
if __name__=='__main__':
    for f in sys.argv[1:]:
        for e in emitters(f): print(f,e['name'],stopcurve((f,e['i'],-20. if 'back' in e['name'] else .5 if 'card' in e['name'] else 20.,3.0)),flush=True)
