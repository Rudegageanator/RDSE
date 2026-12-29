import sys,json,math,time,ast
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import numpy as np
import fx2_dragon as DR, fx2_place as FP, fx2_game as GM, fx2_sim as SSM, fx2_all as A
from fx2_place import fl,par,table,u,r,save_
B='E:/DemonsSouls/source/nexus_ue/'; OUTJ=B+'out/fx2_impact.json'; OUTT=B+'NexusUE/Content/Ds/Data/fxg_impact.txt'
EFFS=['red_dragon_impact_bol_1_fire_bridge','red_dragon_impact_resting']
KIDS={'sparks','smoke','fire'}
T0S=20.0; CAM=20.0; PN=24; DT=.1
TRIES={'sparks':400,'smoke':300,'fire':400}
CHANCE={'smoke':(3434,1/499.)}
ST={}
def wset(T,e,v):
    tb=table(e)
    if 'wind_is_on' in tb: P=dict(T['par']); P[tb['wind_is_on'][0]]=u(v); T['par']=P
    return T
def breath_at(p): return dict(at=np.array(p,float),R=np.eye(3),wind=np.array(p,float),imp=np.array(p,float),light=np.array(p,float))
def sweeps(f):
    room,cl=DR.IM[f]; O=[]
    for p in DR.POINTS[f]:
        for c in cl:
            _,a,b,_2=DR.WIN[c]; d=min(np.linalg.norm(DR.scene(c,t)[1]-p) for t in np.linspace(a,b,30)); O.append((d,c,p))
    O.sort(key=lambda x:x[0]); best=[o for o in O if o[0]<5] or O[:4]; c0=max({o[1] for o in best},key=lambda c:sum(o[1]==c for o in best))
    return [(o[2],o[1]) for o in best if o[1]==c0],c0
def build_parents(f,n=PN):
    E=DR.arm(f); e=next(x for x in E if x['name'].strip()=='ground_fire_parent'); FP.env(e); tb=table(e); SW,c0=sweeps(f); _,a0,b0,_2=DR.WIN[c0]; dur=b0-a0
    TIMES=[round(x*.5,1) for x in range(int((dur+9.)/.5)+1)]
    def sc(t,pt):
        H,I,W,L=DR.scene(c0,a0+min(t,dur)); return dict(at=np.array(pt,float),R=np.eye(3),wind=W,imp=I,light=L)
    T0={'u':.5,'start':int(T0S*1000),'par':par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':10.,'frac':0.}
    snaps={t:[] for t in TIMES}; tries=0; live=0; rel=[]; k=0
    while len(snaps[0.])<n and k<n*300:
        k+=1; pt,_c=SW[k%len(SW)]; DR.cfg=lambda s,pt=pt:sc(0.,pt); T=dict(T0); T['frac']=(k*.618)%1; T['burst_index']=(k*181)%2197
        try: m,g=DR.SP0(e,T0S,DR.prep(e,T,1),1+1000*k,(k*37)%64)
        except Exception: continue
        tries+=1; P=DR.PS0(g)
        if not P or not fl(P[32])>0: continue
        live+=1; rel.append([fl(P[o])-pt[q] for q,o in enumerate((0,4,8))])
        Q=dict(P); got={0.:dict(Q)}; steps=int(round(TIMES[-1]/DT))
        for s_ in range(1,steps+1):
            t=s_*DT; won=1. if t<=dur+1e-6 else 0.; DR.cfg=lambda s,pt=pt,t=t:sc(t,pt); T2=wset(DR.prep(e,dict(T,dt=DT),1),e,won)
            def pre(m,T2=T2): SSM.mats(T2)(m); T2['pre'](m)
            m,g=A.go(e,2,T0S+t,part=Q,pre=pre); N=g.get('?2700') or g.get('?2400')
            if not N: break
            Q.update(N); tr=round(t,1)
            if tr in snaps and abs(t-tr)<1e-6+DT/2: got[tr]=dict(Q)
        for tau in TIMES: snaps[tau].append(got.get(tau))
    R=np.array(rel); w3=lambda v:[100*v[0],100*v[2],100*v[1]]
    def st(t):
        L=[q for q in snaps[t] if q]; h=lambda o,c:sum(c(fl(q[o])) for q in L)
        return dict(alive=len(L),heat52_gt_m1=h(52,lambda x:x>-1),heat52_gt_m4=h(52,lambda x:x>-4),flame48_gt0=h(48,lambda x:x>0))
    return dict(snaps=snaps,times=TIMES,clip=c0,breath_s=dur,places=len(SW),share=live/max(tries,1),tries=tries,live=live,
        spread_cm={a:dict(mean=r(float(np.mean(R[:,j2]*100)),3),min=r(float(np.min(R[:,j2]*100)),3),max=r(float(np.max(R[:,j2]*100)),3)) for a,j2 in zip('xyz',(0,2,1))},
        state_by_time={t:st(t) for t in TIMES})
COND={'fire':lambda q:fl(q[48])>0,'sparks':lambda q:fl(q[52])>-1,'smoke':lambda q:fl(q[52])>-4}
def use(f,tau,won=0.,cond=None):
    S=ST['snaps'][tau]; L=[q for q in S if q and (cond is None or cond(q))]; DR.PARENT.clear()
    if not L: return 0
    for s in range(DR.PN): DR.PARENT[(f,s)]=L[s%len(L)]
    DR.PARENT[f]=True; ST['tau']=tau; ST['won']=won; return len(L)
def ppos(seed):
    q=DR.PARENT.get((ST['f'],seed%DR.PN)); return np.array([fl(q[o]) for o in (0,4,8)])
P0_=DR.prep; MAP={}
def prep(e,T,seed):
    T=P0_(e,T,seed)
    if e['name'] in KIDS: wset(T,e,ST['won'])
    return T
def cfg_for(e):
    if e['name'] in KIDS: return cfg_kid
    pts=DR.POINTS[ST['f']]; return lambda seed:breath_at(pts[(seed*7)%len(pts)])
def find(e,seed,idx,T):
    key=(e['i'],ST['tau'],ST['won'],seed,idx,T.get('burst_index',-1) if e['name'] not in KIDS else 0)
    if key in MAP: return MAP[key]
    for j in range(1500):
        s2=seed+7919*j; i2=(idx+37*j)%64; T2=dict(T); T2.setdefault('cam',CAM)
        if e['name'] in KIDS: T2['start']=int(T0S*1000); now=T0S+ST['tau']
        else: now=None
        if e['name'].strip()=='ground_fire_parent': T2['burst_index']=(s2*181+idx)%2197
        DR.cfg=cfg_for(e)
        try: m,g=DR.spawn(e,now if now is not None else ST['now'],T2,s2,i2)
        except Exception: continue
        if FP.pstate(g): MAP[key]=(s2,i2,T2,now,j+1); return MAP[key]
    MAP[key]=None; return None
def spawn(e,now,T={},seed=1,idx=0,iv=(0,0,1.0)):
    ST['now']=now; x=find(e,seed,idx,T)
    if x is None: return DR.spawn(e,now,dict(T,cam=T.get('cam',CAM)),seed,idx,iv)
    s2,i2,T2,n2,_=x; DR.cfg=cfg_for(e); T3=dict(T,**{k:v for k,v in T2.items() if k in(('cam','start','burst_index') if e['name'] in KIDS else ('cam','burst_index'))})
    return DR.spawn(e,n2 if n2 is not None else now,T3,s2,i2,iv)
def track(e,now,T={},seed=1,idx=0,dt=1/60,maxs=20,every=1):
    ST['now']=now; x=find(e,seed,idx,T)
    if x is None: return DR.track(e,now,dict(T,cam=T.get('cam',CAM)),seed,idx,dt,maxs,every)
    s2,i2,T2,n2,_=x; DR.cfg=cfg_for(e); T3=dict(T,**{k:v for k,v in T2.items() if k in(('cam','start','burst_index') if e['name'] in KIDS else ('cam','burst_index'))})
    return DR.track(e,n2 if n2 is not None else now,T3,s2,i2,dt,maxs,every)
def acceptance(f,e,tau,won,M):
    if not use(f,tau,won): return 0.
    ok=0; DR.cfg=cfg_for(e)
    for s in range(1,M+1):
        T={'u':.5,'start':int(T0S*1000),'par':par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':CAM,'frac':(s*.618)%1}
        try: m,g=DR.spawn(e,T0S+tau,T,s*7+3,(s*37)%64)
        except Exception: continue
        P=FP.pstate(g); ok+=bool(P) and (e['name']!='fire' or fl(P.get(36,0))>0)
    return ok/M*(CHANCE[e['name']][1] if e['name'] in CHANCE else 1.)
def measure(f):
    t0=time.time(); ST.clear(); ST['f']=f; MAP.clear()
    PB=build_parents(f); ST.update(PB); print(f,'clip',PB['clip'],'breath',PB['breath_s'],'places',PB['places'],'parents',PB['live'],'of',PB['tries'],flush=True)
    for t,v in PB['state_by_time'].items(): print('   t',t,v,flush=True)
    DR.prep=prep; FP.spawn=spawn; FP.track=track; GM.TESTV.clear(); E=DR.emitters(f); dur=PB['breath_s']
    import fx2_force as FF
    for e in E:
        if e['name'] in CHANCE: FF.arm3(e['prog']+'_1'); FF.FL[CHANCE[e['name']][0]]=1
    AC={}
    for e in E:
        if e['name'] not in KIDS: continue
        FP.env(e); AC[e['name']]={t:acceptance(f,e,t,1. if t<=dur+1e-6 else 0.,TRIES[e['name']]) for t in PB['times']}
        print('  acc',e['name'],AC[e['name']],round(time.time()-t0),flush=True)
    O={}; at={}
    for e in E:
        cond=COND.get(e['name'])
        if cond:
            cnt={t:sum(1 for q in ST['snaps'][t] if q and cond(q)) for t in PB['times']}; mx=max(cnt.values()); tau=min([t for t,v in cnt.items() if v>=mx],key=lambda t:abs(t-(dur+.5)))
        else: tau=0.
        at[e['name']]=tau; use(f,tau,1. if tau<=dur+1e-6 else 0.,cond); MAP.clear()
        FP.env(e); _,n,R=GM.job((f,e['i'],False)); R.pop('index',None); R['measured_at_s_after_breath_start']=tau; R['parents_used']='only those with '+{'fire':'+48 > 0','sparks':'+52 > -1','smoke':'+52 > -4'}.get(e['name'],'-'); O[e['name']]=R
        print(' ',e['name'],'at',tau,R.get('samples'),'life',R.get('life_s'),'peak',R.get('peak_opacity'),round(time.time()-t0),flush=True)
    PB.pop('snaps')
    return dict(parents=PB,emitters=O,acceptance=AC)
def cfg_kid(seed):
    p=ppos(seed); c=DR.WIN[ST['clip']]; t=c[1]+min(ST['tau'],ST['breath_s']); H,I,W,L=DR.scene(ST['clip'],t); return dict(at=p,R=np.eye(3),wind=W,imp=I,light=L)
def go_tex(e,stage,now,part=None,eage=None,rnd=None,pre=None,parent=None):
    m=A.setup(e,now=now); m.now=int(round(now*1000)); A.base(m,e); m.u(4,0,m.now); m.u(6,196,(getattr(A.go,"start",5000)))
    for o,v in (part or {}).items(): m.u(8 if stage==2 else 25,o,v)
    if rnd is not None: rnd(m)
    if pre: pre(m)
    n=next((x[:-5] for x in e['tex'] if 'sdf' in x),None); tx=DR.sampler(n) if n else (lambda q:[.5]*4)
    m.st={}; s=[0]*256; s[1]=1<<8; v=[0]*256; A.prog(e['prog']+'_%d'%stage)['run'](s,v,m.LD,m.ST,tx,{},m.AT); g={}
    for (k,o),x in m.st.items(): g.setdefault(k,{})[o]=x
    return m,g
SSM.go=go_tex
def work(f): return f,measure(f)
def fxg_helpers():
    src=open(B+'tools/fxg_export.py',encoding='utf8').read(); tr=ast.parse(src); ns={}
    exec('import json,re,math,os,struct',ns); ns['__file__']=B+'tools/fxg_export.py'
    for nd in tr.body:
        if isinstance(nd,ast.FunctionDef) and nd.name in('mm','model_rows','ripple_row','births','layer'): exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
        if isinstance(nd,ast.Assign) and isinstance(nd.targets[0],ast.Name) and nd.targets[0].id in('SOFT','AX','FO','num','MD','nn'): exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
    ns['tex']=set(); return ns
def write_fxg(J):
    ns=fxg_helpers(); out=[]; ns['out']=out
    for f,D in J.items():
        ems=json.loads(json.dumps(D['emitters'])); PB=D['parents']; AC=D['acceptance']
        dz=ems.get('distortion')
        if dz and not (dz.get('samples') or [0,0])[1]:
            ems['distortion']=json.load(open(B+'export_fx2/dragon_fx.json',encoding='utf8'))['effects']['red_dragon_impact_resting']['emitters']['distortion']
        order=[('distortion',ems['distortion'])]; n_live=max(1,round(2197*PB['share']))
        for k in ('fire','sparks','smoke'):
            g=next(x for x in J if x!=f); o=ems[k]
            if not (o.get('samples') or [0,0])[1]: o=json.loads(json.dumps(J[g]['emitters'][k])); print('look stand-in',f,k,'from',g)
            base=o.get('rate_per_s'); base=base.get('mean') if isinstance(base,dict) else base
            v=sorted((float(t),a) for t,a in AC[k].items()); on=[t for t,a in v if a>0]
            if not on:
                v=sorted((float(t),a) for t,a in J[g]['acceptance'][k].items()); on=[t for t,a in v if a>0]; print('timeline stand-in',f,k,'from',g)
                if not on: continue
            end=max(on)+.5; mean=sum((t1-t0)*(a0+a1)/2 for (t0,a0),(t1,a1) in zip(v,v[1:]) if t1<=end+1e-6)/end
            p=json.loads(json.dumps(ems['ground_fire_parent'])); p['burst']=[[0.0,float(n_live)]]; p['life_s']=dict(mean=end,min=end,max=end); p['start_cm']=PB['spread_cm']; p['start_velocity_cm_s']=None; p.pop('curves',None); p['samples']=[1,0]
            o['rate_per_s']=r((base or 0)*mean,4); o['child_of_parent']=True; o['burst']=[]; o.pop('rate_per_s_by_effect_age',None)
            order+=[('ground_fire_parent_'+k,p),(k,o)]
        e='g:'+f+'_live'; out.append('C '+e); ns['EFF']=e; ns['EXT']=[]; par=None; i=0; allm=dict(order)
        for m,d in order:
            res=ns['layer'](d,m,par if d.get('child_of_parent') else None,allm)
            if res is None: print('left out',f,m); continue
            if not d.get('child_of_parent') and 'parent' in m.lower(): bs,rt=ns['births'](d); par=(i,max(1,bs[-1][1] if bs else rt*res[1]),res[1]); out[-1]+=' 1'
            if ns['EXT'][-1]: out.append(ns['EXT'][-1])
            i+=1
    open(OUTT,'w',newline='\n').write('\n'.join(out)+'\n'); print('wrote',OUTT,len(out),'lines; pictures',sorted(ns['tex']))
if __name__=='__main__':
    if 'write' not in sys.argv:
        import multiprocessing as M
        with M.Pool(2) as p: J=dict(p.map(work,EFFS,1))
        save_(OUTJ,J)
    write_fxg(json.load(open(OUTJ,encoding='utf8')))
