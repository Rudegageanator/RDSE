from fx2_game import *
import math
nz=lambda a:[x/(math.sqrt(sum(q*q for q in a)) or 1) for x in a]; cr=lambda a,b:[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]; dt=lambda a,b:sum(x*y for x,y in zip(a,b))
mul=lambda M,v:[dt(M[r],v) for r in range(3)]
I3=[[1,0,0],[0,1,0],[0,0,1]]; RR=rotm(math.radians(35),math.radians(25)); C1=rotm(math.radians(40),math.radians(30)); C2=rotm(math.radians(-35),math.radians(50)); C0=rotm(0,math.radians(80))
def one(f,e,R,C,seed):
    P=par(e); env(e); em=None; best=None
    for age in (.02,.1,.3,.8,2.,15.):
        T={'u':.5,'start':int(1000*(20-age)),'par':P,'scale':(1.,1.,1.),'burst_index':-1,'cam':4.,'R':R,'CR':C,'frac':.3}
        try: m,g=spawn(e,20.,T,seed=seed,idx=0); P0=pstate(g)
        except Exception as x: continue
        if not P0: continue
        L=fl(P0[32]); L=L if 0<L<1e4 else 10.
        try: _,o=track(e,20.,T,seed=seed,idx=0,dt=L/10,maxs=L*.95)
        except Exception as x: continue
        for y in o[2:8]:
            if y[2] and y[2]['op']>0 and (best is None or y[2]['op']>best['op']): best=y[2]
        if best: return best
    return best
J=json.load(open(OUTF)); A={}
for f,x in J['effects'].items():
    cnt={}
    for i,e in enumerate(emitters(f)):
        cnt[e['name']]=cnt.get(e['name'],0)+1; nm=e['name'] if cnt[e['name']]==1 else '%s (%d)'%(e['name'],cnt[e['name']]); o=x['emitters'].get(nm) or {}
        if o.get('faces_camera') is None or o['faces_camera']>=.5: continue
        static(e); Z={}
        for k,(R,C) in {'a':(I3,C1),'b':(I3,C2),'c':(I3,C0),'r':(RR,C1),'q':(RR,C2)}.items(): Z[k]=[one(f,e,R,C,s) for s in (1,17)]
        V={k:v[0] for k,v in Z.items() if v[0]}
        if not V: print(f[:40],e['name'][:30],'nothing'); continue
        if 'regen_trail' in (o.get('texture') or ''): A.setdefault(f,{})[nm]=dict(mode='ribbon'); print(f[:40],e['name'][:30],'RIBBON'); continue
        N={k:nz(cr(v['ax'],v['ay'])) for k,v in V.items()}; XA={k:nz(v['ax']) for k,v in V.items()}; YA={k:nz(v['ay']) for k,v in V.items()}
        def vw(C): return [C[2][r] for r in range(3)]
        same=lambda p,q: abs(dt(p,q))>.995
        if 'a' in XA and 'r' in XA and all(same(XA[k],XA['a']) for k in ('b','c') if k in XA) and not all(same(N[k],N['a']) for k in ('b','c') if k in N): mode='axial'; ax=XA['a']; loc=not same(XA['r'],XA['a'])
        elif all(same(N[k],N['a']) for k in ('b','c') if k in N and 'a' in N): mode='plane'; k0='a' if 'a' in N else list(N)[0]; ax=N[k0]; loc=any(not same(N[k],N[k0]) for k in ('r','q') if k in N)
        else: mode='free'; ax=N.get('a'); loc=None
        op=[V[k]['op'] for k in ('a','b','c') if k in V]; A.setdefault(f,{})[nm]=dict(mode=mode,axis=[round(q,3) for q in ax] if ax else None,x=[round(q,3) for q in XA.get('a',ax)] ,local=loc,fades=len(op)<3 or max(op)>1.15*min(op),spins=bool(Z['a'][1] and Z['a'][0] and not same(nz(Z['a'][1]['ax']),XA['a'])))
        s=lambda v:' '.join('%.2f'%q for q in v)
        print(f[:40],'|',e['name'][:30],e['prog'],'|',' '.join('%s n(%s) x(%s) op%.3f'%(k,s(N[k]),s(XA[k]),V[k]['op']) for k in N),'| seed2 x',s(nz(Z['a'][1]['ax'])) if Z['a'][1] else '-')

json.dump(A,open(OUT+'axes.json','w'),indent=1)
