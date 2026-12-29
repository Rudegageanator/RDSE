from fx2_place import *
import fx2_place as FP, fx2_stop as SP, sys
OUTF=OUT+'gameplay_fx.json'; TMP='fx2_game_sim.json'
AG=[.001,.03,.07,.1,.15,.2,.3,.4,.5,.75,1,1.5,2,3,4,5,7,10]
def rotm(y,p):
    cy,sy,cp,sp=math.cos(y),math.sin(y),math.cos(p),math.sin(p); return [[cy,sy*sp,sy*cp],[0,cp,-sp],[-sy,cy*sp,cy*cp]]
RX=rotm(math.radians(90),0); RY=rotm(0,math.radians(90))
TESTV={'hitNormal':[0,1,0],'hitVel':[0.,-1.,0.]}
def job(a):
    f,i,skin=a; e=emitters(f)[i]; n=e['name']; R=dict(static(e)); P=par(e); em=None; tb=table(e); VL={k:[float(q) for q in v] for k,v in TESTV.items() if k in tb and not any(tb[k][2])}
    if VL: R['test_inputs']=VL
    try:
        T={'u':.5,'start':5000,'par':P,'scale':(1.,1.,1.),'burst_index':-1}; env(e); import fx2_move as MV; em=[MV.rate(e,t) for t in AG]; em=[0.0 if abs(x)<1e-3 else x for x in em]; BU=MV.births(e); pm=MV.rate(e,1.,v=1.)-MV.rate(e,1.); pm5=(MV.rate(e,1.,v=5.)-MV.rate(e,1.))/5; pm=r(pm,4) if pm>.01 and abs(pm-pm5)<.03*pm else 0
    except Exception as x: R['emission_error']=repr(x)[:90]
    FP.AGES=None; one=False
    if em:
        on=[t for t,v in zip(AG,em) if v>1e-4]; one=not any(v>1e-4 for v in em[-3:]) and not pm
        if one: FP.AGES=(on or [.001]); R['one_shot']=True; R['rate_per_s_by_effect_age']=[[t,r(v,4)] for t,v in zip(AG,em)] if on else None
    try: o=FP.sim((f,i,(1.,1.,1.),VL,16))
    except Exception as x: o=dict(sim_error=repr(x)[:120])
    sm=o.get('samples') or [0,0]; w_=sum(1 for c in o.get('curves') or [] if c.get('op'))
    if sm[0] and not sm[1] and 'sim_error' not in o:
        keep=FP.AGES; bp=0
        for R_,ax in ((RX,'game x = Unreal x'),(RY,'up')):
            FP.ROT=R_
            try:
                o2=FP.sim((f,i,(1.,1.,1.),VL,16)); q=(o2.get('peak_opacity') or {}).get('mean',0) if (o2.get('samples') or [0,0])[1] else 0
                if q>bp: bp=q; o=o2; o['fixed_plane']='plane normal along '+ax+'; opacity is multiplied by how much it faces the camera (values here: seen straight on)'
            except Exception as x: pass
        FP.ROT=None; FP.AGES=keep
    if not (o.get('samples') or [0,0])[1] and 'sim_error' not in o:
        keep=FP.AGES; FP.AGES=[.05,.1,.2,.3,.5,.75,1.,1.5,2.,3.,4.,.02,.15,.4,.6,1.2]
        try:
            o2=FP.sim((f,i,(1.,1.,1.),VL,16))
            if (o2.get('samples') or [0,0])[1]>(o.get('samples') or [0,0])[1]: o=o2; o['only_young_effect']='particles were born at effect ages 0.02-4 s; older effects give none or invisible ones'
        except Exception as x: pass
        FP.AGES=keep
        if R.get('start_mesh') and (o.get('samples') or [0,0])[1]<14:
            try:
                import fx2_front as FR; FR.arm(e['prog']+'_1'); a1,a2=FR.front(e,.5),FR.front(e,1.5); FR.Rn.GR.PRG.pop(e['prog']+'_1',None)
                if a1 and a2 and abs(a2[0][1]-a1[0][1])>.01:
                    v=a2[0][1]-a1[0][1]; FP.FRONT=(a1[0][1]-.5*v,v); R['dissolve_front']=dict(radius_at_start_cm=r(100*FP.FRONT[0],4),speed_cm_s=r(100*v,4),rule='a point of the skin gives off particles while abs(distance to the centre - (radius_at_start + speed * effect age)) is smaller than the emitter band')
                    FP.AGES=[.2,.4,.6,.8,1.,1.3,1.6,2.,2.4,.3,.5,.9,1.8,2.2,.7,1.1]; 
                    R0=FP.FRONT[0]; best=(0,0.)
                    for d in (0.,-.03,.03,-.08,.08,-.15,.15,-.22,.22):
                        FP.FRONT=(R0+d,v); z=(FP.sim((f,i,(1.,1.,1.),VL,4)).get('samples') or [0,0]); best=max(best,(z[1]*10+z[0],-abs(d),d)) if len(best)==3 else (z[1]*10+z[0],-abs(d),d)
                    FP.FRONT=(R0+best[2],v); o2=FP.sim((f,i,(1.,1.,1.),VL,16)); o=o2 if (o2.get('samples') or [0,0])[1]>=(o.get('samples') or [0,0])[1] else o
            except Exception as x: R['front_error']=repr(x)[:90]
            FP.FRONT=None; FP.AGES=keep; import fx2_sim; fx2_sim.MESHY=0.0
    elif sm[1] and not o.get('model'):
        keep=FP.AGES; FP.ROT=RX
        try:
            if not (FP.sim((f,i,(1.,1.,1.),VL,4)).get('samples') or [0,1])[1]: o['fixed_plane']='plane normal along game z = Unreal y; opacity is multiplied by how much it faces the camera (values here: seen straight on)'; o['faces_camera']=0
        except Exception as x: pass
        FP.ROT=None; FP.AGES=keep
    if not (o.get('samples') or [0,0])[0] and 'sim_error' not in o:
        import fx2_force as FF
        try:
            Z=FF.find(e,VL)
            if Z:
                z=Z[-1] if '<' in Z[-1][4] or '>' in Z[-1][4] else Z[0]; FF.FL.clear(); FF.FL[z[0]]=1-z[3]; FP.AGES=[.5,.4,.3,.6] ; o=FP.sim((f,i,(1.,1.,1.),VL,16)); FP.AGES=None
                R['born_only_if']='the program refuses to create this particle in an empty test scene (it needs a ground / wall surface, a living parent particle or a moving carrier); that one test was skipped here, so start positions are not reliable'
        except Exception as x: R['bypass_error']=repr(x)[:90]
        FF.FL.clear(); FF.Rn.GR.PRG.pop(e['prog']+'_1',None)
    R.update(o)
    if R.get('start_mesh') and not skin and R['start_mesh'].startswith(('$/particles/character/','$/cinematics/','$/props/','$/cp11demonssouls/model/obj/')): meshbox(R)
    if em:
        R['burst']=BU; q=R.get('rate_per_s'); q=q.get('mean') if isinstance(q,dict) else q; mx=max(em)
        if not one and (not q or q<0 or mx>4000): R['rate_per_s']=r(em[-1],5) if mx-min(em)<.01*max(mx,1e-3) else None; 
        if not one and R['rate_per_s'] is None: R['rate_per_s_by_effect_age']=[[t,r(v,4)] for t,v in zip(AG,em)]
        if pm: R['spawn_per_metre_moved']=pm
    if one: R.pop('rate_per_s',None)
    if skin: 
        R['born_on']='surface of the character mesh (skinned)'; R['start_cm']=None
    if em and not one and max(em)>0:
        try: R['after_stop']=SP.stopcurve((f,i,float(o.get('curves_measured_with_camera_at_m') or 20.),3.0))
        except Exception as x: R['after_stop']=None
    FP.AGES=None
    R['index']=i; return f,n,R
def meshbox(R):
    import importlib.util as iu
    q=R['start_mesh'].replace('$/','E:/DemonsSouls/data/models/').replace('****/',''); d,b=os.path.split(q); q=d+'/_cmn/'+b
    if not os.path.exists(q): return
    s=iu.spec_from_file_location('cmsh','E:/DemonsSouls/source/nexus_ue/tools/cmsh.py'); C=iu.module_from_spec(s); s.loader.exec_module(C)
    p=C.read(q)['pos'].astype(float)[:,[0,2,1]]*100; sc=R.get('start_cm') or {}
    def ax(k,a):
        o=sc.get(a) or {}; lo=float(p[:,k].min())+(o.get('min') or 0); hi=float(p[:,k].max())+(o.get('max') or 0)
        return dict(mean=r((lo+hi)/2,4),min=r(lo,4),max=r(hi,4))
    R['start_cm']={a:ax(k,a) for k,a in enumerate('xyz')}; R['start_mesh_box']='start_cm = bounds of %s (cm, emitter space) + the scatter of the program; the game starts them on the faces of that mesh'%b
def named(f,w):
    O={}
    for e in emitters(f):
        n=e['name']; k=2
        while n in O: n='%s (%d)'%(e['name'],k); k+=1
        O[n]=w[e['i']]
    return O
if __name__=='__main__':
    J=load_(TMP); SK=set(json.load(open('fx2_game_skin.json'))) if os.path.exists('fx2_game_skin.json') else set()
    fs=sys.argv[2:] or [f for f in MP.GROUPS[10] if f not in J]; jobs=[(f,e['i'],f in SK) for f in fs for e in emitters(f)]; print(len(fs),len(jobs),flush=True); t0=time.time() if 'time' in globals() else 0
    cnt={f:len(emitters(f)) for f in fs}; W={}
    with M.Pool(14,maxtasksperchild=12) as p:
        for k,(f,n,o) in enumerate(p.imap_unordered(job,jobs,1)):
            W.setdefault(f,{})[o.pop('index')]=o
            if len(W[f])==cnt[f]: 
                tb=table(emitters(f)[0]); J[f]=dict(file=next(q for q in MP.F if q.split('/')[-1]==f),parameters={q:(v[2] if len(v[2])>1 else r(v[2][0],6)) for q,v in tb.items()},emitters=named(f,W[f])); save_(TMP,J)
            if k%25==0: print(k,flush=True)
    save_(TMP,J); print('done')
