import sys,os,json,re,shutil; O='E:/DemonsSouls/source/nexus_ue/out'; sys.path[:0]=[O,'E:/DemonsSouls/source/nexus_ue/tools']; os.chdir(O); sys.argv=sys.argv[:1]
import fx2_map as MP
S={}
for f in ('../export_fx2/gameplay_fx.json','fxaudit/all_fx.json','fxwire/fx_new.json'):
    d=json.load(open(f,encoding='utf8')); d=d.get('effects',d)
    for k,v in d.items(): S.setdefault(k,v)
for v in S.values():
    if v.get('file') and v['file'] not in MP.F: MP.F.append(v['file'])
from fx2_place import *
import fx2_place as FP
def one(a):
    f,n=a
    try:
        W=emitters(f); k=1; m_=re.match(r'(.*) \((\d+)\)$',n); base_=n; nth=1
        if not any(e['name']==n for e in W) and m_: base_,nth=m_[1],int(m_[2])
        e=[e for e in W if e['name']==base_][nth-1]; static(e); env(e); R=[]; ag=(20.,19.95,19.7,19.,15.); err=''
        for k in range(14):
            T={'u':.5,'start':20000,'par':par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':6.,'frac':(k*.618)%1}; P0=None
            for st in (20000,19990,19950,19700,19000,18000,15000,*range(19900,16900,-110)):
                T['start']=st
                try: m,g=spawn(e,20.,T,seed=k+1,idx=k%8); P0=pstate(g)
                except Exception as x: err=repr(x)[:80]; continue
                if P0: break
            if not P0: continue
            L=fl(P0[32]); L=L if 0<L<1e4 else 10.; _,o=track(e,20.,T,seed=k+1,idx=k%8,dt=max(L/30,1/60),maxs=L*.99); Mx=[(y[0]/L,*rot(y[3])) for y in o if y[3]]
            if Mx: R.append(Mx)
        if not R: return f,n,None,err or 'no birth'
        Z=[]
        for t in [0,.05,.1,.2,.3,.4,.5,.6,.7,.8,.9,1]:
            z=[min(m,key=lambda y:abs(y[0]-t)) for m in R]; Z.append([t]+[round(sum(q[2][j] for q in z)/len(z),4) for j in range(3)])
        s0=[max(q[2][0] for q in m) for m in R]; rr=lambda a:[[round(v,2) for v in q] for q in a]
        return f,n,dict(size=Z,peak=[round(min(s0),4),round(max(s0),4)],first=[rr(m[0][1]) for m in R[:8]],last=[rr(m[-1][1]) for m in R[:3]]),len(R)
    except Exception as x: return f,n,None,repr(x)[:120]
if __name__=='__main__':
    import multiprocessing as MU
    P='../export_fx2/models.json'; Q=json.load(open(P)); B='bak_fight/fxw/models.json'; os.path.exists(B) or shutil.copy(P,B)
    J=[(f,n) for f,v in S.items() for n,e in (v.get('emitters') or {}).items() if e.get('model') and f+'|'+n not in Q and not re.search('/arrow_|arrow|knife_|bolt_',e['model'].split('/')[-1])]
    print(len(J),flush=True)
    with MU.Pool(8) as p:
        for f,n,r,w in p.imap_unordered(one,J,1): print(f,'|',n,'|',w if r is None else ('ok',w,r['size'][0][1:],r['peak']),flush=True); r and Q.__setitem__(f+'|'+n,r)
    json.dump(Q,open(P,'w')); print('wrote',len(Q))
