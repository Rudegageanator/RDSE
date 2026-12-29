import sys,os,io,contextlib,json,re,glob,collections; R='E:/DemonsSouls/source/nexus_ue/'
TS=(0,.05,.1,.2,.3,.4,.5,.6,.7,.8,.9,.95,1); NP=12; DD=R+'NexusUE/Content/Ds/Data/'
def tables(who=None):
    S=collections.OrderedDict(); K={}; cur=kit=None; names=[f for f in sorted(os.listdir(DD)) if re.match(r'(fxg.*|fxmore)\.txt$',f)]; mine=R+'out/next/%s/src/Content/Ds/Data/'%who if who else ''
    for f in names:
        p=mine+f; p=p if who and os.path.exists(p) else DD+f
        for n,l in enumerate(open(p,encoding='utf8',errors='replace'),1):
            w=l.split()
            if not w: continue
            if w[0]=='C': cur=w[1][2:] if w[1].startswith('g:') else w[1]; kit=None; S.setdefault(cur,[])
            elif w[0]=='E' and cur is not None: S[cur].append(dict(l=l.rstrip('\n'),f=f,n=n,more=[]))
            elif w[0]=='K': kit=w[1]; K[kit]=[]
            elif w[0]=='F' and kit: K[kit].append(w[1][2:] if w[1].startswith('g:') else w[1])
            elif cur is not None and S[cur] and w[0] in('G','X','Y','Z','S','U','T'): S[cur][-1]['more'].append(l.rstrip('\n'))
    return S,K,names
def wanted(K,who=None):
    U=collections.Counter(); p=R+'out/next/%s/src/Content/Ds/Data/fxframe.txt'%who if who else ''
    for l in open(p if who and os.path.exists(p) else DD+'fxframe.txt',encoding='utf8'):
        w=l.split()
        if w and w[0]=='A' and not w[4].startswith('decal:'):
            for s in(K.get(w[4]) or [w[4]]): U[s]+=1
    return U
def jsons(n):
    if not hasattr(jsons,'d'):
        jsons.d={}
        for p in('export_fx2/gameplay_fx.json','out/fxaudit/all_fx.json','out/fxwire/fx_new.json','out/towerspear/tk_fx.json'):
            if os.path.exists(R+p): j=json.load(open(R+p,encoding='utf8')); jsons.d.update({k:v for k,v in (j.get('effects') or j).items() if isinstance(v,dict)})
    return jsons.d.get(n) or {}
def writer(cap=20000):
    import ast,fnmatch; sys.path.insert(0,R+'out/fxaudit'); import write_all as WA
    ns=WA.helpers(cap); ns['fnmatch']=fnmatch; ns['B']=R
    for nd in ast.parse(open(R+'tools/fxg_export.py',encoding='utf8').read()).body:
        if isinstance(nd,ast.Assign) and getattr(nd.targets[0],'id','')=='DRAWN' or isinstance(nd,ast.FunctionDef) and nd.name=='drawn': exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
    return WA,ns
def names_of(sets,S):
    with contextlib.redirect_stdout(io.StringIO()): sys.argv=['x']; WA,ns=writer()
    rec=[]; L0=ns['layer']; O={}
    def lay(d,m,par,ems):
        n=len(ns['out']); r=L0(d,m,par,ems); rec.extend((m,l) for l in ns['out'][n:] if l.startswith('E ')); return r
    ns['layer']=lay
    for s in sets:
        j=jsons(s.replace('__full',''))
        if not j.get('emitters'): O[s]=None; continue
        rec.clear()
        try:
            with contextlib.redirect_stdout(io.StringIO()): WA.effect(ns,s.replace('__full',''),json.loads(json.dumps(j)),skip=[])
        except Exception as x: O[s]=repr(x)[:100]; continue
        made=list(rec); O[s]=[]
        for q in S[s]:
            w=q['l'].split(); c=[k for k,(m,l) in enumerate(made) if l.split()[1]==w[1]]; b=[k for k in c if made[k][1].split()[8:10]==w[8:10]] or c
            O[s].append(made.pop(b[0])[0] if b else None)
    return O
def engine():
    if 'DR' in globals(): return
    a=sys.argv; sys.argv=['x']; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out'); g=globals()
    with contextlib.redirect_stdout(io.StringIO()):
        import numpy as np,fx2_map,fx2_run,fx2_place,fx2_dragon,fx2_game
    g.update(np=np,RN=fx2_run,FP=fx2_place,DR=fx2_dragon,GM=fx2_game,FR=dict(I=np.eye(3),Y=np.diag([-1.,1.,-1.]),X=np.diag([1.,-1.,-1.])),CUR=[np.eye(3)]); sys.argv=a
    fx2_dragon.cfg=lambda seed: dict(at=np.zeros(3),R=CUR[0],wind=np.zeros(3),imp=np.zeros(3),light=np.zeros(3)); fx2_dragon.EFF[0]='turned'
    g['FILES']={os.path.basename(p)[:-5].lower():os.path.relpath(p,fx2_run.P)[:-5].replace('\\','/') for p in glob.glob(fx2_run.P+'**/*.cprt',recursive=True)}
def ages(o):
    r=o.get('rate_per_s_by_effect_age')
    return [t for t,v in r if v>1e-4] or [.001] if r else [.001] if o.get('one_shot') else None
def one(f,i,n,o):
    u,fl=FP.u,FP.fl; e=FP.emitters(f)[i]; tb=FP.table(e); P=FP.par(e); VL={k:[float(q) for q in v] for k,v in GM.TESTV.items() if k in tb and not any(tb[k][2])}
    for k_,v in VL.items():
        off,s,_=tb[k_]
        for j,x in enumerate(v[:s//4]): P[off+4*j]=u(float(x))
    T={'u':.5,'start':5000,'par':P,'scale':(1.,1.,1.),'burst_index':-1,'cam':float(o.get('curves_measured_with_camera_at_m') or 3.)}; FP.env(e); G=ages(o); Q={k:[] for k in FR}
    for k in range(n):
        now=20.0+k*1.737; T['start']=int(1000*(now-G[k%len(G)])) if G else 5000; T['frac']=(k*.618)%1; Z={}
        for q in FR:
            CUR[0]=FR[q]; m,g=DR.SP0(e,now,DR.prep(e,T,k+1),k+1,(k*37)%64); p0=FP.pstate(g)
            if not p0: break
            L=fl(p0[32]); L=L if 0<L<1e4 else 10.; dt=min(1/15,max(1/60,L/40)) if L<4 else (1/20 if L<12 else min(.1,L/120)); _,tr=DR.TR0(e,now,DR.prep(e,T,k+1),k+1,(k*37)%64,dt,min(L+.1,20))
            S=[(t/L,[fl(p.get(c,0)) for c in(0,4,8)]) for t,p,_,_ in tr]; Z[q]=(np.array([S[min(range(len(S)),key=lambda j:abs(S[j][0]-t))][1] for t in TS]),np.array([fl(p0.get(c,0)) for c in(16,20,24)]),L)
        if len(Z)==3:
            for q in FR: Q[q].append(Z[q])
    if not Q['I']: return dict(error='nothing born')
    p={q:np.array([z[0] for z in Q[q]]) for q in FR}; v={q:np.array([z[1] for z in Q[q]]) for q in FR}
    def part(a): w=np.zeros_like(a['I']); w[...,0]=(a['I'][...,0]+a['Y'][...,0])/2; w[...,1]=(a['I'][...,1]+a['X'][...,1])/2; w[...,2]=(2*a['I'][...,2]+a['Y'][...,2]+a['X'][...,2])/4; return w,a['I']-w
    sw,sl=part({q:p[q][:,0] for q in FR}); dw,dl=part({q:p[q]-p[q][:,:1] for q in FR}); vw,vl=part(v); rms=lambda x:float(np.sqrt((x**2).sum(-1).mean())); cm=lambda a,k=2:[round(100*float(x),k) for x in a]
    return dict(n=len(Q['I']),life=float(np.mean([z[2] for z in Q['I']])),start_emitter=rms(sl),start_world=rms(sw),v0_emitter=rms(vl),v0_world=rms(vw),way_emitter=rms(dl[:,-1]),way_world=rms(dw[:,-1]),mean_world=[cm(r,3) for r in dw.mean(0)],mean_emitter=[cm(r,3) for r in dl.mean(0)],mean_start_world=cm(sw.mean(0)),mean_v0_world=cm(vw.mean(0)),mean_v0_emitter=cm(vl.mean(0)))
def run(a):
    s,ems=a; engine(); p=FILES.get(s.replace('__full','').lower())
    if not p: return s,dict(error='no file')
    if p not in RN.F: RN.F.append(p)
    n=p.split('/')[-1]; O=[]
    with contextlib.redirect_stdout(io.StringIO()):
        try: E=FP.emitters(n)
        except Exception as x: return s,dict(error=repr(x)[:100])
        J=jsons(s.replace('__full','')).get('emitters') or {}
        for m in ems:
            i=None if m is None else next((e['i'] for e in E if e['name']==m),list(J).index(m) if m in J else None)
            if i is None: O.append(dict(name=m,error='no emitter')); continue
            try: O.append(dict(one(n,i,NP,J.get(m) or {}),name=m,i=i))
            except Exception as x: O.append(dict(name=m,i=i,error=repr(x)[:100]))
    return s,O
if __name__=='__main__':
    import multiprocessing as mp
    A=sys.argv[1:]; who=A.pop(0) if A and os.path.isdir(R+'out/next/'+A[0]) else None; S,K,F=tables(who); U=wanted(K,who); need=[s for s in(A or U) if s in S]; print(len(U),'sets in rows,',len(need),'to measure; without a block:',[s for s in U if s not in S],flush=True)
    N=names_of(need,S); print('no measurements for:',[(s,N[s]) for s in need if not isinstance(N[s],list)]); print('layers without an emitter:',[(s,N[s].count(None),len(N[s])) for s in need if isinstance(N[s],list) and None in N[s]],flush=True)
    J=[(s,N[s]) for s in need if isinstance(N[s],list) and any(N[s])]; p=R+'export_fx2/world.json'; O=json.load(open(p,encoding='utf8')) if A and os.path.exists(p) else {}
    with mp.Pool(int(os.environ.get('NP','5'))) as P:
        for s,r in P.imap_unordered(run,J): O[s]=r
    json.dump(O,open(p,'w',encoding='utf8'),separators=(',',':')); print(len(J),'sets measured ->',p,collections.Counter((x.get('error') or 'ok')[:40] for v in O.values() for x in (v if isinstance(v,list) else [v])))
