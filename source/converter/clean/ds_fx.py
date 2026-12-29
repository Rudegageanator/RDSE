import sys,os,re,json,types,time,struct,collections,glob,math
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; X=R+'export_fx2/'; PART='E:/DemonsSouls/data/effects/particles/'; O=R+'out/'
load=lambda p,d=None:json.load(open(p,encoding='utf8')) if d is None or os.path.exists(p) else d
def keep(p,j):
    os.makedirs(os.path.dirname(p),exist_ok=True); s=json.dumps(j,ensure_ascii=False)
    with open(p,'w',encoding='utf8',newline='\n') as f: f.write(s)
def all_effects():
    o=[]
    for d,_,fs in os.walk(PART):
        o+=[(d+'/'+f)[len(PART):-5].replace('\\','/').lstrip('/') for f in fs if f.endswith('.cprt')]
    return sorted(o)
def fxmap():
    m=sys.modules.get('fx2_map')
    if m: return m
    m=types.ModuleType('fx2_map'); m.P=PART; m.O=O+'fx2_hlsl/'; m.D='E:/DemonsSouls/data/shaders/particles/!cookedparticleshaders/version01/_ps5/'; m.F=all_effects(); m.BASE=[]; m.GROUPS=collections.defaultdict(list); m.Q=None; sys.modules['fx2_map']=m; return m
def machine():
    here=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')
    for q in(here,here+'/../out',here+'/../tools'):
        if q not in sys.path: sys.path.append(q)
    fxmap(); import fx_vm; fx_vm.install(); import fx2_place, fx2_game; S=sys.modules['fx2_sim']
    for n in('fx2_stat','fx2_rates','fx2_place','fx2_export','fx2_move','fx2_game','fx2_stop','fx2_front','fx2_force','fx2_trace'):
        q=sys.modules.get(n)
        if q:
            for k in('track','spawn'):
                if hasattr(q,k): setattr(q,k,getattr(S,k))
    import warnings; warnings.filterwarnings('ignore'); return fx_vm
NP=int(os.environ.get('NP') or 4)
def pool(fn,jobs,say='',chunk=1,start=None):
    import multiprocessing as M; t0=time.time(); n=0
    if NP<2 or not os.environ.get('DS_MANY') and 'ds_vfs' in sys.modules: it=map(fn,jobs); p=None
    else: p=M.Pool(NP,maxtasksperchild=400); it=p.imap_unordered(fn,jobs,chunk)
    for r in it:
        n+=1
        if say and n%200==0: print(say,n,'of',len(jobs),'%.0f s'%(time.time()-t0),flush=True)
        yield r
    if p: p.close(); p.join()
    print(say,'done',n,'%.0f s'%(time.time()-t0),flush=True)
def slim(o):
    if isinstance(o,float): return float('%.6g'%o)
    if isinstance(o,dict): return {k:slim(v) for k,v in o.items()}
    if isinstance(o,(list,tuple)): return [slim(v) for v in o]
    return o
def _make(h):
    import fx_vm as V
    try:
        q=None; P=V.parts(open(V.CSDR+V.file_of(h),'rb').read()); os.makedirs(V.KEEP,exist_ok=True)
        for i,x in enumerate(P):
            s=V.text(*x); b=V.pack(V.build(h,i,s)); n=V.KEEP+'%s_%d.bin'%(h,i); open(n+'.t','wb').write(b); os.replace(n+'.t',n)
            if i==2:
                g=G.get('lit')
                if not g: u=text_of('fxlit'); g={'re':re,'defaultdict':collections.defaultdict}; exec(compile(u[u.index('def requests(L):'):u.index('_E={}')],'fxlit','exec'),g); G['lit']=g
                g['_P'].clear(); g['lines']=lambda p: s.split('\n'); q=g['place'](h)
        return h,None,q
    except Exception as x: return h,repr(x)[:200],None
def programs():
    H=set()
    for f in all_effects(): H|={m[1].decode()[:8] for m in re.finditer(rb'/([0-9a-f]{32})\.csdr',open(PART+f+'.cprt','rb').read())}
    R_=list(pool(_make,sorted(H),'programs',4)); keep(O+'fxvm/lit.json',{h:q for h,w,q in R_ if not w}); bad=[r[:2] for r in R_ if r[1]]; print(len(H),'program files, not made',len(bad),bad[:8],'that ask for light',sum(r[2] is not None for r in R_))
G={}
def text_of(m):
    import ds_vfs as V
    for q in((V.TOOLS,) if V.TOOLS else [V.HERE+'../'+x for x in('out/','tools/','out/fxmiss/','out/fxaudit/','out/next/clips/','out/next/clips2/')]):
        if V._exists(q+m+'.py'): return V._open(q+m+'.py',encoding='utf8').read()
    raise FileNotFoundError(m)
def module(m,cut=None,end=None,**new):
    if m not in G:
        s=text_of(m); a=s.index(cut) if cut else 0; b=s.index(end,a) if end else len(s); g={'__name__':m,'__file__':O+m+'.py'}; import fx2_game as GM; g.update({k:v for k,v in vars(GM).items() if not k.startswith('__')}); exec(compile(s[a:b],m,'exec'),g); G[m]=g
    G[m].update(new); return G[m]
quiet=open(os.devnull,'w') if os.name else None
def names_of(E):
    c=collections.Counter(); o=[]
    for e in E: n=e['name']; c[n]+=1; o.append(n if c[n]==1 else '%s (%d)'%(n,c[n]))
    return o
def skin_list():
    p=X+'skinned.json'
    return set(load(p,[]))
def measure(f):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        try: return _measure(f)
        except Exception as x: import traceback; return f,None,None,None,None,repr(x)[:200]+traceback.format_exc()[-300:]
def _measure(f):
    machine(); import fx2_game as GM, fx2_map as MP, random; random.seed(1); short=f.split('/')[-1]; E=GM.emitters(short); W={}; sk=short in SKIN or 'skinned' in short
    if not E: return f,dict(file=f,emitters={}),{},{},{},''
    if 'par0' not in G: G['par0']=GM.par
    def par(e):
        P=G['par0'](e); t=GM.table(e)
        if 'fade_radius' in t and 'teleport' in short: P[t['fade_radius'][0]]=struct.unpack('<I',struct.pack('<f',0. if short.endswith('_in') else 1000.))[0]
        return P
    GM.par=sys.modules['fx2_place'].par=par
    for e in E:
        try: _,_,R_=GM.job((short,e['i'],sk))
        except Exception as x: W[e['i']]=dict(sim_error='job: '+repr(x)[:150]); continue
        R_.pop('index',None)
        if not sk and R_.get('start_mesh') and '/characters/' in R_['start_mesh'] and not R_.get('start_mesh_box'):
            try: GM.meshbox(R_)
            except Exception: pass
        W[e['i']]=R_
    try: tb=GM.table(E[0]); pa={q:(v[2] if len(v[2])>1 else GM.r(v[2][0],6)) for q,v in tb.items()}
    except Exception: pa={}
    x=dict(file=f,parameters=pa,emitters=GM.named(short,W)); N=names_of(E); A={}; F={}; Q={}
    try:
        g=module('fx_axes','nz=lambda','\njson.dump(A',J=0) if 0 else None
        s=G.get('ax')
        if not s: t=text_of('fx_axes'); a=t.index('nz=lambda'); b=t.index('J=json.load(open(OUTF)); A={}'); c=t.index('for f,x in',b); d=t.index('\njson.dump(A',c); h={k:v for k,v in vars(GM).items() if not k.startswith('__')}; exec(compile(t[a:b],'fx_axes','exec'),h); G['ax']=s=(h,compile(t[c:d],'fx_axes','exec'))
        h,c=s; h.update(J={'effects':{short:x}},A={}); exec(c,h); A=h['A'].get(short) or {}
    except Exception as z: A={'_error':repr(z)[:120]}
    if any(isinstance(v,dict) and v.get('mode')=='ribbon' for v in A.values()) or any('ripple' in n for n in x['emitters']):
        t=text_of('fx_ribbon'); a=t.index('for f,x in A.items()'); b=t.index('\njson.dump(A',a); h={k:v for k,v in vars(GM).items() if not k.startswith('__')}; h.update(A={short:{k:v for k,v in A.items() if k!='_error'}},J={short:x})
        try: exec(compile(t[a:b],'fx_ribbon','exec'),h); A=h['A'].get(short) or {}
        except Exception as z: pass
    J1={'effects':{short:x}}; fo=G.get('fo')
    if not fo: t=text_of('fx_follow'); h={k:v for k,v in vars(GM).items() if not k.startswith('__')}; exec(compile(t[t.index('def mv('):t.index("if __name__=='__main__'")],'fx_follow','exec'),h); t=text_of('fx_stop'); h2={k:v for k,v in vars(GM).items() if not k.startswith('__')}; h2['SS']=sys.modules['fx2_sim']; h2['DS']=(.02,.05,.1,.2,.3,.5,.75,1,1.5,2,3,5); exec(compile(t[t.index('def one('):t.index("if __name__=='__main__'")],'fx_stop','exec'),h2); G['fo']=fo=(h,h2)
    fo[0]['J']=fo[1]['J']=J1
    for e,n in zip(E,N):
        if not (W[e['i']].get('samples') or [0])[0]: continue
        try: mo=fo[0]['one']((short,e['i'],n))[2]
        except Exception: mo=[]
        try: fa=fo[1]['one']((short,e['i'],n))[2]
        except Exception: fa=None
        F[n]=dict(moves=mo,fade=fa)
    K=[min(v['moves'])>.5 for v in F.values() if v['moves']]
    for v in F.values(): v['follow']=(min(v['moves'])>.5) if v['moves'] else (short.startswith('turpentine_size') or short=='creature_fx_general_soldier_fire_bottle_00601') and any(K)
    for e,n in zip(E,N):
        if not W[e['i']].get('model') or re.search('/arrow_|arrow|knife_|bolt_',W[e['i']]['model'].split('/')[-1]): continue
        md=G.get('md')
        if not md: t=text_of('fxmiss_models'); h={k:v for k,v in vars(GM).items() if not k.startswith('__')}; h['re']=re; exec(compile(t[t.index('def one('):t.index("if __name__=='__main__'")],'fxmiss_models','exec'),h); G['md']=md=h
        try:
            q=md['one']((short,n))
            if q[2]: Q[short+'|'+n]=q[2]
        except Exception: pass
    return f,slim(x),slim(A),slim(F),slim(Q),''
SKIN=set()
def rising(o):
    b=o.get('burst'); C=b.get('total_by_age') if isinstance(b,dict) else None
    if not C or all((y[1] or 0)>=(x[1] or 0)-1e-9 for x,y in zip(C,C[1:])): return 0
    n=p=0.; R_=[]
    for t,v in C: v=float(v or 0); n+=max(0.,v-p); p=v; R_.append([t,n])
    b['total_by_age']=R_; return 1
def sim(*only):
    F=[f for f in all_effects() if not only or f.split('/')[-1] in only]; J={}; A={}; Y={}; M_={}; bad=[]; n=0
    for f,x,a,y,m,w in pool(measure,F,'effects'):
        s=f.split('/')[-1]
        if x is None: bad.append((s,w)); continue
        J[s]=x; n+=len(x['emitters']); M_.update(m)
        if a: A[s]={k:v for k,v in a.items() if k!='_error'}
        if y: Y[s]=y
    print('births that were counted downwards',sum(rising(o) for x in J.values() for o in x['emitters'].values()))
    if only:
        def old(f,k=None): q=load(X+f,{}); return q.get(k,{}) if k else q
        J={**old('gameplay_fx.json','effects'),**J}; A={**old('axes.json'),**A}; Y={**old('follow.json'),**Y}; M_={**old('models.json'),**M_}
    so=lambda d:dict(sorted(d.items())); keep(X+'gameplay_fx.json',dict(items={},effects=so(J),hit_tables={})); keep(X+'axes.json',so(A)); keep(X+'follow.json',so(Y)); keep(X+'models.json',so(M_)); print(len(J),'effects',n,'layers, models',len(M_),'not measured',len(bad),bad[:5])
SKIP1=re.compile('breakable_burn|generic_dust_wood|player_condition|/destruct|tailhit|carcass_husk|dragon_impact|destroyable|wind_visualizer')
PLV='m02_02 m02_03 m03_00 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split()
def pick(m,end='if __name__'):
    t=text_of(m); t=t[:t.index(end)]; g={'__name__':m,'__file__':O+m+'.py'}; exec(compile(t,m,'exec'),g); return g
def places():
    import hashlib; machine(); import fx2_place as FP; os.chdir(R+'out'); r=FP.r; C={}; key=lambda f,sc,v:hashlib.md5(json.dumps([f,sc,v],sort_keys=True).encode()).hexdigest()[:8]
    def cfg(f,sc,v): k=key(f,sc,v); C.setdefault(k,dict(fx=f,box_scale=sc,values=v)); return k
    J=dict(configs={},placements=[]); n=0
    for x in FP.placed():
        if SKIP1.search(x['fx']): continue
        f=x['fx'].split('/')[-1][:-5]; v=x['par'] or {}; J['placements'].append(dict(map=x['map'],i=x['i'],room=x['room'],n=x['n'],fl=x['fl'],fx=f,config=cfg(f,[abs(round(q,2)) or .01 for q in x['s']],v),own_values=x['par'] is not None and len(v)>0))
    keep(X+'placements.json',J); print('1-1, Tutorial',len(J['placements']))
    for nm,scan,oth in(('m01',None,None),('m02_01','sc_m02_01','export_b12/others.json'),('m08_02','sc_m08_02','export_void/tut/m08_02/others.json')):
        if scan and not os.path.exists(R+oth): print('NO',oth); continue
        if scan: pick(scan)['run']()
        t=text_of('fx2_place_'+nm); t=t[:t.index('if __name__')].replace('from fx2_hlsl_m02_01 import FS as NEWF','NEWF=[]'); t=re.sub(r"(?m)^NEWF=\['character.*$",'NEWF=[]',t); g={'__name__':nm}; exec(compile(t,nm,'exec'),g); A=g['need'](); A,left=A if isinstance(A,tuple) else (A,{}); J=dict(configs={},placements=[],effects={},left_out=left)
        for x in A:
            f=x['fx'].split('/')[-1][:-5]; sc=[abs(round(q,2)) or .01 for q in (x['s'] or [1,1,1])]; v=x['par'] or {}
            J['placements'].append(dict(map=x['map'] if nm=='m01' else nm,i=x['other'],room=x['room'],n=x['n'],fl=x['fl'],up=x['up'],fx=f,config=cfg(f,sc,v),own_values=bool(v),t=[round(float(q),5) for q in x['t']],s=sc))
        keep(X+'placements_%s.json'%nm,J); print(nm,len(J['placements']))
    g=pick('fx_place_lv',"for lv in sys.argv[1:]")
    for lv in ['m02_01']+PLV: g['run'](lv)
    t=text_of('fxtrig_place'); g={'__name__':'fxtrig_place','__file__':R+'tools/fxtrig_place.py'}; exec(compile(t[:t.index("if __name__")],'fxtrig_place','exec'),g)
    for x in g['todo'](): cfg(x['fx'],x['s'],x['values'])
    keep(O+'fxtrig/configs.json',C); print('configs',len(C),'effects',len({c['fx'] for c in C.values()}))
def mesh_file(m):
    q=m.replace('$/','E:/DemonsSouls/data/models/').replace('****/',''); d,b=os.path.split(q); return d+'/_cmn/'+b
SURF={}
def surface(m,n=300):
    b=m.split('/')[-1]
    if b not in SURF:
        import numpy as np, cmsh, zlib; q=mesh_file(m)
        if not os.path.exists(q): SURF[b]=None; return None
        try:
            rng=np.random.default_rng(zlib.crc32(b.encode())); a=cmsh.read(q); p=a['pos'].astype(float); t=a['idx'].reshape(-1,3); A,B_,C=p[t[:,0]],p[t[:,1]],p[t[:,2]]; ar=np.linalg.norm(np.cross(B_-A,C-A),axis=1)/2; k=rng.choice(len(t),n,p=ar/ar.sum()); u=rng.random((n,2)); f=u.sum(1)>1; u[f]=1-u[f]; w=A[k]+(B_[k]-A[k])*u[:,:1]+(C[k]-A[k])*u[:,1:]
            SURF[b]=dict(file=q,triangles=len(t),area_m2=float(ar.sum()),points_cm=[[round(float(v)*100,1) for v in(z[0],z[2],z[1])] for z in w])
        except Exception as x: SURF[b]=dict(file=q,error=repr(x)[:80])
    return SURF[b]
def per_area(e,T,o):
    ms=[p for p in e['paths'] if p.endswith('.cmsh')]
    if not ms: return
    q=o.get('rate_per_s'); q=(q.get('mean') if isinstance(q,dict) else q) or 0
    if q: return
    a=surface(ms[0]); 
    if not a or not a.get('area_m2'): return
    from fx2_rates import cont; import fx2_place as FP; f=lambda v,t: cont(e,t,cam=1.,T=dict(T,pre=lambda m:m.f(3,8,v)))
    try: r1=[f(1.,t)[0][1] for t in(.4,1.,2.7)]; r0=f(0.,1.)[0][1]
    except Exception: return
    if max(r1)>0 and r0==0: L=o.get('life_s') or {}; L=L.get('mean') or 1; o.update(rate_per_s=float('%.5g'%min(max(r1)*a['area_m2'],o.get('max_alive',1e9)/L)),burst=0,rate_per_s_per_m2=r1[1],start_mesh_area_m2=a['area_m2']); dl=FP.scan(dict(e,cont=True),T,lambda m:m.f(3,8,a['area_m2'])); o.update(distance_limit=dl) if dl else None
def _place(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        w,k,f,i,sc,v,n=a; machine(); import fx2_place as FP, random; random.seed(1); e=FP.emitters(f)[i]
        try: o=FP.sim((f,i,tuple(sc),v,n))
        except Exception as x: o=dict(sim_error=repr(x)[:120])
        try: o={**FP.static(e),**o} if w=='D' else {**o,'max_alive':struct.unpack_from('<I',e['raw'],0x18)[0]}
        except Exception as x: pass
        try:
            P=FP.par(e); tb=FP.table(e)
            for q,x in v.items():
                if q in tb and not isinstance(x,str):
                    x=x if isinstance(x,list) else [x]
                    for j,y in enumerate(x[:tb[q][1]//4]): P[tb[q][0]+4*j]=FP.u(float(y))
            per_area(e,{'u':.5,'start':5000,'par':P,'scale':tuple(sc),'burst_index':-1},o)
        except Exception as x: pass
        if w=='C': o.pop('max_alive',None)
        if w=='D' and o.get('start_mesh'):
            S=sys.modules['fx2_sim']; Y=[]
            for my in(0.,50.):
                S.MESHY=my; z=[]
                for q in range(8):
                    try: FP.env(e); g=S.spawn(e,20+q*1.737,{'u':.5,'start':5000,'par':FP.par(e),'burst_index':-1,'frac':(q*.618)%1},seed=q+1,idx=(q*37)%64)[1]; p_=FP.pstate(g); z+=[FP.fl(p_.get(4,0))] if p_ else []
                    except Exception: break
                Y.append(z)
            S.MESHY=0.; o['reads_mesh']=None if not Y[0] or not Y[1] else abs(sum(Y[1])/len(Y[1])-sum(Y[0])/len(Y[0]))>20
        return w,k,e['name'],slim({a:b for a,b in o.items() if b is not None or w=='D'})
def placesim():
    machine(); import fx2_place as FP; C=load(O+'fxtrig/configs.json'); jobs=[]; E={}
    FS=sorted({c['fx'] for c in C.values()}); have={f.split('/')[-1]:f for f in all_effects()}
    for f in FS:
        if f not in have: print('no effect file',f); continue
        L=FP.emitters(f); E[f]=dict(file=have[f],parameters={k:(v[2] if len(v[2])>1 else FP.r(v[2][0],6)) for k,v in FP.table(L[0]).items()} if L else {},emitters={}); bx=(50.,50.,50.) if f in FP.VIEWBOX else (1.,1.,1.)
        jobs+=[('D',f,f,e['i'],bx,{},24) for e in L]
    for k,c in C.items():
        c['emitters']={}
        if c['fx'] in E: jobs+=[('C',k,c['fx'],e['i'],c['box_scale'],c['values'],14) for e in FP.emitters(c['fx'])]
    order={f:[e['name'] for e in FP.emitters(f)] for f in E}; W={}
    for w,k,n,o in pool(_place,jobs,'placed layers',4): W.setdefault((w,k),{})[n]=o
    for (w,k),d in W.items(): f=k if w=='D' else C[k]['fx']; (E[k] if w=='D' else C[k])['emitters']={n:d[n] for n in order[f] if n in d}
    keep(O+'fxtrig/place_lv.json',dict(configs=C,effects=E,errors={})); keep(X+'fx.json',E); keep(O+'meshread.json',{f+'|'+n:'IGNORES SHAPE' for f,v in E.items() for n,o in v['emitters'].items() if o.get('reads_mesh') is False})
    S={}
    for v in E.values():
        for o in v['emitters'].values():
            m=o.get('start_mesh'); q=m and surface(m)
            if q and not q.get('error'): S[m.split('/')[-1]]=q
    keep(X+'start_meshes.json',dict(meshes=S)); keep(O+'fxtrig/start_meshes.json',dict(meshes=S))
    for nm in('','_m01','_m02_01','_m08_02'):
        p=X+'placements%s.json'%nm
        if os.path.exists(p): J=load(p); J['configs']={q['config']:C[q['config']] for q in J['placements']}; J.setdefault('effects',{}); J['effects']={} if not nm else {f:E[f] for f in {q['fx'] for q in J['placements']} if f in E}; keep(p,J)
    er=sum('sim_error' in o for c in C.values() for o in c['emitters'].values()); print('configs',len(C),'effects',len(E),'layers',len(jobs),'with an error',er,'meshes',len(S))
def _door(a):
    import contextlib
    with contextlib.redirect_stdout(quiet): machine(); return door_tool(a[0])['job'](a[1:])
def door_tool(m):
    if m not in G:
        t=text_of(m); G[m]=g={'__name__':m}; import types as TY
        if 'doorids' not in sys.modules: q=TY.ModuleType('doorids'); sys.modules['doorids']=q; exec(compile(text_of('doorids').split("if __name__==")[0],'doorids','exec'),q.__dict__)
        exec(compile(t[:t.index("if __name__=='__main__':")],m,'exec'),g)
    return G[m]
def doors():
    machine(); os.makedirs(O+'fxmiss',exist_ok=True); sys.modules['fx2_map'].GROUPS[9]=['fd_m08_01_first_door','fd_m08_01_vanguard_entry','fd_m02_00_barracks_entry','fd_m02_00_phalanx_entry','fd_m02_00_phalanx_exit','fd_m02_00_sec06_interior','fd_m02_00_sec07_balls','fd_m02_01_bridge_second_tower','fd_m02_01_tower_knight_entry','fd_m02_01_tower_knight_exit','fd_m02_01_tower_knight_exit_multiplayer','fogdoor_boletaria_tower_knight_exit_seal_break']; sys.argv=['x']
    for m in('fx2_fd','fd2'):
        class Pool_:
            def __init__(s,*a,**k): pass
            def __enter__(s): return s
            def __exit__(s,*a): return False
            def imap_unordered(s,f,j,c=1): return pool(_door,[(m,*x) for x in j],m)
        g=door_tool(m); g['M']=types.SimpleNamespace(Pool=Pool_); t=text_of(m); t=t[t.index("if __name__=='__main__':"):].replace("if __name__=='__main__':",'if 1:',1); exec(compile(t,m,'exec'),g)
def souls():
    machine(); import fx2_export as FE; L=[]
    class One:
        def map(s,f,j,c=1): return [f(x) for x in j]
    for k,e in enumerate(FE.emitters('soul_collection')):
        o=FE.emitter(One(),'soul_collection',e,n=120,dt=1/60,maxs=12,ntracks=40)
        for t in o['tracks']: L.append('%d %.3f %d '%(k,t['instance_random'],len(t['keys']))+' '.join('%g %s %g %g %s'%(q['t'],' '.join('%g'%x for x in q['pos']),q['w'],q['h'],' '.join('%g'%x for x in (q['rgb'] or [0,0,0]))) for q in t['keys']))
    open(D+'souls.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'ways')
def wpdmy():
    import ds_own as OW; fxmap(); OW.tool('wp_dmy',("split('PARTS_=0')[0]","split('SETS_=0')[0]"))
def painted(f,i=0):
    import numpy as np, random; g=mesher(); import fx2_place as FP; e=FP.emitters(f)[i]; p=next(p for p in e['paths'] if p.endswith('.cmsh')); P=FP.par(e); FP.env(e); real=g['mesh']; I,A,X_=real(p)
    def born(u):
        t=np.array(X_[6],np.float32); t[:,0]=u; t[:,1]=.5; Y={**X_,6:t}; g['mesh']=lambda q:(I,A,Y); r=random.Random(3)
        try: return g['throw'](e,p,{'u':.5,'start':5000,'par':P,'burst_index':-1,'cam':20.,'frac':0.},[(20+k*.0173,5000,r.random(),r.random(),k+1,k*37%64,r.randrange(len(I))) for k in range(64)]).any()
        finally: g['mesh']=real
    U=[k/40 for k in range(41)]; ok=[u for u in U if born(u)]
    if not ok: return 0.,1.
    def edge(a,b):
        for _ in range(12): m=(a+b)/2; a,b=(m,b) if born(m) else (a,m)
        return round((a+b)/2,3)
    return edge(ok[0],ok[0]-.025),edge(ok[-1],ok[-1]+.025)
def skinmark():
    import ds_own as OW; J=load(X+'gameplay_fx.json')['effects']; Z={(f,n):{'mesh':'/****/'.join(o['start_mesh'].rsplit('/',1))} for f,v in J.items() for n,o in v['emitters'].items() if o.get('start_mesh')}
    __import__('builtins').DS_Z=Z; fxmap(); q=painted('body_smoke'); print('painted places',q); OW.tool('skinmark',('PAINTED=(0.,1.)','PAINTED=%r'%(q,)),("Z=pickle.load(open(R+'out/_smscan.pkl','rb'))",'Z=DS_Z'),("os.listdir(R+'NexusUE/Content/Ds/Data') if f.startswith(('fxg','fxmore'))","os.listdir(R+'NexusUE/Content/Ds/Data') if f in('fxg.txt','fxg_all.txt','fxmore.txt')"),("D=R+'out/next/%s/src/Content/Ds/Data/'%who","D=R+'NexusUE/Content/Ds/Data/'"),argv=['x'])
CHARS='c0000_main c5000_phalanxhoplite c5001_phalanx c1030_vanguard c2000_dregling c2010_boletariasoldier c2020_boletariaknight c5120_bluedragon c5130_reddragon bp_crow c3110_chrystallizard'.split()
def _anim(n):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        fxmap(); import fx2_anim as AN
        try: return n,AN.events(n)[2],''
        except Exception as x: return n,None,repr(x)[:120]
def anim():
    import pickle; R_={n:dict(M=m) for n,m,w in pool(_anim,CHARS,'clip events') if m is not None or print(n,w)}; pickle.dump({n:R_[n] for n in CHARS if n in R_},open(O+'fx2_anim.pkl','wb')); print({n:len(v['M']) for n,v in R_.items()})
def fxp():
    import ds_own as OW, contextlib, glob; machine(); out=D; keep(O+'fxaudit/all_fx.json',{}); keep(O+'fxwire/fx_new.json',{}); os.makedirs(O+'bak_fight/fxw',exist_ok=True); os.chdir(R+'out')
    if not os.path.exists(X+'fogdoors.json'): raise SystemExit('fogdoors.json first')
    for f in list(os.listdir(D)):
        if f.startswith('fxp') and f.endswith('.txt') and not f.startswith('fxpath'): os.remove(D+f)
    FOG=("tex.add(t); out.append('E '+('%' if dist else '')+t","tex.add(t); out.append('E '+('%' if dist else '&' if (d.get('pass_') or '').startswith('mode 7') else '')+t")
    src=text_of('fxp_export'); assert FOG[0] in src and "re.search('boss_soul|" in src; import builtins; op=builtins.open; mine=src.replace(*FOG).replace("re.search('boss_soul|","re.search('camera_rain|vfx_rain_sim|boss_soul|")
    def opener(f,*a,**k):
        if isinstance(f,str) and f.replace('\\','/').endswith('tools/fxp_export.py'): import io; return io.StringIO(mine)
        return op(f,*a,**k)
    builtins.open=opener
    try:
        for t,cuts in(('fxp_export',()),('fxp_more_export',(('for c,r in PM.items():','for c,r in ():'),("need=[t for t in sorted(tex) if","need=[t for t in () if"))),('fxp_b12_export',(("need=[t for t in sorted(g['tex']) if","need=[t for t in () if"),)),('fxp_dragon_export',(("need=[t for t in sorted(g['tex']) if","need=[t for t in () if"),)),('fxtrig_place',(("ST = O + 'fxtrig_stage/NexusUE/Content/Ds/Data/'",'ST = DD'),('need = [t for t in sorted(tex_all) if','need = [t for t in () if'))),('fxmiss_fogdoors',(("LIVE=os.environ.get('LIVE')=='1'",'LIVE=True'),))):
            print('=====',t,flush=True); s=(mine if t=='fxp_export' else text_of(t))
            for a,b in cuts: assert a in s,(t,a); s=s.replace(a,b)
            sys.argv=[t+'.py','write']; exec(compile(s,t,'exec'),{'__name__':'__main__','__file__':R+'tools/'+t+'.py'})
    finally: builtins.open=op
    for f in sorted(os.listdir(D)):
        if f.startswith('fxp') and f.endswith('.txt') and not f.startswith('fxpath'): L=op(D+f,encoding='utf8').read().split('\n'); print(f,dict(collections.Counter(l.split(' ')[0] for l in L if l and l[0]!='#')))
def mesher():
    if 'mesh' in G: return G['mesh']
    V=machine(); import numpy as np; L_=V.lib(); s=text_of('fxmiss_sim'); s=s[:s.index("if __name__=='__main__':")]; a=s.index('J={}\n'); b=s.index('from fx2_place import *'); s=s[:a]+'J={}\n'+s[b:]
    x="seg=42 if sl==1 else 200+sl"; assert x in s; s=s.replace(x,'seg=42 if sl==1 else 46+sl')
    x='[m.u(2,q,0) for q in range(cbs,cbs+4096,4)]'; assert x in s; s=s.replace(x,'0'); V.CUT[0]=True
    os.makedirs(O+'fxmiss',exist_ok=True); g={'__name__':'fxmiss'}; exec(compile(s,'fxmiss_sim','exec'),g); G['mesh']=g; look=g['lookup']
    def lookup(e):
        if '_look' in e: return e['_look']
        f=e['_look']=look(e); c=dict(zip(f.__code__.co_freevars,[q.cell_contents for q in f.__closure__ or ()])); A,vs=c.get('A'),c.get('vs')
        if A is not None: f.flat=np.asarray(A,np.float32)
        if vs is not None: f.solid=dict(zip(vs.__code__.co_freevars,[q.cell_contents for q in vs.__closure__]))['v']
        return f
    g['lookup']=lookup; S=g['S']; FP=g['FP']; w32=lambda x:np.asarray(x,np.float32).view(np.uint32)
    def throw(e,p,T,K):
        q=g['prep'](e,T,K[0][3]); I,A,X_=g['mesh'](p); n=len(K); tri_=np.array([k[6] for k in K]); g['CUR']['t']={sl:x[I[tri_[0]]] for sl,x in X_.items()}
        import fx2_all as AL; base=None; m0=[]
        old=AL.prog; hold={}
        def grab(pn): return {'run':lambda s_,v_,LD,ST,TEX,env,AT=None: hold.setdefault('m',dict(LD.__self__.d))}
        S.prog=grab
        try: S.spawn0(e,K[0][0],q,K[0][4],K[0][5])
        except Exception: pass
        finally: S.prog=old
        if 'm' not in hold: return None
        ad=[4<<40,(6<<40)+196,(25<<40)+8,3<<40]; va=[np.array([int(round(1000*k[0])) for k in K],np.int64).astype(np.uint32),np.array([int(k[1]) for k in K],np.int64).astype(np.uint32),w32([k[2] for k in K]),w32([k[3] for k in K])]
        for sl,x in X_.items():
            seg=42 if sl==1 else 46+sl; z=np.asarray(x,np.float32)[I[tri_]].reshape(n,-1); w=x.shape[1]
            for j in range(z.shape[1]): ad.append((seg<<40)+4*j); va.append(w32(z[:,j].copy()))
        a,w,c=V.image(hold['m']); pa=np.array(ad,np.uint64); pv=np.ascontiguousarray(np.stack(va,1),np.uint32); gr=np.array([k[5]>>6 for k in K],np.uint32); la=np.array([k[5]&63 for k in K],np.uint32); st=np.zeros((n,64),np.uint32); mk=np.zeros(n,np.uint64); op=np.zeros(n,np.float32); V.pictures(q.get('tex')); h=V.handle(e['prog']+'_1')
        L_.fx_many(h,a.ctypes.data,w.ctypes.data,c,n,len(ad),pa.ctypes.data,pv.ctypes.data,gr.ctypes.data,la.ctypes.data,st.ctypes.data,mk.ctypes.data,op.ctypes.data); return mk!=0
    S.spawn0=g['_sp']; g['throw']=throw
    def lot(p,rnd):
        I,A,_=g['mesh'](p); return rnd.randrange(len(I)) if A is None else min(int(np.searchsorted(A,rnd.random(),side='right')),len(I)-1)
    def share(e,AG,n=1500):
        p=next(p for p in e['paths'] if p.endswith('.cmsh')); P=FP.par(e); FP.env(e); rnd=__import__('random').Random(5); b=0; o=0
        while o<n:
            K=[]
            for k in range(o,min(n,o+500)): t=lot(p,rnd); st=int(1000*(20+k*.0173)-1000*(AG[k%len(AG)]+rnd.random()*.05)) if AG else 5000; fr=rnd.random(); K.append((20+k*.0173,st,fr,rnd.random(),k+1,k*37%64,t))
            r=throw(e,p,{'u':.5,'start':5000,'par':P,'burst_index':-1,'cam':20.,'frac':0.},K)
            if r is None: return None
            b+=int(r.sum()); o+=len(K)
        return share(e,AG,8000) if n<8000 and 0<b<n*.03 else b/n
    g['share']=share
    def spawn2(e,now,T={},seed=1,idx=0,iv=(0,0,1.0)):
        p=next((p for p in e['paths'] if p.endswith('.cmsh')),None)
        if not p: g['CUR'].clear(); return g['_sp'](e,now,T,seed,idx,iv)
        rnd=__import__('random').Random(seed*7919+idx); st=T.get('start',5000); AG=FP.AGES; tr=0
        for r in range(5 if not g['SEEK'][0] else 20):
            K=[]; z=20 if r==0 else 100
            for k in range(tr,tr+z): t=lot(p,rnd); fs=rnd.random(); K.append((now+k*.0173 if not AG or k%4 else now,st+(int(1000*k*.0173) if AG and k%4 else 0)-(k*7%40 if AG else 0),T.get('frac',0.),fs,seed+k*131,idx,t))
            tr+=z; ok=throw(e,p,T,K)
            if ok is None: break
            for k in np.nonzero(ok)[0]:
                nw,s0,_,fs,sd,_,t=K[int(k)]; I,A,X_=g['mesh'](p); g['CUR']['t']={sl:x[I[t]] for sl,x in X_.items()}; T2=g['prep'](e,T,fs); T2['start']=s0; q=g['_sp'](e,nw,T2,sd,idx,iv)
                if FP.pstate(q[1]) and (not g['SEEK'][0] or any(y[2] and y[2]['op']>.002 for y in g['_tr'](e,nw,dict(T2),seed=sd,idx=idx,dt=.08,maxs=1.2)[1])): g['SD'][seed,idx]=(sd,g['CUR']['t'],nw,s0,fs); return q
        t=lot(p,rnd); I,A,X_=g['mesh'](p); g['CUR']['t']={sl:x[I[t]] for sl,x in X_.items()}; g['SD'][seed,idx]=(seed,g['CUR']['t'],now,st,None); return g['_sp'](e,now,g['prep'](e,T,rnd.random()),seed,idx,iv)
    g['spawn2']=spawn2
    for m_ in(FP,g['GM']): m_.spawn=spawn2
    return g
def _mesh(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        try: g=mesher(); return g['job'](a)
        except Exception as x: import traceback; return a[0],a[1],None,dict(sim_error=repr(x)[:100]+traceback.format_exc()[-300:])
def mesh():
    fxmap(); J=load(X+'gameplay_fx.json')['effects']; bad=lambda o:bool(o.get('start_mesh') and (not (o.get('samples') or [0])[0] or not o['samples'][1] or o.get('born_only_if'))); import fx2_run as RR; jobs=[]; NM={}; os.makedirs(O+'fxmiss',exist_ok=True)
    for f,v in J.items():
        if not any(bad(o) for o in v['emitters'].values()): continue
        E=RR.emitters(f); NM[f]=names_of(E); jobs+=[(f,e['i']) for e,n in zip(E,NM[f]) if bad(v['emitters'].get(n) or {})]
    A={}; er=collections.Counter(); ok=0
    for f,i,n,r in pool(_mesh,jobs,'born on a mesh'):
        r.pop('index',None); A.setdefault(f,dict(file=J[f]['file'],emitters={}))['emitters'][NM[f][i]]=slim(r); w=r.get('sim_error'); er[(w or '')[:60]]+=bool(w); ok+=bool((r.get('samples') or [0,0])[1])
    keep(O+'fxmiss/fx_mesh.json',A); print(len(jobs),'layers,',ok,'seen now,',dict(er.most_common(6)))
def items():
    machine(); os.chdir(R+'out'); import ds_own as OW, contextlib
    sys.argv=['x']; import fx2_hits2 as H2; keep(O+'fx2_hits.json',H2.tables()); keep(O+'fx2_game_sim.json',{k:v for k,v in load(X+'gameplay_fx.json')['effects'].items()})
    t=text_of('fx2_game_out'); a="OUTF=OUT+'gameplay_fx.json'"; assert a in t; t=t.replace(a,"OUTF=OUT+'items.json'"); b="FXP.save_(OUTF,J) if 0 else open(OUTF+'.tmp','w',encoding='utf8').write(json.dumps(J)) ; os.replace(OUTF+'.tmp',OUTF); "; assert b in t; t=t.replace(b,'')
    t=t.replace("try: PN.dds(q,OUT+n+'.png'); TEXD[n]=n+'.png'","try: TEXD[n]=n+'.png' if os.path.exists(q) else None")
    exec(compile(t,'fx2_game_out','exec'),{'__name__':'__main__'}); J=load(X+'items.json'); J['effects']={}; keep(X+'items.json',J)
    exec(compile(text_of('marks').split("for n in('fire_slash")[0],'marks','exec'),{'__name__':'__main__'})
def weights(m):
    q=mesh_file(m)
    if q not in G: G[q]=os.path.exists(q) and b'WNOB' in open(q,'rb').read()
    return G[q]
def _share(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        machine(); import fx2_place as FP; S=sys.modules['fx2_sim']; f,n=a; e=next(e for e,m in zip(FP.emitters(f),names_of(FP.emitters(f))) if m==n); FP.static(e); FP.env(e); b=v=0; op=lambda q:q['op'] if q else 0
        for k in range(800):
            for st in(9900,9500,9000):
                T={'u':.5,'start':st,'par':FP.par(e),'burst_index':-1,'frac':(k*.618)%1,'cam':3.}
                try: P,o=S.track(e,10.+k*.0173,T,idx=k%64,seed=k+1,dt=1/30,maxs=3.)
                except Exception: P=None
                if P: break
            if not P: continue
            b+=1; v+=max(op(y[2]) for y in o)>.001
            if b>=240: break
    return f,n,v,b
SHARED=('turpentine_size','black_turpentine_size','enchant_weapon_size')
def shares():
    J=load(X+'gameplay_fx.json')['effects']; W=[(f,n) for f in J if f.startswith(SHARED) for n in J[f]['emitters'] if n in('detail_fire','fire_main','trail_no_emissive')]; Q={'%s|%s'%(f,n):[v,b] for f,n,v,b in pool(_share,W,'drawn share') if b}; keep(X+'drawn_share.json',Q); print(Q)
def sane(o,n):
    import math; K=o.get('curves') or []; far=0.; last=None
    ok=lambda x:isinstance(x,(int,float)) and math.isfinite(x)
    for i,k in enumerate(K):
        for q in('w','h'):
            if q in k and not ok(k[q]): k[q]=next((K[j][q] for j in range(i-1,-1,-1) if ok(K[j].get(q))),0); n['size not finite']+=1
        if 'op' in k and not ok(k['op']): k['op']=0
        if k.get('rgb') and not all(ok(x) for x in k['rgb']): k['rgb']=next((K[j]['rgb'] for j in range(i-1,-1,-1) if K[j].get('rgb') and all(ok(x) for x in K[j]['rgb'])),[0,0,0])
        m=k.get('move')
        if not m: continue
        d=math.dist(m,(0,0,0)) if all(ok(x) for x in m) else math.inf
        if d>2000 and d>8*max(far,60.) and last:
            (t1,m1),(t0,m0)=last[-1],last[-2] if len(last)>1 else (last[-1][0]-.1,last[-1][1]); f=(k['t']-t1)/max(t1-t0,1e-3); k['move']=[a+(a-b)*f for a,b in zip(m1,m0)]; n['ran away']+=1; continue
        if not math.isfinite(d): k['move']=[0,0,0]; n['ran away']+=1; continue
        far=max(far,d); last=(last or [])+[(k['t'],m)]
    for a in 'xyz':
        q=(o.get('start_velocity_cm_s') or {}).get(a)
        if q and any(not ok(x) for x in q.values()): o['start_velocity_cm_s'][a]=dict(mean=0,min=0,max=0); n['speed not finite']+=1
        q=(o.get('start_cm') or {}).get(a)
        if q and any(not ok(x) for x in q.values()): o['start_cm'][a]=dict(mean=0,min=0,max=0)
        elif q and abs(q.get('mean') or 0)>10000: c=(q['min']+q['max'])/2; o['start_cm'][a]={z:x-c for z,x in q.items()}; n['start in an arena']+=1
def sets():
    import ds_own as OW; machine(); J=load(X+'gameplay_fx.json'); I=load(X+'items.json'); J['items']=I['items']; J['hit_tables']=I['hit_tables']; M_=load(O+'fxmiss/fx_mesh.json',{}); n=collections.Counter()
    for f,v in J['effects'].items():
        for m,o in list(v['emitters'].items()):
            q=(M_.get(f) or {}).get('emitters',{}).get(m)
            if q and q.get('birth_share') and (q.get('samples') or [0,0])[1]: v['emitters'][m]=o=q; n['born on their real mesh']+=1
            sm=o.get('start_mesh')
            if sm and ('/characters/' in sm or '/parts/' in sm) and weights(sm) or 'skinned' in f and 'skinned' in str(o.get('born_on')): o['born_on']='surface of the character mesh (skinned)'; o['start_cm']=None; n['on a skin']+=1
            elif 'skinned' in str(o.get('born_on')) and sm: o['born_on']=''; o['start_mesh']=''; o['start_mesh_rigid']=sm; n['on a bone']+=1
            elif sm and '/characters/' in sm: o['start_mesh_rigid']=o['start_mesh']; o['start_mesh']=''; n['on a bone']+=1
            if not o.get('life_s') or o.get('sim_error'): del v['emitters'][m]; n['not measured']+=1
    for v in J['effects'].values():
        for o in v['emitters'].values(): sane(o,n)
    for f in [f for f in J['effects'] if ' ' in f]:
        q=J['effects'].pop(f); g=f.split(' ')[0]
        if g not in J['effects'] and g not in('anti_magic_post_debris','banish_post_debris','resurrection_post_debris','second_chance_floor_smoke_01'): J['effects'][g]=q
    print(dict(n)); builtins_keep(J); os.chdir(R+'out')
    if not os.path.exists(X+'used_tex.json'): keep(X+'used_tex.json',[])
    FOG=("out.append('E '+('%' if dist else '')+(t or 'default_pfx')","out.append('E '+('%' if dist else '&' if (d.get('pass_') or '').startswith('mode 7') else '')+(t or 'default_pfx')")
    def write(): J2=json.loads(json.dumps(J)); builtins_keep(J2); __import__('builtins').DS_ROWS=RW; RW.clear(); OW.tool('fxg_export',("for n in list(seen)+list(J['effects']):","for n in [q for q in list(seen)+list(J['effects']) if not re.match('(metal|wood|fire|energy|body|none)_(slash|stab|blunt)_',q)]:   # 100011030 is not effect 11030"),("J=json.load(open(B+'export_fx2/gameplay_fx.json',encoding='utf8'))",'J=DS_J'),('*(1 if not child else 4),6000))','*(1 if not child else 4),20000))'),FOG,("b=w[1] if w[0][:3]!='id:' else '-'","b=w[1] if w[0][:3]!='id:' else 'dmy'+w[1].split()[1] if re.match(r'dummy \\d',w[1] or '') else '-'"),("m,d in ems.items():\n        b=d.get('burst')","m,d in ems.items():\n        b=d.get('burst')"),("        d=ems[m]; r=layer(d,m,par,ems)","        d=ems[m]\n        try: r=layer(d,m,par,ems)\n        except Exception as x: r=None; print('LAYER',e,m,repr(x)[:80]) if 'NoneType' not in repr(x) else 0\n        if r is not None: DS_ROWS.setdefault(e,[]).append(m)"))
    RW={}
    keep(O+'miss_kits.json',{}); write(); shots(); keep(O+'miss.json',{}); exec(compile(text_of('miss').split("for n in ('energy_slash")[0].replace("import glob; g=glob.glob('E:/DemonsSouls/data/other/**/'+n+'.cgpr',recursive=True)",'g=DS_IDX().get(n,[])')+"\njson.dump(R,open('miss.json','w'))",'miss','exec'),{'__name__':'__main__'}); exec(compile(text_of('miss2').split("x=next(q for q in")[0],'miss2','exec'),{'__name__':'__main__'}); write()
    s=text_of('fxg_more').split('PARTS_=0')[0]; g={'__file__':R+'tools/fxg_more.py','__name__':'more'}; exec(compile(s,'fxg_more','exec'),g)
    def lamp(pre,node):
        for x in g['Pre'](prefabs()[pre][0]).T:
            for c in x[6]:
                if c[0]=='Light' and x[1]==node: return g['lamp']((0,0,0),c[2]).split()
    e=lamp('c1030_vanguard_tutorial','PointLight_LeftEye'); c=lamp('loot_level_0','core_vfx'); s=open(D+'fxg.txt',encoding='utf8').read(); i=s.index('K vanguard_eye_lamp\n'); f=lambda v:'%.4g'%v; import skydome; LM=skydome.mean('$/textures/lighting/gobos/****/loot_pickup_cubegobo.ctxr')
    new=['K vanguard_eye_lamp',' '.join(e[:9])+' 8 0 ']+sum([['K loot_core_'+n,'F g:loot_core_blue_v5 0 0 7.5','L 0 0 7.5 %s %s %s 11 0 '%(f(LM*float(c[4])),' '.join(c[5:8]),f(float(c[8])*r))] for n,r in(('wide',1),('near',.5))],[]); old=s[i:].split('\n'); print('lamps read',new[1],new[4]); s=s[:i]+'\n'.join(new+old[len(new):]); open(D+'fxg.txt','w',encoding='utf8',newline='\n').write(s)
    keep(O+'fxrows.json',RW)
    flat_tails()
def flat_tails():
    n=0
    for p in sorted(glob.glob(D+'fxg*.txt')):
        L=open(p,encoding='utf8').read().split('\n'); ch=0
        for i,l in enumerate(L):
            if l[:2]!='G ': continue
            g=l.split(' '); m=int(float(g[9])) if len(g)>9 else 0; k=m
            while k>2 and float(g[9+2*k])==float(g[7+2*k]): k-=1
            if k<m and float(g[8+2*k])>9.8: k+=1
            if k<m: L[i]=' '.join(g[:9]+[str(k)]+g[10:10+2*k]+g[10+2*m:]); ch+=1
        if ch: n+=ch; open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L))
    print('lists of births cut behind their last birth',n)
def prefabs():
    if 'idx' not in G:
        I={}
        for d,_,fs in os.walk('E:/DemonsSouls/data/other/'):
            for f in fs:
                if f.endswith('.cgpr'): I.setdefault(f[:-5],[]).append(d.replace('\\','/')+'/'+f)
        G['idx']=I
    return G['idx']
def builtins_keep(J): import builtins; builtins.DS_J=J; builtins.DS_IDX=prefabs
def shots():
    fxmap(); os.chdir(R+'out'); sys.argv=['x']; import fx2_hits2 as H; T,S,V=H.ex('weapon_hiteffects_environment.cesm'); s=open(D+'fxg.txt',encoding='utf8').read().rstrip('\n'); s='\n'.join(l for l in s.split('\n') if not re.match(r'H \w+\|b\d',l)); ids=sorted({int(l.split()[1]) for l in s.split('\n') if l.startswith('B ')}); o=lambda m,i:H.U(H.out(T,S,V,1287,dict(dmgInfo_hitMaterial=m,dmgInfo_bulletId=i,activeWeapon=0))); L=[]
    have={l.split()[1].split('|')[0] for l in s.split('\n') if l.startswith('H ')}
    for m,g in H.MAT.items():
        if m==0 or '(' in g or g not in have: continue
        d=o(m,0)
        for i in ids:
            q=o(m,i)
            if q and q!=d and q!=o(m,200): L.append('H %s|b%d %s'%(g,i,' '.join(q)))
    open(D+'fxg.txt','w',encoding='utf8',newline='\n').write(s+'\n'+'\n'.join(L)+'\n'); print(len(L),'lines',L[:2])
HAVE=("have={int(m[1])*10000+int(m[2]) for p in glob.glob(D_+c+'/**/*.uasset',recursive=True) for m in [re.search(r'a(\\d\\d)_(\\d{4})\\.uasset$',p)] if m}","have={int(m[1])*10000+int(m[2]) for k_ in EV[ch]['M'] for m in [re.match(r'a(\\d\\d)_(\\d{4})$',k_[0])] if m}")
def more():
    import ds_own as OW; fxmap(); OW.tool('fxg_more',HAVE)
def morenew():
    fxmap(); os.makedirs(O+'fxaudit',exist_ok=True); keep(O+'fxaudit/all_fx.json',{}); os.chdir(R+'out')
    open(D+'fxg_all.txt','w').write('# not yet\n')
    import fx2_eff as EF
    S0,K0,Z0=blocks(D+'fxg.txt'); ids=sorted({int(float(x)) for l in Z0 if l[:2]=='B ' for x in l.split()[2:4] if float(x)>0}); N=[(i,os.path.basename(EF.E[i])) for i in ids if str(EF.E.get(i)).endswith('.cgpr')]
    open(O+'fxaudit/named.txt','w',encoding='utf8').write(''.join('%d | - | - | %s | %s | NOT EXPORTED\n'%(i,f,f[:-5]) for i,f in N if f[:-5] not in K0 and 'g:'+f[:-5] not in S0)); print('bullets with a prefab',len(N))
    for t in('gen_more','bullet_kits','gen_bp'):
        s=text_of(t)
        if t=='gen_more': a="sys.argv=['fxg_more.py']; g="; assert a in s; s=s.replace(a,'sub(*DS_HAVE); '+a); __import__('builtins').DS_HAVE=HAVE
        print('=====',t,flush=True); sys.argv=[t+'.py']; exec(compile(s,t,'exec'),{'__name__':'__main__','__file__':O+'fxaudit/'+t+'.py'})
def blocks(p):
    S=collections.OrderedDict(); K=collections.OrderedDict(); Z=[]; cur=None
    for l in open(p,encoding='utf8').read().split('\n') if os.path.exists(p) else []:
        a=l.split(' ',1)[0]
        if a=='C': cur=S.setdefault(l.split()[1],[]); continue
        if a=='K': cur=K.setdefault(l.split()[1],[]); continue
        if cur is not None and l and a in('E','G','On','In','X','Y','Z','F','L','P','I','LO','LM','O'): cur.append(l); continue
        if l.strip(): cur=None; Z.append(l)
    return S,K,Z
SPEAR=dict(shines='015012',again_in_hand='015013',javelin='015001',landing_of_a_spear='015008',vertical_shock_wave='015002')
def tk():
    S,_,_=blocks(D+'fxg.txt'); _,K,_=blocks(O+'fxaudit/more_new.txt'); L=["# the Tower Knight's spear: clean/ds_fx.py tk"]; C5=[]; J=load(X+'gameplay_fx.json')['effects']; P=prefabs()
    s=text_of('fxg_more').split('PARTS_=0')[0]; g={'__file__':R+'tools/fxg_more.py','__name__':'more'}; exec(compile(s,'fxg_more','exec'),g)
    def lamps(f):
        if f not in P: return []
        q=g['Pre'](P[f][0]); return [l for i in ([i for i in q.kids[-1] if i not in q.zero] if -1 in q.kids else [0]) for b,o,r,d,fx,li in q.parts(i) for x in li for l in [g['lamp'](o,x)] if l]
    for f in sorted(J):
        if not f.startswith('creature_kings_shield') or not f[-6:] in SPEAR.values(): continue
        n=f[-6:]; q=S.get('g:'+f)
        if not q: print('no set',f); continue
        for m in([n,n+'g'] if n=='015008' else [n]): L+=['C g:'+m]+q; kit=next((v for k,v in K.items() if k.endswith(f) or any(x.split()[1]=='g:'+f for x in v if x[0]=='F')),['F g:%s 0 0 0'%f]); L+=['K '+m]+[x.replace('g:'+f+' ','g:'+m+' ') for x in kit]+([] if any(x[0]=='L' for x in kit) else lamps(f))
    import caws_events as CE
    for (cf,_),ev in CE.events('c5010_towerknight')[2].items():
        m=re.match(r'a(\d\d)_(\d{4})$',cf)
        for e in ev:
            if m and e[1]=='RightWeaponRender': L.append('hide c5010 %d %g %g c5010_arms_mat1'%(int(m[1])*10000+int(m[2]),round(e[0],4),round(e[0]+(e[3].get('2d49c7d4') or 0),4))); print(L[-1])
    open(D+'fxg_tk.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'lines')
def _ondragon():
    V=machine(); os.chdir(R+'out'); sys.argv=['x']; import fx2_dragon as DR
    if not getattr(DR,'_native',0):
        DR._native=1; s0,p0=DR.sampler,DR.prep
        def sampler(n):
            if G.get('empty'): return lambda q:[.5]*4
            k='s '+n
            if k not in G: f=s0(n); f.solid=DR.vol(n); G[k]=f
            return G[k]
        def prep(e,T,seed): q=p0(e,T,seed); return dict(q,field=q['tex']) if 'tex' in q and DR.EFF[0] in DR.IM else q
        DR.sampler,DR.prep=sampler,prep
    return V,DR
def _dragon(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        V,DR=_ondragon()
        try:
            f,i,n,o=DR.work(a)
            if f in DR.FI and not (o.get('samples') or [0,0])[1]:
                G['empty']=True
                try: q=DR.work(a)[3]
                finally: G['empty']=False
                if (q.get('samples') or [0,0])[1]: o=dict(q,measured_without_the_level=True)
            return f,i,o,''
        except Exception as x: return a[0],a[1],None,repr(x)[:200]
def dragon():
    machine(); os.chdir(R+'out'); sys.argv=['x']; import fx2_dragon as DR; J={}; jobs=[(f,e['i']) for f in [*DR.FI,*DR.IM] for e in DR.emitters(f)]
    for f,i,o,w in pool(_dragon,jobs,'the breath'):
        if o is None: print('not measured',f,i,w); continue
        o.pop('index',None); o.pop('parents',None); J.setdefault(f,{})[i]=slim(o)
    for f in J:
        E=DR.emitters(f); N=names_of(E); J[f]=dict(emitters={n:J[f][e['i']] for e,n in zip(E,N) if e['i'] in J[f]})
        for n,o in J[f]['emitters'].items():
            if f in DR.FI and o.get('born_only_if'): o['start_cm']=None
            print(f,n,'samples',o.get('samples'),'life',(o.get('life_s') or {}).get('mean'))
    keep(X+'dragon_real.json',J)
def _chance(V,IP,e):
    p=e['prog']+'_1'; f=IP.ST['f']; IP.use(f,min((t for t in IP.ST['times'] if any(q and IP.COND['smoke'](q) for q in IP.ST['snaps'][t])),key=lambda t:abs(t-IP.ST['breath_s']-.5)),0.,IP.COND['smoke']); IP.DR.cfg=IP.cfg_for(e); V.HEAR.add(p); S=collections.defaultdict(list); C=V.trace(p)
    fl=lambda x:struct.unpack('<f',struct.pack('<I',x))[0]
    for s in range(1,80):
        V.LOG.clear()
        try: IP.DR.spawn(e,IP.T0S+IP.ST['tau'],{'u':.5,'start':int(IP.T0S*1000),'par':IP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':IP.CAM,'frac':(s*.618)%1},s*7+3,(s*37)%64)
        except Exception as x: S['error'].append(repr(x)[:100]); continue
        for z in V.LOG:
            if z[0] in C: S[z[0]].append((fl(z[2]),fl(z[3]),z[4]))
    S.pop('error',0)
    V.HEAR.discard(p); H=[k for k,L in S.items() if len(L)>20 and any(all(x[k]==1. and -.5<=x[1-k]<=499.5 for x in L) and max(x[1-k] for x in L)>250 and len({x[1-k] for x in L})>10 for k in(0,1))]
    print('smoke: the test of chance',H,[(k,len(S[k]),S[k][:3]) for k in H],flush=True); assert len(H)==1,('no single test of chance',H); V.ARM[0]=p; V.FL[H[0]]=1
def _ground(f):
    import io,contextlib; b=io.StringIO()
    with contextlib.redirect_stdout(b):
        try:
            V,DR=_ondragon()
            if 'fx2_impact' not in sys.modules:
                q=types.ModuleType('fx2_impact'); q.__file__=O+'fx2_impact.py'; sys.modules['fx2_impact']=q; t=text_of('fx2_impact'); a="FF.arm3(e['prog']+'_1'); FF.FL[CHANCE[e['name']][0]]=1"; assert a in t; q.DS_PASS=lambda e:_chance(V,q,e); exec(compile(t.replace(a,'DS_PASS(e)'),'fx2_impact','exec'),q.__dict__)
            IP=sys.modules['fx2_impact']; V.FL.clear(); V.ARM[0]=''; return f,IP.measure(f),b.getvalue()
        except Exception:
            import traceback; return f,None,b.getvalue()+traceback.format_exc()
def impact():
    V,DR=_ondragon(); J={}
    for f,o,w in pool(_ground,list(DR.IM),'the ground fires'):
        print('=====',f); print(w)
        if o: J[f]=slim(o)
    assert len(J)==len(DR.IM),'a ground fire could not be measured'
    keep(X+'dragon_ground.json',J); side('write_all'); import fx_world as FW; WA,ns=FW.writer(); IP=types.ModuleType('fx2_impact_w'); IP.__file__=O+'fx2_impact.py'; t=text_of('fx2_impact'); a="json.load(open(B+'export_fx2/dragon_fx.json',encoding='utf8'))['effects']"; assert a in t; IP.DS_REAL=load(X+'dragon_real.json',{})
    exec(compile(t.replace(a,'DS_REAL'),'fx2_impact','exec'),IP.__dict__); IP.fxg_helpers=lambda: (ns.update(tex=set()),ns)[1]; L=[]
    for o in J.values(): q=o['emitters']['smoke']; q.pop('fixed_plane',None); q['faces_camera']=1.
    for k in('_bol_2_',''):
        Q={f:o for f,o in J.items() if ('_bol_2_' in f)==bool(k)}; IP.OUTT=O+'impact_live.txt'; IP.write_fxg(Q); M=[l for l in open(IP.OUTT,encoding='utf8').read().split('\n') if l.strip()]
        for i,l in enumerate(M):
            w=l.split(' ')
            if w[0]=='E' and w[1]=='default_pfx' and w[5]=='1' and M[i+1].startswith('G ') and M[i+1].split(' ')[3]=='0': q=M[i+1].split(' '); q[3]='1'; M[i+1]=' '.join(q)
        L=_passing(M)+L
    n=collections.Counter(); c=''
    for l in L:
        w=l.split(' '); c=w[1] if w[0]=='C' else c
        if w[0]=='E' and any(float(x)>0 for x in w[45:47]+w[52:54]): n[c]+=1
    print('layers that show something',dict(n)); assert len(n)==len(J) and min(n.values())>2,'a ground fire shows nothing'
    open(D+'fxg_impact.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
BLAZE=('damage_edge','flare_fog','flare_ultralow')
def _passing(L,T=.25):
    L=list(L)
    for i,l in enumerate(L):
        if not l.startswith('E storm_ruler_cloud_bits'): continue
        j=next(k for k in range(i-1,-1,-1) if L[k].startswith('E ')); w=L[j].split(' '); old=float(w[8]); g=next(k for k in range(i+1,len(L)) if L[k].startswith('G ')); v=L[g].split(' ')
        z=l.split(' '); z[7]='%g'%min(float(z[7]),2000); L[i]=' '.join(z)
        if old>T: w[8]=w[9]='%g'%T; v[1]='%.4g'%(float(v[1])*old/T)
        z=L[i].split(' '); w[14],w[15],z[14],z[15]='0','8','0','12'; L[i],L[j],L[g]=' '.join(z),' '.join(w),' '.join(v)
    return L
def _blaze(f):
    import io,contextlib,numpy as np; b=io.StringIO()
    with contextlib.redirect_stdout(b):
        try:
            V,DR=_ondragon(); import fx2_place as FP; fl=FP.fl; old=DR.cfg; clip,a,z,_=DR.FI[f]; O={}
            def at(t): H,I,W,L=DR.scene(clip,t); return dict(at=H,R=DR.look(I-H),wind=W,imp=I,light=L)
            for name in BLAZE:
                E=DR.arm(f); e=next((x for x in E if x['name'].strip()==name),None); pe=next((x for x in E if x['name'].strip()=='flare_parent'),None); A=[]; n=nb=pt=pg=0
                if e is None or pe is None: continue
                for q in range(48):
                    t0=a+min(1.,(z-a)*.6); t=t0+(z-.05-t0)*(q+.5)/48; ag=((q*.618)%1)*min(.95,t-a)+.02; C0,C1,C2=at(max(a,t-ag)),at(t),at(max(a,t-.25)); go=C1['wind']-C2['wind']; go[1]=0; g=np.linalg.norm(go); go=go/g if g>.05 else np.array([0,0,1.]); side=np.array([go[2],0,-go[0]]); P=None; DR.cfg=lambda s,C=C0:C; FP.env(pe)
                    for k in range(40):
                        pt+=1; T={'u':.5,'start':int(20000-1000*(z-a)),'par':FP.par(pe),'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':0.}
                        try: m,r=DR.SP0(pe,20.-ag,DR.prep(pe,T,1),1+k,(k*37)%64); P=DR.PS0(r)
                        except Exception: P=None
                        if P and fl(P.get(32,0))>0: break
                        P=None
                    if not P: continue
                    pg+=1; DR.PARENT.clear(); [DR.PARENT.__setitem__((f,s),dict(P)) for s in range(DR.PN)]; DR.PARENT[f]=True; DR.cfg=lambda s,C=C1:C; FP.env(e); W=C0['wind']
                    for s in range(1,60):
                        n+=1; T={'u':.5,'start':int(20000-1000*(t-a)),'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':(s*37)%4500,'cam':20.,'frac':(s*.618)%1}
                        try: m,r=DR.SP0(e,20.,DR.prep(e,T,s),s+q*1000,(s*37)%64); K=DR.PS0(r)
                        except Exception: continue
                        if not K or not fl(K.get(32,0))>0: continue
                        nb+=1; d=np.array([fl(K[o]) for o in(0,4,8)])-W; v=np.array([fl(K.get(o,0)) for o in(16,20,24)])
                        if abs(d[1])<4 and np.isfinite(d).all() and np.isfinite(v).all(): A.append([d@side,d@go,d[1],v@side,v@go,v[1],fl(K[32]),q,d[0],d[2],v[0],v[1],v[2]])
                W_=None
                if len(A)>=20:
                    U=np.array(A); ok=np.zeros(len(U),bool); lo=np.zeros(len(U))
                    for q_ in np.unique(U[:,7]):
                        i_=np.where(U[:,7]==q_)[0]
                        if len(i_)<8: continue
                        X_=np.c_[U[i_,8],U[i_,9],np.ones(len(i_))]; h_=U[i_,2]; g_=np.ones(len(i_),bool)
                        for _ in range(3): c_=np.linalg.lstsq(X_[g_],h_[g_],rcond=None)[0]; e_=h_-X_@c_; g_=np.abs(e_)<max(.15,2.5*np.median(np.abs(e_[g_])))
                        lo[i_]=e_; ok[i_]=np.abs(e_)<.6
                    U[:,2]=lo; A=U[ok].tolist(); V_=U[ok][:,10:13]; V_=V_/np.maximum(1e-9,np.linalg.norm(V_,axis=1,keepdims=True)); W_=[[float(x[0]),float(x[2]),float(x[1])] for x in V_[::max(1,len(V_)//24)][:24]]
                O[name]=dict(tries=n,born=len(A),share=round(nb/max(1,n),4),parents=round(pg/max(1,pt),4),**({} if len(A)<20 else dict(p=np.percentile(np.array(A)[:,:7]*([100]*6+[1]),[2,10,50,90,98],axis=0).round(4).tolist(),**(dict(ways=W_) if W_ else {}))))
            DR.cfg=old; return f,O,b.getvalue()
        except Exception:
            import traceback; return f,None,b.getvalue()+traceback.format_exc()
def _tworows(p):
    h=lambda t: __import__('functools').reduce(lambda a,c:((a^c)*0x100000001b3)&0xffffffffffffffff,t.encode('utf8'),0xcbf29ce484222325); c=''; H={}
    for l in open(p,encoding='utf8').read().split('\n'):
        w=l.split()
        if w[:1]==['C']: c=w[1]
        elif w[:1]==['E'] and len(w)>46: H.setdefault((c,w[1]),'%016x'%h('|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])])))
    return H
def blaze(d=None):
    d=d or D; V,DR=_ondragon(); M={}
    for f,o,w in pool(_blaze,list(DR.FI),'the blaze under the breath'):
        if not o or any('p' not in o.get(n,{}) for n in BLAZE): print('no blaze',f,w[-900:]); continue
        M[f]=o
    assert len(M)>=len(DR.FI)-1 and sum('_bridge' in f for f in M)==sum('_bridge' in f for f in DR.FI),'the blaze under a breath could not be measured'
    rd=lambda n:open(d+n,encoding='utf8').read().split('\n'); G={}; c=''
    for l in rd('fxg.txt'):
        w=l.split(' ')
        if w[0]=='C': c=w[1][2:] if w[1][2:] in M else ''
        elif c and w[0]=='E': G.setdefault(c,[]).append([l])
        elif c and l.strip(): G[c][-1].append(l)
    h=lambda t: __import__('functools').reduce(lambda a,c:((a^c)*0x100000001b3)&0xffffffffffffffff,t.encode('utf8'),0xcbf29ce484222325); key=lambda c,w:'%016x'%h('|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])])); L=[]; H={}; W=[]; TW={}
    for f in sorted(M):
        n=f+'_blaze'; L.append('C g:'+n); assert len(G[f])>=3 and 'fire01' in G[f][-3][0] and all('smoke_wispy' in g[0] for g in G[f][-2:]),f
        for k,(name,g) in enumerate(zip(BLAZE,G[f][-3:])):
            Y=M[f][name].get('ways')
            w=g[0].split(' '); a=key('g:'+f,w); P=M[f][name]['p']
            for i in range(6): lo,hi=P[1][i],P[3][i]; m,r=(lo+hi)/2,(hi-lo)/1.6; w[10+2*i]='%.4g'%(m-r); w[11+2*i]='%.4g'%(m+r)
            H[a]=key('g:'+n,w); sh=M[f][name].get('share',1); w[7]='%d'%max(1,math.ceil(float(w[7])*sh)); g=[g[0]]+[fewer(x,sh) for x in g[1:]]; L+=[' '.join(w)]+(['S'] if Y else [])+g[1:]; TW.update({H[a]:' '.join(['T',H[a],'2' if k==0 else '5','0' if k==0 else '1','0','1','0','0 0 0',str(len(Y))]+['0 0 0 %.4g %.4g %.4g'%tuple(y) for y in Y])} if Y else {}); W.append('W %s %d %s 2 0 0'%(n,k,w[1].lstrip('&')))
    def put(n,T):
        while T and not T[-1].strip(): T.pop()
        open(d+n,'w',encoding='utf8',newline='\n').write('\n'.join(T)+'\n')
    T=[]; on=True
    for l in _passing(rd('fxg_impact.txt')):
        if l[:2] in('C ','K '): on=not l.rstrip().endswith('_blaze')
        if on: T.append(l)
    while T and not T[-1].strip(): T.pop()
    put('fxg_impact.txt',T+L); put('fxframe.txt',[l for l in rd('fxframe.txt') if not re.match(r'W \S+_blaze ',l)]+W)
    for n in('fxlit.txt','fxtwo.txt','fxturn.txt'):
        T=rd(n); new=set(H.values()); T=[l for l in T if l.split(' ')[1:2]!=[] and l.split(' ')[1] not in new or not l.strip()]; put(n,[l for l in T if l.strip()]+[' '.join([l.split(' ')[0],H[l.split(' ')[1]]]+l.split(' ')[2:]) for l in T if len(l.split(' '))>2 and l.split(' ')[1] in H and not(n=='fxturn.txt' and H[l.split(' ')[1]] in TW)]+(list(TW.values()) if n=='fxturn.txt' else []))
    os.path.exists(d+'fxg_scene.txt') and spray(d); print('shares',{f:{k:(v['share'],v['parents']) for k,v in o.items()} for f,o in M.items()}); print('blazes',len(M),'layers',len(W),{f:round(o['damage_edge']['born']/o['damage_edge']['tries'],2) for f,o in M.items()})
def fewer(l,sh):
    v=l.split()
    if v[:2]!=['G','0'] or len(v)<11: return l
    for i in range(11,10+2*int(float(v[9])),2): v[i]='%.4g'%(float(v[i])*sh)
    return ' '.join(v)
def spray(d=None):
    d=d or D; rd=lambda n:open(d+n,encoding='utf8').read().split('\n'); G={}; c=''; n=0; H={}
    key=lambda c,w:'%016x'%__import__('functools').reduce(lambda a,q:((a^q)*0x100000001b3)&0xffffffffffffffff,'|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]).encode('utf8'),0xcbf29ce484222325)
    for l in rd('fxg.txt'):
        w=l.split(' ')
        if w[0]=='C': c=w[1]
        elif w[0]=='E' and re.match('g:(red|blue)_dragon_fire_',c) and w[1]=='2x2_waterfall_noise01_pfx': G.setdefault(c,{})[w[7]]=w
    T=rd('fxg_scene.txt'); c=''
    for i,l in enumerate(T):
        w=l.split(' ')
        if w[0]=='C': c=w[1]
        elif w[0]=='E' and re.match('g:scene_(red|blue)_dragon_fire_',c) and w[1]=='2x2_waterfall_noise01_pfx':
            q=G.get('g:'+c[8:],{}).get(w[7])
            if q and max(abs(float(x)) for x in w[10:16])>5000: T[i]=' '.join(q); H[key(c,q)]=(key('g:'+c[8:],q),key(c,w)); n+=1
    open(d+'fxg_scene.txt','w',encoding='utf8',newline='\n').write('\n'.join(T))
    for f in('fxlit.txt','fxtwo.txt','fxturn.txt'):
        L=[l for l in rd(f) if l.strip()]; R={l.split(' ')[1]:l for l in L if len(l.split(' '))>2}; N=[]
        for k,(a,b) in H.items():
            if f=='fxturn.txt': N.append('T %s 5 1 0 1 0 0 0 0 0'%k)
            elif a in R or b in R: v=R.get(a,R.get(b)).split(' '); v[1]=k; N.append(' '.join(v))
        open(d+f,'w',encoding='utf8',newline='\n').write('\n'.join([l for l in L if len(l.split(' '))<3 or l.split(' ')[1] not in H]+N)+'\n')
    print('streaks put back into the breath',n)
def dragonfire():
    f='red_dragon_impact_resting'; A=_tworows(D+'fxg_impact.txt'); T=[l for l in open(D+'fxtwo.txt',encoding='utf8').read().split('\n')]; V,DR=_ondragon(); sim(*DR.IM); os.path.exists(X+'drawn_share.json') or keep(X+'drawn_share.json',{}); i=next(e['i'] for e in DR.emitters(f) if e['name'].strip()=='distortion'); q=_dragon((f,i)); assert q[2] and (q[2].get('samples') or [0,0])[1],('the shimmer over the fire',q[3])
    q[2].pop('index',None); q[2].pop('parents',None); keep(X+'dragon_real.json',{f:dict(emitters=dict(distortion=slim(q[2])))}); impact(); B=_tworows(D+'fxg_impact.txt'); R={l.split()[1]:l for l in T if l.startswith('W ')}; N=[]
    for k,b in B.items():
        a=A.get(k)
        if a in R and b not in R: w=R[a].split(' '); w[1]=b; N.append(' '.join(w))
    while T and not T[-1].strip(): T.pop()
    open(D+'fxtwo.txt','w',encoding='utf8',newline='\n').write('\n'.join(T+N)+'\n'); print('rows of the shimmer',len(N))
def allkits():
    fxmap(); open(O+'fxaudit/fx_layers.txt','w').write('# the layers stand in fxg.txt\n'); s=text_of('assemble'); sys.argv=['x']; exec(compile(s,'assemble','exec'),{'__name__':'__main__','__file__':O+'fxaudit/assemble.py'})
def used():
    U=set()
    for f in('fxg.txt','fxmore.txt','fxg_all.txt','fxg_tk.txt','fxg_magic.txt','fxg_blood.txt','fxg_shake.txt'):
        for l in open(D+f,encoding='utf8') if os.path.exists(D+f) else []:
            w=l.split()
            if not w: continue
            if w[0]=='F': U.add(w[1][2:])
            elif w[0] in('clip','V') and len(w)>4: U.add(w[4])
            elif w[0]=='gen' and len(w)>13: U.add(w[13])
            elif w[0]=='goods' and len(w)>3: U.add(w[3])
    return U
def wire():
    fxmap(); os.makedirs(O+'fxwire',exist_ok=True); os.makedirs(O+'bak_fight',exist_ok=True); keep(O+'fxwire/fx_new.json',{}); os.environ['FXWIRE_LIVE']='1'; import types as TY
    for f in os.listdir(O+'fxwire'):
        if f.startswith('trig_') or f=='more_wire.txt': os.remove(O+'fxwire/'+f)
    for t in('fxwire_scan','fxwire_more','fxwire_write','fxtrig_clip','fxtrig_hits','fxwire_write'):
        print('=====',t,flush=True); s=text_of(t); sys.argv=[t+'.py']
        for a,b in WIRE.get(t,()): assert a in s,(t,a[:70]); s=s.replace(a,b)
        exec(compile(s,t,'exec'),{'__name__':'__main__','__file__':R+'tools/'+t+'.py'})
    nothing_to_see()
def nothing_to_see(f=None):
    f=f or D+'fxg_all.txt'; J=load(X+'gameplay_fx.json')['effects']; known={k[2:] for k in blocks(D+'fxg.txt')[0] if k[:2]=='g:'}
    no={n for n,v in J.items() if n not in known and all(str(o.get('pass_','')).startswith('water height field') for o in v.get('emitters',{}).values())}; L=open(f,encoding='utf8').read().split('\n'); out=[l for l in L if l.startswith(('gen ','wear ')) and l.split()[-1] in no]
    if out: open(f,'w',encoding='utf8',newline='\n').write('\n'.join(l for l in L if l not in set(out)))
    print('effects without a picture taken off their bodies',len(out),sorted({l.split()[-1] for l in out}))
WIRE=dict(fxtrig_clip=(("if str(x.get('track')).startswith('CP11Stay'): continue","if str(x.get('track')).startswith('CP11Stay') and ('Erase' in str(x.get('track')) or c=='c5001'): continue"),("    return {int(m[1]) * 10000 + int(m[2]) for p in glob.glob(d + '/**/*.uasset'","    return type('All',(),dict(__contains__=lambda s,k: True))()\n    return {int(m[1]) * 10000 + int(m[2]) for p in glob.glob(d + '/**/*.uasset'"),
    ("CHDIR = {os.path.basename(p)[:5]","WANT = {k for k in WANT if not re.match('footstep|foot_|physmat|stepattack|stomp|fp_|blood|axis_finder|knee_dust|body_dust_burst_(?:med|lg|xl)_01$', k)}\nCHDIR = {os.path.basename(p)[:5]"),),fxwire_scan=(("HAVE,_=HV.have_words()","HAVE=DS_USED()"),),fxwire_more=(("os.path.isdir(B+'NexusUE/Content/Ds/'+c)","True"),("sys.argv=['fxg_more.py']; g=","sub(*DS_HAVE); sys.argv=['fxg_more.py']; g=")),fxtrig_hits=(("g = glob.glob('E:/DemonsSouls/data/other/**/' + n + '.cgpr', recursive=True)","g = DS_IDX().get(n, [])"),),fxwire_write=(("B+'NexusUE/Source/NexusUE/DsField.cpp'","B+'clean/rules/fx_named.txt'"),("spec=importlib.util.spec_from_file_location('fxaudit_write_all',O+'fxaudit/write_all.py'); WA=importlib.util.module_from_spec(spec); spec.loader.exec_module(WA)","WA=None"),("ns=helpers(20000); L=","ns={'tex':set()}; _SETS=DS_SETS(); L="),("x=WA.effect(ns,e,json.loads(json.dumps(f)),skip=skip)","x='g:'+e in _SETS"),("if x: L+=x; made.add(e)","if x: made.add(e)"),("tex=sorted(ns['tex'])","tex=[]")))
__import__('builtins').DS_IDX=lambda: prefabs(); __import__('builtins').DS_HAVE=HAVE; __import__('builtins').DS_USED=lambda: used(); __import__('builtins').DS_SETS=lambda: set(blocks(D+'fxg.txt')[0])
def magic():
    import ds_own as OW; machine(); sys.argv=['x']; OW.tool('fx_tint'); OW.tool('fxg_magic')
def blood():
    import ds_own as OW; fxmap(); os.chdir(R+'out'); s=text_of('linkdelay'); sys.argv=['linkdelay.py',O+'_ld_particles.txt','E:/DemonsSouls/data/other/particles/**/*.cgpr']; exec(compile(s,'linkdelay','exec'),{'__name__':'__main__'}); OW.tool('blood_clips'); OW.tool('shake_clips')
def rain():
    machine(); import fx2_png as PN; from PIL import Image; os.makedirs(O+'fxmiss/tex',exist_ok=True); os.chdir(R+'out'); t=text_of('fxrain_sim'); a=t.index('W=\'environment/water/_cmn/\''); b=t.index("import fx2_map as MP",0); s='import sys,os,json,re,struct\nOPEN=[1.0]\nimport fx2_map as MP\n'+t[a:].replace("patch(G) if fx2_run.prog.__globals__.get('G') is G else None\npatch(FE) \n",''); s=s[:s.index("if __name__=='__main__':")]
    g={'__name__':'rain'}; exec(compile(s,'fxrain_sim','exec'),g); J=load(X+'gameplay_fx.json')['effects']; F=('camera_rain_level1','camera_rain_level2','camera_rain_level3','camera_rain_valley','vfx_rain_sim'); Q=[g['one']((f,e['i'],160)) for f in F for e in g['emitters'](f)]; keep(O+'fxmiss/rain.json',Q)
    rate=lambda o:(lambda r:(r.get('mean') if isinstance(r,dict) else r) or 0)(o.get('rate_per_s')); RATE={f:tuple(rate(o) for o in J[f]['emitters'].values()) for f in F[:4]}; print(RATE); s=text_of('fxrain_write'); i=s.index('RATE={'); s=s[:i]+'RATE=%r\n'%RATE+s[s.index('\n',i)+1:]
    DD='E:/DemonsSouls/data/textures_dds/'; IX={}
    for r,_,fs in os.walk(DD+'particles'):
        for f in fs: IX.setdefault(f,r.replace('\\','/')+'/'+f)
    import io, numpy as np
    def im(n,s=1024):
        b=bytearray(open(IX[n+'.dds'],'rb').read()); b[128]={72:71,75:74,78:77,99:98}.get(b[128],b[128]); q=Image.open(io.BytesIO(bytes(b))); q.load(); return np.asarray(q.convert('RGBA').resize((s,s)),np.float32)/255
    i=s.index('def im(n,s=1024)'); s=s[:i]+'im=IM_\n'+s[s.index('\n',i)+1:]; os.environ['LIVE']='1'; os.makedirs(O+'bak_fight/fxw',exist_ok=True); sys.argv=['x']; exec(compile(s,'fxrain_write','exec'),{'__name__':'__main__','IM_':im})
def _caws(n):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        fxmap(); import caws_events as CE
        try: return n,CE.events(n),''
        except Exception as x: return n,None,repr(x)[:100]
def caws():
    import pickle; RP={}; os.makedirs(O+'caws',exist_ok=True); C=sorted(x for x in os.listdir('E:/DemonsSouls/data/other/characters/') if re.match(r'c\d{4}',x)); n=0
    for c,e,w in pool(_caws,C,'clip events'):
        if e is None: print('no events',c,w); continue
        pickle.dump(e,open(O+'caws/%s.pkl'%c,'wb')); n+=1; RP[c]=dict(M=e[2])
    os.makedirs(O+'next/clips',exist_ok=True); pickle.dump(RP,open(O+'next/clips/right.pkl','wb'))
    print(n,'creatures')
def side(m):
    if m not in sys.modules: q=types.ModuleType(m); q.__file__=O+m+'.py'; sys.modules[m]=q; exec(compile(text_of(m),m,'exec'),q.__dict__)
    return sys.modules[m]
def times():
    import ds_own as OW, traceback; machine(); os.chdir(R+'out')
    def do(t,*argv,cuts=()):
        print('=====',t,flush=True)
        try: OW.tool(t,*cuts,argv=argv)
        except Exception as x: print('FAILED',t,repr(x)[:200]); traceback.print_exc()
    for f in('fxmore.txt','fxg_all.txt'):
        s=open(D+f,encoding='utf8').read(); q=re.sub(r'(?m)^((?:clip|V) \S+ \S+ \S+ \S+ \w+)_tgt\b',r'\1',s)
        if q!=s: open(D+f,'w',encoding='utf8',newline='\n').write(q)
    do('gen_delay','live'); do('lamp_time','live')
    for m in('surplus','doubles'):
        try: side(m)
        except Exception as x: print('helper',m,repr(x)[:160])
    keep(X+'world.json',{}) if not os.path.exists(X+'world.json') else None; do('clip_frames'); side('write_all')
    class P2:
        def __init__(s,*a,**k): pass
        def __enter__(s): return s
        def __exit__(s,*a): return False
        def imap_unordered(s,f,j,c=1): return pool(_call,[('fx_world','run',x) for x in j],'world',2)
    __import__('builtins').DS_POOL2=P2; do('fx_world',cuts=(('import multiprocessing as mp','import types; mp=types.SimpleNamespace(Pool=DS_POOL2)'),)); do('clip_frames'); do('stay_rows','live',cuts=(('import fxtrig_clip as FT; E=FT.EF.E','import fx2_eff as FE; E=FE.E'),("                    if not old: n['message without","                    if not old and not any(l.split()[:1]==['gen'] and l.split()[2]==a for l in T): n['message without")))
    lone_stays()
    ours()
def ours(d=None):
    n=collections.Counter()
    for f in('fxg_all.txt','fxmore.txt','fxg.txt'):
        f=(d or D)+f; L=open(f,encoding='utf8').read().split('\n') if os.path.exists(f) else []; q=[]
        for l in L:
            if re.match(r'(V|clip) .* axis_finder( |$)',l): n['marker']+=1; continue
            if re.match(r'say c4000 \d+ \S+ \S+ true_allant_death_vfx ',l): n['death told twice']+=1; continue
            if re.match(r'clip knight \d+ \S+ (more_)?item_use_soul_\w+ \w+ \S+$',l): l+=' kill'; n['ends with its event']+=1
            m=re.sub(r'^(clip c2070 .* )c2070_cloth( )',r'\1spine1\2',l); n['point']+=m!=l; q.append(m)
        if q!=L: open(f,'w',encoding='utf8',newline='\n').write('\n'.join(q))
    print('own corrections',dict(n))
def lone_stays():
    import pickle; K=set()
    for p in glob.glob(O+'caws/*.pkl'):
        q=pickle.load(open(p,'rb')); c=os.path.basename(p)[:5]
        for (clip,_),ev in (q[2] if isinstance(q,tuple) else q).items():
            m=re.match(r'a(\d\d)_(\d{4})$',clip)
            for e in ev:
                if m and int(m[2])<1000 and len(e)>3 and isinstance(e[3],dict) and str(e[3].get('track')).startswith('CP11Stay') and any(str(a).startswith('id:') for a,b in e[2]): K.add((c,int(m[1])*10000+int(m[2]),round(e[0],4)))
    f=D+'fxg_all.txt'; L=open(f,encoding='utf8').read().split('\n'); out=[]; no=[]
    B=[i for i,l in enumerate(L) if l.startswith('# clip events of the original for effects the port had no trigger for')]; lo=B[0] if B else len(L)
    for i,l in enumerate(L):
        w=l.split(); (no if i>lo and w[:1]==['clip'] and (w[1],int(w[2]),round(float(w[3]),4)) in K else out).append(l)
    print('lasting effects without a place left out:',no[:12],len(no)); open(f,'w',encoding='utf8',newline='\n').write('\n'.join(out))
def spells():
    import ds_own as OW; machine(); flat_tails(); OW.tool('spells_use'); OW.tool('spell_ends',argv=['live'])
def scene():
    import ds_own as OW; machine(); J=load(X+'gameplay_fx.json')['effects']; P=load(O+'fxtrig/place_lv.json'); S={k:v for k,v in J.items() if re.match('o212[012]_ball',k)}
    for c,v in P['configs'].items():
        if re.match('m02_01_flowerpots|m02_01_sec02_tower01_model_._fire',v['fx']):
            E=P['effects'][v['fx']]['emitters']; S['lit_'+c]=dict(file=P['effects'][v['fx']]['file'],emitters={n:{**b,**(v['emitters'].get(n) or {})} for n,b in E.items()})
    n=collections.Counter(); DR={k:v for k,v in J.items() if re.match('red_dragon_(fire|impact)_',k)}; DR.update(load(X+'dragon_real.json',{}))
    for q in(S,DR):
        for v in q.values():
            for m,o in list(v['emitters'].items()):
                sane(o,n)
                if not o.get('life_s') or o.get('sim_error'): del v['emitters'][m]
    keep(X+'scene_fx.json',dict(effects=S)); keep(X+'dragon_fx.json',dict(effects=DR)); print(len(S),'sets of the scenes',dict(n)); keep_={p:open(p,'rb').read() for p in glob.glob(D+'scene_*.txt')}; OW.tool('scene_export')
    for p,b in keep_.items(): open(p,'wb').write(b)
    P=set()
    for p in glob.glob(D+'scene_*.txt'): P|={(w[1],w[5][6:]) for w in map(str.split,open(p,encoding='utf8')) if len(w)>5 and w[0]=='A' and w[5].startswith('scene_')}
    W_={f:open(D+f,encoding='utf8').read().split('\n') for f in('fxmore.txt','fxg_all.txt')}; G_={w[2]:w[1] for L in W_.values() for w in map(str.split,L) if len(w)>2 and w[0]=='wear'}
    for f,L in W_.items():
        q=[l for l in L if not(l.startswith('gen ') and (G_.get(l.split()[1]),l.split()[-1]) in P)]
        if len(q)<len(L): print('breaths the scene plays itself, taken out of',f,len(L)-len(q)); open(D+f,'w',encoding='utf8',newline='\n').write('\n'.join(q))
def _call(a):
    import importlib,contextlib
    with contextlib.redirect_stdout(quiet): machine(); os.chdir(R+'out'); sys.argv=['x']; m=importlib.import_module(a[0]); S=sys.modules['fx2_sim']; [setattr(m,k,getattr(S,k)) for k in('spawn','track') if hasattr(m,k)]; return getattr(m,a[1])(a[2])
def pools(mod):
    class P:
        def __init__(s,*a,**k): pass
        def __enter__(s): return s
        def __exit__(s,*a): return False
        def imap_unordered(s,f,j,chunksize=1): return pool(_call,[(mod,f.__name__,x) for x in j],mod,8)
    return P
def script(t,*cuts,argv=('x',)):
    s=text_of(t)
    for a,b in cuts: assert a in s,(t,a[:70]); s=s.replace(a,b)
    print('=====',t,flush=True); sys.argv=list(argv); os.chdir(R+'out'); exec(compile(s,t,'exec'),{'__name__':'__main__','__file__':O+t+'.py'})
def bosslights():
    os.chdir(R+'out'); import clip_links as CL, math, numpy as np; g=lampcode(); L=['# >>> lights of the dying bosses (clean/ds_fx.py bosslights)']; CR='../cp11/characters/_cmn/'
    def keys(v,t,n=8):
        f=CL.curve(v); K=f.keys; T=sorted({round(a[0]+(b[0]-a[0])*k/n,4) for a,b in zip(K,K[1:]) for k in range(n if abs(a[1]-b[1])>1e-4 else 1)}|{K[-1][0]}); return [(x,f(x)) for x in T]
    num=lambda K: '%d '%len(K)+' '.join('%.4g %.4g'%k for k in K)
    def find(e,t):
        if isinstance(e,dict):
            if e.get('_t')==t: return e
            for v in e.values():
                q=find(v,t)
                if q: return q
    def light(c): return next((v for a,b,v in c if a=='Light' and b=='Point'),None)
    for w,p,n in(('vanguard_death_light','c1030_vanguard_tutorial','vanguard_tutorial_death_light'),('vanguard_shrine_death_light','c1030_vanguard_shrine','vanguard_tutorial_death_light'),('phalanx_death_light','c5001_phalanx','phalanx_death_light')):
        K=CL.Rooms(CR+p+'.cgpr'); x=next((x for T in K.T.values() for x in T if x.n==n),None); c=K.comp(x) if x else []; l=light(c)
        if not l: print('no light',w); continue
        r=g['lamp']((0,0,0),l).split(' '); f=find(l['#fda8fc66'].get('BrightnessEvaluator'),'#92a21dc1'); L+=['K '+w,' '.join(r[:10])+' '+num(keys(f['#a6d90da4'],0,4))]
        o=next((find((v.get('#0faed9f7') or {}) if isinstance(v.get('#0faed9f7'),dict) else {},'#a4451c20') for a,b,v in c if b=='FollowObject'),None); f=o and find(o.get('X'),'#92a21dc1')
        if f: k=CL.curve(f['#a6d90da4']); T=np.linspace(0,k.keys[-1][0],5); L.append('LO 5 '+' '.join('%.4g %.4g 0 0'%(t,100*k(t)) for t in T))
        print(w,L[-1][:100])
    have=set()
    for p in sorted(glob.glob(CL.W+'m0*/*/_cmn/*.cgpr')):
        if b'boss_soul_to_archstone' not in open(p,'rb').read() or 'legacy' in p: continue
        K=CL.Rooms(p.replace('\\','/')[len(CL.W):])
        for ev,p_,x,y,m,d in K.links:
            if not y or m!=CL.PLAY or (K.fx(y[1]) or '')!='boss_soul_to_archstone': continue
            li=next((q for q in K.under(*y) if light(K.comp(q))),None); l=li and light(K.comp(li))
            if not l: print('no light',p); continue
            v=l['#fda8fc66']['BrightnessEvaluator']['A']['Value']; msg=next((bytes.fromhex(v_['#55d8118d'][4:])[3:].decode('latin1') for a,b,v_ in K.comp(x) if a=='BroadcastEvent' and isinstance(v_.get('#55d8118d'),str)),''); lm=round(v/1000); n='boss_soul_to_stone'+('' if lm>=500 else '_vanguard' if 'vanguard' in msg else '_%d'%lm)
            if n in have: continue
            have.add(n); r=g['lamp']((0,0,0),l); up=next((find(v_.get('Translation') or {},'#a4451c20') for a,b,v_ in K.comp(li) if b=='ApplyTransform'),None); z=find((up or {}).get('Y'),'#92a21dc1'); rd=find(l.get('RadiusEval'),'#92a21dc1'); pt=lambda q,s:[(a[0],a[1]*s) for a in CL.curve(q['#a6d90da4']).keys]
            r=r.split(' '); r[4]='%.5g'%(v/(4*math.pi)); r[8]='%.4g'%(100*CL.curve(rd['#a6d90da4'])(0)) if rd else r[8]; ct=next((v_['#4e6ecf39'].get('Controls') for a,b,v_ in K.comp(y[1]) if a=='ParticleInstance'),{}); ct=bytes.fromhex(ct[4:]) if isinstance(ct,str) else b''; i=ct.find(b'brightness_mult'); i=ct.find(bytes.fromhex('6af947d104'),i) if i>=0 else -1
            L+=['K '+n,'F g:boss_soul_to_archstone 0 0 0']+(['P alpha 2 0 %.4g 20 %.4g'%(struct.unpack_from('<f',ct,i+5)*2)] if i>=0 else [])+[' '.join(r)]
            if z and rd: L.append('LM '+num(pt(z,100))+' '+num(pt(rd,100)))
            print(n,L[-2][:90],'|',L[-1][:120])
    p=D+'fxg_tk.txt'; s=open(p,encoding='utf8').read().rstrip('\n').split('\n'); s=s[:s.index(L[0])] if L[0] in s else s; open(p,'w',encoding='utf8',newline='\n').write('\n'.join(s+L)+'\n')
def lampcode():
    s=text_of('fxg_more'); a=s.index('SETS_=0'); b=s.index('OLD=set()'); c=s.index('VARS={}'); d=s.index('def kit(fx,li,who'); import math; g=dict(struct=struct,math=math,collections=collections,lost=collections.defaultdict(set)); exec(s[a:b]+s[c:d],g); return g
def _thick(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        machine(); import fx2_place as FP, numpy as np; S=sys.modules['fx2_sim']; sys.modules['fx_vm'].CUT[0]=True; f,m=a; E=FP.emitters(f); e=next(e for e,n in zip(E,names_of(E)) if n==m); FP.static(e); FP.env(e); PP=FP.par(e); v=[]; d=[]
        for k in range(60):
            now=20+k*1.737; T={'u':.5,'start':5000 if k%2 else int(1000*(now-.3)),'par':PP,'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':(k*.618)%1,'raw':1}
            try: P,R_=S.track(e,now,T,seed=k+1,idx=(k*37)%64,dt=1/20,maxs=6.)
            except Exception: return f,None
            if P is None or not len(R_) or not (R_['mq']>0).any(): continue
            q=R_['q'].view(np.float32)[R_['mq']>0]; v.append(q[:,29]); d.append(np.sqrt((q[:,8:11]**2).sum(1)+(q[:,12:15]**2).sum(1)))
            if len(v)>5: break
        if not v: return f,None
        v=np.concatenate(v); r=v/np.maximum(np.concatenate(d),1e-6); return f,-.5 if .49<r.min() and r.max()<.51 else round(float(v.mean()),3)
def thickness():
    J=load(X+'gameplay_fx.json')['effects']; jobs=[(f,next(m for m,o in v['emitters'].items() if (o.get('pass_') or '').startswith('mode 7'))) for f,v in J.items() if not f.startswith('fd_') and any((o.get('pass_') or '').startswith('mode 7') for o in v['emitters'].values())]
    return {f:x for f,x in pool(_thick,jobs,'fog pictures') if x not in(None,-.5)}
def derived():
    machine(); import builtins; builtins.DS_POOL=pools; os.chdir(R+'out'); PL=('from multiprocessing import Pool','Pool=DS_POOL(%r)')
    for f in('fxlit.txt','fxtwo.txt','fxturn.txt'):
        if os.path.exists(D+f): os.remove(D+f)
    lit=load(O+'fxvm/lit.json'); import fxlit as K; K._P.update(lit); K.place=lambda p: lit.get(p,'no program')
    PIC={'splat_05_a_4x4_pfx':'splat_05_a_4x4_pfx','dustmote_camera01_pfx':'rain_mote_2x2_pfx','raindrop_lighting_2x2_v01_pfx':'rain_drop_lit_2x2_pfx','mist01_2x2_pfx':'rain_sheet_2x2_pfx'}; K.RAIN.clear(); K.THICK.update(thickness()); print('fog pictures with a depth of their own',K.THICK)
    for f in('camera_rain_level1','camera_rain_level2','camera_rain_level3','camera_rain_valley'):
        c=collections.Counter()
        for e in K.emitters(f):
            q=PIC.get((e['tex'] or [''])[0][:-5]); 
            if not q or e['name'] in('focused_rain_parent','focused_drops'): continue
            v=K.number(f,e['name']); n=c[q]; c[q]+=1
            if v and v[1]<4: K.RAIN.setdefault((q,n),v)
    print('rain',K.RAIN)
    sys.argv=['fxlit.py','--live']; K.main(); print('light done',flush=True)
    script('_modes3'); script('fx2_two',(PL[0],PL[1]%'fx2_two'),argv=('fx2_two.py','all')); sys.argv=['fxtwo.py','--live']; import fxtwo; fxtwo.main()
    script('_rowlayer'); script('_axes',(PL[0],PL[1]%'_axes')); script('_axes_cls'); script('_axes_bad'); script('_axes2',(PL[0],PL[1]%'_axes2')); script('_turnrule'); script('fxturn',argv=('fxturn.py','--live'))
FIELDS={}
def field(n):
    if n not in FIELDS:
        import numpy as np; FIELDS[n]=None
        for d in('particles/vector_fields/','textures/vfx/vector_field/'):
            q='E:/DemonsSouls/data/textures_dds/'+d+'_ps5/'+n+'.dds'
            if os.path.exists(q):
                b=open(q,'rb').read(); h,w=struct.unpack_from('<2I',b,12); z=struct.unpack_from('<I',b,24)[0]
                if len(b)>=148+w*h*z*4 and z>1: FIELDS[n]=types.SimpleNamespace(solid=np.frombuffer(b,np.uint8,w*h*z*4,148).reshape(z,h,w,4).astype(np.float32)/255,wrap=1)
                break
    return FIELDS[n]
def ages_of(o,K):
    b=o.get('burst'); q=o.get('rate_per_s'); q=(q.get('mean') if isinstance(q,dict) else q) or 0; ra=o.get('rate_per_s_by_effect_age')
    if isinstance(b,dict): C=[(float(t),float(n or 0)) for t,n in b.get('total_by_age') or []]
    elif isinstance(b,list) and b: C=[]; n=0; [C.extend([(float(t),n),(float(t)+1e-3,n:=n+x)]) for t,x in b]
    elif ra: C=integral(ra)
    else: return None
    if q and not(isinstance(b,list) and b and sum(x for _,x in b)>q): return None
    if len(C)<2 or C[-1][1]<=0: return [.001]*K
    A=[]
    for k in range(K):
        z=(k+.5)/K*C[-1][1]; a=C[0][0]
        for (t0,n0),(t1,n1) in zip(C,C[1:]):
            if n1>=z: a=t0+(t1-t0)*max(0.,z-n0)/max(n1-n0,1e-9); break
        A.append(max(a,.001))
    return A
def integral(ra):
    n=0.; p=(0.,ra[0][1]); C=[(0.,0.)]
    for t,v in ra: n+=(t-p[0])*(v+p[1])/2; C.append((t,n)); p=(t,v)
    return C
def fly(e,o,K,vf,whole=False):
    import numpy as np, fx2_place as FP; S=sys.modules['fx2_sim']; FP.static(e); FP.env(e); cb=struct.unpack_from('<I',e['raw'],0)[0]; A=ages_of(o,K); cam=float(o.get('curves_measured_with_camera_at_m') or 20.); O_=[]; PP=FP.par(e)
    sys.modules['fx_vm'].CUT[0]=True
    for k in range(K):
        now=20+k*1.737 if not whole else 20.+k*1e-3; T={'u':.5,'start':int(round(1000*(now-A[k]))) if A else 5000,'par':PP,'scale':(1.,1.,1.),'burst_index':-1,'cam':cam,'frac':(k*.618)%1,'raw':1}
        if vf: T['tex']=T['field']=vf
        m,g=S.spawn(e,now,T,seed=k+1,idx=(k*37)%64 if not whole else k); P0=FP.pstate(g)
        if not P0: continue
        L=FP.fl(P0[32]); L=L if 0<L<1e4 else 10.; dt=max(1/60,min(L,30.)/600); first,R_=S.track(e,now,T,seed=k+1,idx=(k*37)%64 if not whole else k,dt=dt,maxs=min(L,30.))
        if first is None or not len(R_): continue
        st=R_['st'].view(np.float32); q=R_['q'].view(np.float32); ok=R_['mq']>0; n=len(R_); xyz=np.empty((n+1,3)); xyz[0]=[FP.fl(P0.get(c,0)) for c in(0,8,4)]; xyz[1:]=st[:,[0,2,1]]; v=np.zeros((n+1,6)); v[1:,0]=np.sqrt((q[:,8:11]**2).sum(1)); v[1:,1]=np.sqrt((q[:,12:15]**2).sum(1)); v[1:,2]=q[:,7]; v[1:,3:]=q[:,4:7]; v[1:][~ok]=np.nan
        if not ok.any(): continue
        i=np.arange(n+1); g_=np.isfinite(v[:,0]); v=np.stack([np.interp(i,i[g_],v[g_,c]) for c in range(6)],1); v[1:][~ok,2]=0; O_.append((A[k] if A else 15.,L,np.arange(n+1)*dt,xyz*100,v*[100,100,1,1,1,1]))
    return O_,A is None
def _way(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        machine(); import numpy as np, fx2_place as FP; s,n,pic,f,i,o,rel,K=a; e=FP.emitters(f)[i]; vf=next((field(x[:-5]) for x in e['tex'] if field(x[:-5])),None)
        try: W,st=fly(e,o,K,vf)
        except Exception as x: return s,n,None,repr(x)[:100]
        if len(W)<8: return s,n,None,'too few births: %d'%len(W)
        L=['P %s#%d %s %d 32%s'%(s,n,pic,len(W),' steady' if st else '')]
        for b,l,t,p,v in sorted(W,key=lambda x:x[0]):
            z=np.linspace(0,min(l,t[-1]),32); p=p-p[0] if rel else p; Z=np.concatenate([np.stack([np.interp(z,t,p[:,c]) for c in range(3)],1),np.stack([np.interp(z,t,v[:,c]) for c in range(6)],1)],1)
            if not np.isfinite(Z).all() or np.abs(Z[:,:3]).max()>2e5: continue
            L.append('p %.4g %.4g '%(b,l)+' '.join('%.4g'%x for x in Z.ravel()))
        return s,n,'\n'.join(L),''
def _dense(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        machine(); import numpy as np, fx2_place as FP; S=sys.modules['fx2_sim']; f,j,step,tot,i,A=a; e=FP.emitters(f)[i]; vf=next((field(x[:-5]) for x in e['tex'] if field(x[:-5])),None); FP.static(e); FP.env(e); cb=struct.unpack_from('<I',e['raw'],0)[0]; PP=FP.par(e); O_=[]
        sys.modules['fx_vm'].CUT[0]=True
        for k in range(j,tot,step):
            now=20.+A[k]; T={'u':.5,'start':20000,'par':PP,'scale':(1.,1.,1.),'burst_index':-1,'cam':20.,'frac':0.,'raw':1,**({'tex':vf,'field':vf} if vf else {})}; m,g=S.spawn(e,now,T,seed=1,idx=k); P0=FP.pstate(g)
            if not P0: continue
            L=min(FP.fl(P0[32]),30.); first,R_=S.track(e,now,T,seed=1,idx=k,dt=1/60,maxs=L)
            if first is None or len(R_)<8: continue
            R_=R_[3::4]; st=R_['st'].view(np.float32); q=R_['q'].view(np.float32); ok=R_['mq']>0
            if not ok.any(): continue
            p=np.concatenate([[[FP.fl(P0.get(c,0)) for c in(0,8,4)]],st[:,[0,2,1]]]).astype(float); w=np.concatenate([[q[ok][0,8:11]],q[:,8:11]]); w=np.sqrt((w**2).sum(1)); op=np.concatenate([[0],np.where(ok,q[:,7],0)]); O_.append((k,A[k],np.round(p*1000).astype('<i2').tobytes(),np.clip(np.round(w*1000/.75),0,255).astype('u1').tobytes(),np.clip(np.round(op*255),0,255).astype('u1').tobytes(),q[ok][0,4:7].astype('<f4').tobytes()))
        return O_
OWNWAY=('shockwave','shockwave_buildup','shockwave_preswing','vertical_shockwave','horizontal_shockwave','left_diagonal_shockwave','right_diagonal_shockwave','wing','soul_drain','soul_drain_grab','player_warp_in_skinned','player_archstone_teleport_skinned','player_archstone_shard_teleport_skinned')
def ways():
    machine(); import fx2_place as FP; J=load(X+'gameplay_fx.json')['effects']; RW=load(O+'fxrows.json'); S,_,_=blocks(D+'fxg.txt'); jobs=[]; have={x[:-4] for d in('particles/vector_fields/','textures/vfx/vector_field/') for x in(os.listdir('E:/DemonsSouls/data/textures_dds/'+d+'_ps5/') if os.path.isdir('E:/DemonsSouls/data/textures_dds/'+d+'_ps5/') else [])}; print(len(have),'fields')
    for s,N in RW.items():
        if s not in J: continue
        E=FP.emitters(s); nm=names_of(E); L=[l for l in S.get('g:'+s,[]) if l[0] in 'EG']; e_=[l.split() for l in L if l[0]=='E']; g_=[l.split() for l in L if l[0]=='G']
        for n,m in enumerate(N):
            if n>=len(e_) or m not in nm or e_[n][1][0] in '@~': continue
            i=nm.index(m); o=J[s]['emitters'].get(m) or {}
            if not (o.get('samples') or [0,0])[1] or not(any(x[:-5] in have for x in E[i]['tex']) or s in OWNWAY): continue
            jobs.append((s,n,e_[n][1].lstrip('%&'),s,i,{k:o.get(k) for k in('burst','rate_per_s','rate_per_s_by_effect_age','curves_measured_with_camera_at_m')},n<len(g_) and g_[n][4]=='1',300 if s in OWNWAY else 96))
    R_={}; bad=collections.Counter()
    for s,n,t,w in pool(_way,jobs,'ways'):
        if t: R_[s,n]=t
        else: bad[w[:24]]+=1
    with open(D+'fxpath.txt','w',encoding='utf8',newline='\n') as f: f.write('\n'.join(R_[k] for k in sorted(R_))+'\n')
    print(len(jobs),'layers steered by a field,',len(R_),'with ways,',dict(bad))
    import numpy as np; f='boss_soul_to_archstone'; E=FP.emitters(f); i=next(e['i'] for e in E if e['name']=='wisps'); o=J[f]['emitters']['wisps']; tot=int(min(o['max_alive'],sum(x for _,x in o['burst']) if isinstance(o.get('burst'),list) and o['burst'] else (o.get('burst') or {}).get('total_by_age',[[0,o['max_alive']]])[-1][1] or o['max_alive'])); A=ages_of(o,tot) or [.001]*tot; Q=[]
    for q in pool(_dense,[(f,j,64,tot,i,A) for j in range(64)],'soul'): Q+=q
    Q.sort(); st=lambda t:bytes([len(t)])+t.encode(); n=[len(q[3]) for q in Q]; b=b'DSW1'+struct.pack('<I',1)+st(f)+st('gradient_circle_pfx')+struct.pack('<If',len(Q),15.)+np.array([q[1] for q in Q],'<f4').tobytes()+np.concatenate([[0],np.cumsum(n)]).astype('<u4').tobytes()+b''.join(q[5] for q in Q)+b''.join(q[2] for q in Q)+b''.join(q[3] for q in Q)+b''.join(q[4] for q in Q)
    open(D+'fxways.bin','wb').write(b); print('soul',tot,'wished,',len(Q),'ways,',sum(n),'keys',len(b)//1024,'KB')
def arena():
    if 'arena' not in G:
        machine(); os.chdir(R+'out'); sys.argv=['x']; sys.modules.setdefault('sim_all',types.ModuleType('sim_all')); import fx_arena as FA; FA.engine(); DR=FA.DR; vol,s0,p0=DR.vol,DR.sampler,DR.prep; C={}
        def sampler(n):
            if n not in C: f=s0(n); f.solid=vol(n); C[n]=f
            return C[n]
        def prep(e,T,seed):
            q=p0(e,T,seed); q=dict(q,field=q['tex']) if 'tex' in q else q; return dict(q,slow=1) if getattr(DR,'_dice',0) else q
        DR.sampler,DR.prep=sampler,prep; G['arena']=FA
    return G['arena']
def _fway(a):
    import contextlib
    with contextlib.redirect_stdout(quiet): arena(); import fx_ways as W; W.PLACE.update(a[1]); return getattr(W,a[0])(a[2])
def _soul(a):
    import contextlib
    with contextlib.redirect_stdout(quiet): X_=arena(); import soul_shape as SH; return a[0],SH.ways(X_,*a)
def _death(a):
    import contextlib
    with contextlib.redirect_stdout(quiet):
        S=machine() and sys.modules['fx2_sim']; g=G.get('death')
        if g is None:
            g=G['death']={'__name__':'dw','__file__':R+'tools/death_ways.py'}; exec(compile(text_of('death_ways'),'death_ways','exec'),g); t0=S.track
            def track(*a,**k): P,o=t0(*a,**k); return P,[(t,p,q and (q if 'a' in q else dict(pos=q['p'],hx=q['w'],hy=q['h'],a=q['op'],rgb=q['rgb'])),m) for t,p,q,m in o]
            g['F']=types.SimpleNamespace(emitters=S.emitters,track=track,fl=S.fl)
        S.meshbind=g['mb']; w,f,i,k=a
        if w=='list': return [(f,i,k) for f in g['FORMS']+g['WARPS'] for i in range(len(S.emitters(f))) for k in range(len(g['GW' if f in g['WARPS'] else 'GD']))],{f:[e['tex'][0].rsplit('.',1)[0] for e in S.emitters(f)] for f in g['FORMS']+g['WARPS']},(g['M'],g['MW'],g['WARPS'])
        z=g[w]((f,i,k)); return w,f,i,k,z[3],len(z)<5
def put_ways(new):
    p=D+'fxpath.txt'; K=[]; skip=False
    for l in open(p,encoding='utf8') if os.path.exists(p) else ():
        if l.startswith('P '): skip=l.split()[1] in new
        if not skip: K.append(l.rstrip('\n'))
    while K and not K[-1]: K.pop()
    open(p,'w',encoding='utf8',newline='\n').write('\n'.join(K+[l for n in new for l in new[n]])+'\n'); print('fxpath.txt:',len(new),'layers put in')
def put_births(R_):
    import numpy as np
    for p in sorted(glob.glob(D+'fxg*.txt')):
        L=open(p,encoding='utf8').read().split('\n'); c=None; j=-1; k=0
        for i,l in enumerate(L):
            if l[:2]=='C ': c=l.split()[1]; j=-1
            elif l[:2]=='E ' and c:
                j+=1
                if (c,j) not in R_ or L[i+1][:2]!='G ': continue
                n,t=R_[c,j]; w=l.split(' '); g=L[i+1].split(' '); w[7]=str(n); t=np.sort(t); q=np.unique(np.round(np.quantile(t,np.linspace(0,1,40)),4)); P_=([(0,0)] if q[0]>0 else [(-1,0)])+[(float(x),int((t<=x+1e-4).sum())) for x in q]; m=int(float(g[9])); L[i]=' '.join(w); L[i+1]=' '.join(['G','0','0',*g[3:9],str(len(P_))]+['%.5g %d'%x for x in P_]+[x for x in g[10+2*m:] if x]); k+=1; print(os.path.basename(p),c,j,'alive',n,'births',len(t),'from %.2f to %.2f s'%(t[0],t[-1]))
        if k: open(p+'.t','w',encoding='utf8',newline='\n').write('\n'.join(L)); os.replace(p+'.t',p)
def bodyways():
    import numpy as np; jobs,tx,(M,MW,WP)=_death(('list','',0,0)); T={}; sh={}
    for w,f,i,k,r,lit in pool(_death,[('wjob' if f in WP else 'job',f,i,k) for f,i,k in jobs],'bodies',16):
        sh.setdefault((f,i),[]).append(lit)
        if r: T.setdefault((f,i),[]).append((k,r))
    new={}
    for f,i in sorted(sh):
        L=T.get((f,i),[]); n='%s#%d'%(f,i); a=sum(sh[f,i])/len(sh[f,i]); new[n]=['P %s %s . %d near %s'%(n,tx[f][i],MW if f in WP else M,'1' if f in WP else '%.3f'%a)]
        for _,(c,l,s,at) in sorted(L,key=lambda x:x[0]): new[n]+=['p %.4g %.4g '%(c,l)+' '.join('%.4g'%x for x in s),'a %.4g %.4g %.4g'%tuple(at)]
        print(n,len(L),'ways')
    put_ways(new); new={}; BI={}
    SP='creature_kings_shield_landing_of_a_spear_towerknight_015008'; at=spearplace(); FI={x[1]:(x[2]/100,x[4]/100,x[3]/100) for v in load(D+'film.json').values() if isinstance(v,dict) for x in v.get('fx') or []}; stand=lambda s: FI.get(s)
    JB=[('scn020000_dragon_landing_dust_01',i,1.,65,0,stand('scn020000_dragon_landing_dust_01'),('scn020000_dragon_landing_dust_01#%d'%i,)) for i in(0,1)]+[('scn020000_dragon_landing_dust_02',i,1.,65,0,stand('scn020000_dragon_landing_dust_02'),('scn020000_dragon_landing_dust_02#%d'%i,)) for i in(0,1)]+[('shockwave_buildup',3,10.,25,0,mapplace('m02_03','c7230'),('shockwave_buildup#3',))]
    JB+=[(SP,i,3.,24,256,p,('%s#%d'%(k,i),)) for k,p in zip(('015008','015008g'),at) for i in range(2,8)]
    for s,i,sec,M,keep,pl,names in JB:
        os.chdir(R+'out'); arena(); import fx_ways as W, contextlib; PL={s:pl} if pl else {}; W.PLACE.update(PL)
        with contextlib.redirect_stdout(quiet): B=W.births(s,i,sec,1.); FA,FP,DR,E=W.prepare(s)
        e=E[i]; model=any(p.endswith('.cmdl') for p in e['paths']); cap=struct.unpack_from('<I',e['raw'],0x18)[0]; low=-.6 if model else -1e6
        if keep and len(B)>4*keep: B=[B[int((k+.5)*len(B)/(4*keep))] for k in range(4*keep)]
        part=lambda L,n:[L[q::n] for q in range(n) if L[q::n]]; A=[x for _,o in pool(_fway,[('birth',PL,(s,i,c)) for c in part(B,8)],s[-24:]) for x in o]; A=W.pool(A,cap)[0] if model else A; A=[x for x in A if 0<x[5]<60 and x[6]>=low-1.5]
        if keep and len(A)>keep: A=[A[int(k*len(A)/keep)] for k in range(keep)]
        O=sorted((x for o in pool(_fway,[('job',PL,(s,i,c,M,low)) for c in part(A,max(1,len(A)//8))],s[-24:]) for x in o),key=lambda x:x[0]); pic=('@'+re.sub(r'_[0-9a-f]{8}$','',next(p for p in e['paths'] if p.endswith('.cmdl')).split('/')[-1][:-5])) if model else e['tex'][0].rsplit('.',1)[0]
        if model and O: BI['g:'+s,i]=(len(O),[x[0] for x in O])
        for n in names:
            if O: new[n]=['P %s %s %s %d%s%s'%(n,pic,'.' if not keep else len(O),M,' early' if s in W.EARLY else '',' turn' if model else '')]+['p %.4g %.4g '%(t,L)+' '.join('%.4g'%v for r in V_ for v in r) for t,L,V_,_ in O]
        print(s,i,pic,'births',len(B),'live',len(A),'ways',len(O),'life %.2f to %.2f'%(min(x[1] for x in O),max(x[1] for x in O)) if O else '',flush=True)
    J=load(X+'gameplay_fx.json')['effects']; jobs=[]
    for f,i,n in(('creature_kings_shield_spear_shines_towerknight_015012',2,'015012'),('creature_kings_shield_spear_again_in_hand_towerknight_015013',0,'015013')):
        import fx2_place as FP; machine(); e=FP.emitters(f)[i]; o=J[f]['emitters'][names_of(FP.emitters(f))[i]]; jobs.append((n,i,e['tex'][0][:-5],f,i,{k:o.get(k) for k in('burst','rate_per_s','rate_per_s_by_effect_age','curves_measured_with_camera_at_m')},True,512))
    for s,n,t,w in pool(_way,jobs,'streams'):
        if t: L=t.split('\n'); L[0]=L[0] if L[0].endswith('steady') else L[0]+' steady'; new['%s#%d'%(s,n)]=L
        else: print('no ways',s,n,w)
    for s,n in(('phalanx_death',9000),('tower_knight_death',7000),('penetrator_death',7000),('true_allant_death',7000)):
        O=[]; Tr=[]
        for _,(L,o,t) in pool(_soul,[(s,q,24,n,900) for q in range(24)],s): O+=o; Tr+=t
        O=np.array(sorted(O)); ta=np.array([t[0] for t in Tr]); tx_=np.array([t[1] for t in Tr]); Q='%.3g'; f_=lambda v:Q%v if abs(v)>=1e-3 else '0'; W_=[]
        for a,L,x,y,z in O: d=np.abs(ta-a)*60+np.linalg.norm(tx_-(x,y,z),axis=1); V_=Tr[int(d.argmin())][2].copy(); V_[:,:3]+=(x,y,z); W_.append('p %.4g %.4g %s'%(a,L,' '.join(f_(v) for v in V_.ravel())))
        S,_,_=blocks(D+'fxg.txt'); rw=[l.split()[1] for l in S.get('g:'+s,[]) if l[:2]=='E ']; nm=names_of(__import__('fx2_place').emitters(s)); k=soulrow(s,rw)
        if k is None: print('no row',s,rw); continue
        import fx_ways as W, contextlib; os.chdir(R+'out'); e=next(e for e in __import__('fx2_place').emitters(s) if e['name']=='soul_shape'); cap=struct.unpack_from('<I',e['raw'],0x18)[0]
        with contextlib.redirect_stdout(quiet): B=W.births(s,e['i'],float(O[:,0].max())+.05,1.)
        BI['g:'+s,k]=(cap+2,[x[1] for x in W.pool([(b[0],b[1],b[2],0,0,.5,0) for b in B],cap)[0]])
        new['g:%s#%d'%(s,k)]=['P g:%s#%d gradient_circle_pfx . 6 aged'%(s,k)]+W_; print(s,len(O),'births',len(Tr),'ways, row',k,'height from %.0f to %.0f cm'%(O[:,4].min(),O[:,4].max()),flush=True)
    put_ways(new); put_births(BI)
def soulrow(s,rw):
    RW=load(O+'fxrows.json').get(s) or []; return RW.index('soul_shape') if 'soul_shape' in RW else None
def mapplace(part,who):
    import map_data as M; b,S=M.sections(part+'_00_00'); q=[struct.unpack_from('<9f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if M.nm(b,e,struct.unpack_from('<Q',b,e)[0]).startswith(who)]; v=next(v for v in q if abs(v[0])+abs(v[2])>1 and abs(v[1])>1); return -v[0],v[1],v[2]
def spearplace():
    x,y,z=mapplace('m02_01','c5010'); return (x,y+1.4,z-7.),(x,y,z-7.)
def _swing(S,ST,e):
    import numpy as np; from fx2_t1 import mats; T0=ST.env(e); dt=1/60; O=[]; at=lambda T,p,q:{**T,0:tuple(p),48:tuple(-p),96:tuple(q),144:tuple(-q)}
    for sp in(0.,4.,10.,20.):
        v=np.array([sp,0,0]); h=[]; n=0; L=[]; P_=[]
        for s in range(1,121):
            T=at(dict(T0,frac=(s*.618)%1),v*0,-v*dt); T['mats']=lambda a,T=T0:mats(at(T,v*a,v*(a-dt))); n+=1
            try: _,o=S.track(e,20.+s*.13,T,idx=(s*37)%64,seed=s,dt=dt,maxs=.35)
            except Exception: continue
            o=[q[2] for q in o if q[2] and q[2]['op']>0]
            if len(o)>1: h.append(100*max(q['h'] for q in o)); L.append(len(o)); P_.append(sum(q['op'] for q in o)/len(o))
        if not h: return None
        O.append((sp,len(h)/n,sum(L)/len(L),sum(P_)/len(P_),sum(h)/len(h)))
        if sp==4. and O[1][4]<1.2*O[0][4]: return None
    return dict(h=(O[-1][4]-O[0][4])/20.,q=[(a,b,c/O[0][2],d/O[0][3]) for a,b,c,d,_ in O]) if O[-1][4]>1.6*O[0][4] else None
def _grids(f):
    import io,contextlib,math; b=io.StringIO(); O={}
    with contextlib.redirect_stdout(b):
        machine(); import fx2_place as FP,fx2_g; S=sys.modules['fx2_sim']; ST=sys.modules['fx2_stat']; sys.modules['fx_vm'].CUT[0]=True
        try: E=FP.emitters(f)
        except Exception: return f,O
        for e,n in zip(E,names_of(E)):
            if not e['tex']: continue
            g=fx2_g.rb(e)['grid']; c,r=round(g[0]),round(1/g[2]) if g[2] else 1; N=c*r; o=O[n]=dict(pic=e['tex'][0][:-5],c=c,r=r)
            if COAT.match(f):
                try: FP.static(e); w_=_swing(S,ST,e)
                except Exception: w_=None
                if w_: o['sw']=w_
            if N<2: continue
            A=[]; Q=[]; M_=[]; bad=0
            try: FP.static(e); T=ST.env(e)
            except Exception: continue
            for s in range(1,40):
                if len(A)>=20 or bad>=8 and not A: break
                try: P,t=S.track(e,20.+s*.13,dict(T),idx=(s*37)%64,seed=s,dt=1/60,maxs=6)
                except Exception: bad+=1; continue
                y=[(q[0],ST.fidx(q[2])) for q in t if q[2]]
                if not y: bad+=1; continue
                e2=[(q[0],q[2]['p']) for q in t if q[2]]
                if len(e2)>2 and e2[-1][0]>e2[0][0]: M_.append([100*(e2[-1][1][k]-e2[0][1][k])/(e2[-1][0]-e2[0][0]) for k in(0,2,1)])
                v=[((b_[1]-a_[1]+N/2)%N-N/2)/(b_[0]-a_[0]) for a_,b_ in zip(y,y[1:]) if b_[0]>a_[0]]; v=sorted(v)[len(v)//2] if v else 0.; Q.append(v); A.append((y[0][1]-v*y[0][0])%N)
            A=[0. if x>N-.02 else x for x in A if math.isfinite(x)]; Q=[x for x in Q if math.isfinite(x)]
            if len(A)<6: continue
            if len(M_)>=10: o['sp']=[1.732*__import__('statistics').pstdev(x) for x in zip(*M_)]
            k=[round(x) for x in A]; st=0
            if max(abs(x-y) for x,y in zip(A,k))<.12: st=__import__('functools').reduce(math.gcd,[x-min(k) for x in k],0)
            lo,hi=(min(k),max(k)) if st else (min(A),max(A))
            if st and hi-lo>=N/2: lo%=st; hi=lo+st*((N-1-lo)//st)
            o.update(st=st,lo=lo,hi=hi,f0=min(Q),f1=max(Q),n=len(A))
    return f,O
COAT=re.compile(r'(black_)?turpentine|enchant_weapon|light_weapon|cursed_weapon')
def grids(d=None):
    d=d or D; RW=load(O+'fxrows.json',{}) or {}; T={}
    for p in sorted(glob.glob(d+'fx*.txt')):
        L=open(p,encoding='utf8').read().split('\n')
        if any(l[:2]=='E ' for l in L): T[p]=[l for l in L if l[:3] not in('St ','Sw ')]
    base=lambda c:re.sub('_(live|blaze)$','',c[2:] if c[:2]=='g:' else c); want=sorted({base(l.split(' ')[1].strip()) for L in T.values() for l in L if l[:2]=='C '}); G={}
    for f,o in pool(_grids,want,'pictures of a sheet',4):
        if o: G[f]=o
    P=collections.defaultdict(collections.Counter); W=collections.defaultdict(collections.Counter)
    for o in G.values():
        for q in o.values():
            P[q['pic']][(q['c'],q['r'])]+=1
            if 'st' in q: W[q['pic']][(q['c'],q['r'],q['st'],q['lo'],q['hi'])]+=1
    n=collections.Counter()
    for p,L in T.items():
        play='fxp' not in os.path.basename(p); out=[]; c=''; i=0
        for l in L:
            w=l.split(' ')
            if w[0]=='C': c=w[1].strip(); i=0; seen=collections.Counter()
            if w[0]!='E' or len(w)<29: out.append(l); continue
            t=w[1].lstrip('&%@'); f=base(c); A=[q for q in G.get(f,{}).values() if q['pic']==t]; R_=RW.get(f) if c=='g:'+f else None; q=G.get(f,{}).get(R_[i]) if R_ and i<len(R_) else None; i+=1
            if not q or q['pic']!=t: q=A[min(seen[t],len(A)-1)] if A else None
            seen[t]+=1
            if not q:
                if len(P.get(t,()))!=1: out.append(l); continue
                q=dict(zip('cr',next(iter(P[t]))))
            wrong=(int(float(w[2])),int(float(w[3])))!=(q['c'],q['r'])
            if 'st' not in q and W.get(t) and (wrong or c.endswith(('_live','_blaze'))): m=[x for x in W[t].most_common() if x[0][:2]==(q['c'],q['r'])]; q=dict(q,**dict(zip(('st','lo','hi'),m[0][0][2:]))) if m and m[0][1]*2>sum(x[1] for x in m) else q
            if wrong: w[2],w[3]=str(q['c']),str(q['r']); n['cut anew']+=1
            if 'st' in q and (wrong or q['st']):
                w[26],w[27]='%.4g'%q['lo'],'%.4g'%q['hi']
                if 'f0' in q and wrong: w[24],w[25]='%.4g'%q['f0'],'%.4g'%q['f1']
            if play and q.get('sp') and COAT.match(f):
                for k in range(3):
                    lo,hi=float(w[16+2*k]),float(w[17+2*k]); m,h=(lo+hi)/2,min((hi-lo)/2,q['sp'][k]); w[16+2*k],w[17+2*k]='%.4g'%(m-h),'%.4g'%(m+h)
                n['calmer']+=1
            out.append(' '.join(w))
            if play and q.get('st') and q['hi']>q['lo']: out.append('St %d'%q['st']); n['by %d'%q['st']]+=1
            if play and q.get('sw'): out.append('Sw %.3g %d '%(q['sw']['h'],len(q['sw']['q']))+' '.join('%.3g'%x for y in q['sw']['q'] for x in y)); n['streaks']+=1
        L[:]=out
    print('sheets',dict(n),'effects',len(G)); assert len(G)>1000 and n['by 1']>100,'the sheets could not be read'
    for p,L in T.items(): open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L))
MANY={'fx_prog','fx_sim','fx_placesim','fx_doors','fx_share','fx_caws','fx_anim','fx_times','fx_derived','fx_mesh','fx_ways','fx_dragon','fx_burn0','fx_body','fx_blaze','fx_grids'}
def steps(step,known=None):
    def F(n,f,needs=''): step('fx_'+n,'ds_fx',f,' '.join(x for x in needs.split() if known is None or x in known or x.startswith('fx_')))
    F('prog','programs','scene_bol scene_tut help'); F('sim','sim','fx_prog'); F('anim','anim','help'); F('caws','caws','help caws')
    F('places','places','fx_prog scall scene_drg w_12obj w_s_m02_01 empty'); F('placesim','placesim','fx_places'); F('doors','doors','fx_prog'); F('fxp','fxp','fx_placesim fx_doors fx_sim corpse2 events nexjoin tutev w_12join w_join w_ndjoin'); F('rain','rain','fx_fxp')
    F('items','items','fx_sim fx_anim params'); F('share','shares','fx_sim'); F('mesh','mesh','fx_sim'); F('sets','sets','fx_items fx_share fx_mesh'); F('shots','shots','fx_sets')
    F('more','more','fx_shots dmy dmy2 w_12join'); F('magic','magic','fx_more spells'); F('blood','blood','fx_shots'); F('dragon','dragon','fx_prog'); F('impact','impact','fx_shots fx_dragon'); F('tk0','tk','fx_more'); F('new','morenew','fx_tk0 fx_magic fx_impact fx_blood'); F('tk','tk','fx_new'); F('all','allkits','fx_tk')
    F('wire','wire','fx_all fx_caws game ngp w_ngp evbol tutev w_join nexjoin w_ndjoin film0 film80000 film80200j'); F('times','times','fx_wire bossfade'); F('scene','scene','fx_dragon fx_times fx_placesim scenetxt brkfx smmarks views')
    F('boss','bosslights','fx_times')
    B=lambda n,f,needs: step('fx_'+n,'ds_burn',f,' '.join(x for x in needs.split() if known is None or x in known or x.startswith('fx_')))
    B('burn0','measure','fx_prog'); B('burn','bridge','fx_burn0 fx_boss fx_scene fx_rain fx_placesim scenetxt brkp w_brk'); B('burnside','side','fx_derived fx_burn')
    F('spells','spells','fx_times fx_scene fx_burn fx_rain fx_wpdmy snd sndchains sndarch params'); F('derived','derived','fx_spells fx_rain'); F('ways','ways','fx_burnside'); F('body','bodyways','fx_ways film80000 film80200j'); F('souls','souls','fx_prog'); F('wpdmy','wpdmy','fx_sim'); F('skinmark','skinmark','fx_spells'); F('blaze','blaze','fx_burnside fx_derived fx_skin fx_impact fx_times'); F('grids','grids','fx_blaze fx_ways fx_body fx_souls fx_skinmark fx_fogmarks')
if __name__=='__main__': globals()[sys.argv[1]](*sys.argv[2:])
