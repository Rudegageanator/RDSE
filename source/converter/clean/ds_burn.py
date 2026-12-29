import sys,os,re,json,math,struct,glob,hashlib,collections
import ds_fx as F
R,D,X,O=F.R,F.D,F.X,F.O; W='E:/DemonsSouls/data/other/scripts/worlds/'; OUT=O+'fxburn/'; load=F.load
ORANGE='breakable_burn_controller_orange_01'; SCAF='m02_01_sec02_tower01_model_%d_fire'; MARK=('# >>> burning things (clean/ds_burn.py)','# <<< burning things')
ONCE={'smoke burst','fire close burst','embers small low burst','fire close flare down','burst fire'}
OURS=('scene_lit_','scene_burn_orange_','scene_burn_bol_banner_drape_','scene_burn_cloth_')
P3=lambda t:'%.1f %.1f %.1f'%(t[0]*100,t[2]*100,t[1]*100); ax=lambda t:' '.join('%.4f'%(v+0.) for a in(t[0:3],t[6:9],t[3:6]) for v in(a[0],a[2],a[1])); ONE='1 0 0 0 1 0 0 0 1'
MP=lambda q:'Mp '+' '.join('%.0f'%(v*100) for z in q for v in(z[0],z[2],z[1])); BOX=lambda q:[v*100 for v in(q.min(0)[0],q.max(0)[0],q.min(0)[2],q.max(0)[2],q.min(0)[1],q.max(0)[1])]
read=lambda f:open(D+f,encoding='utf8').read().split('\n')
def write(f,L):
    while L and not L[-1].strip(): L.pop()
    open(D+f,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print('wrote',f,len(L))
def without(L):
    return L[:L.index(MARK[0])]+L[L.index(MARK[1])+1:] if MARK[0] in L and MARK[1] in L else L
def _one(a):
    import contextlib
    with contextlib.redirect_stdout(F.quiet):
        F.machine(); import fx2_place as FP, fx2_move as MV, random; random.seed(1); S=sys.modules['fx2_sim']; f,i,n,st=a; e=FP.emitters(f)[i]; B0=S.meshbind
        def bind(m):
            B0(m); [m.f(44,o,v) for o,v in((112,st[0]),(116,st[0]),(120,st[0]),(124,st[1]))]
            for r,row in enumerate(((1,0,0,0),(0,0,1,0),(0,-1,0,0))):
                for c,v in enumerate(row): m.f(44,16*r+4*c,float(v))
        try:
            if st: S.meshbind=bind
            o={**FP.static(e),**FP.sim((f,i,(1.,1.,1.),{},n))}
        except Exception as x: return f,i,dict(sim_error=repr(x)[:200])
        finally: S.meshbind=B0
        FP.env(e); jit=[round(v,4) for v in struct.unpack_from('<32f',e['raw'],0x40)[8:20]]
        try: o['births']=MV.births(e); o['rate']=MV.rate(e,1.)
        except Exception as x: o['births']=[]; o['rate']=0.
        o.update(name=e['name'].strip(),max=struct.unpack_from('<I',e['raw'],0x18)[0],parent=struct.unpack_from('<i',e['raw'],0x1c)[0],jit=jit); return f,i,F.slim(o)
def measure():
    F.machine(); import fx2_place as FP; J={}; jobs=[(ORANGE,e['i'],64 if e['name'].strip() in('smoke','embers') else 96,(.3,.4) if 'embers' in e['name'] else (.9,.7)) for e in FP.emitters(ORANGE)]
    jobs+=[(SCAF%n,e['i'],4 if e['name'].startswith('parent') else 40,None) for n in(1,2,3) for e in FP.emitters(SCAF%n)]
    for f,i,o in F.pool(_one,jobs,'burning'): J.setdefault(f,{})[str(i)]=o; print(f[-22:],i,o.get('name'),o.get('samples'),o.get('sim_error',''))
    F.keep(OUT+'measured.json',J)
def shape(model):
    import numpy as np, b12_scene as B, bol_scene as S
    g,mt,al=B.model(S.res(model,'models')); a,_=B.mesh(S.res(g,'models')); hid=re.compile(r'(occluder|shadow_caster|default)(_2sided)?(_[0-9a-f]{8})?$'); k=[q for q in a['subs'] if not hid.match((mt.get(q[0]) or '').split('/')[-1][:-5])] or a['subs']
    I=np.concatenate([a['idx'][o:o+n] for _,o,n,_ in k]).astype(int).reshape(-1,3); return a['pos'].astype(float)[I],a['uv0'].astype(float)[I][...,:2]
def bary(rng,n):
    u=rng.random((n,2)); f=u.sum(1)>1; u[f]=1-u[f]; return u
at=lambda a,k,u: a[k][:,0]+(a[k][:,1]-a[k][:,0])*u[:,:1]+(a[k][:,2]-a[k][:,0])*u[:,1:]
def mask():
    import numpy as np; from PIL import Image
    m=np.asarray(Image.open('E:/DemonsSouls/data/textures_dds/textures/tiling/misc/masks/_ps5/blend_mask_11_alpha.dds')); m=(m if m.ndim==2 else m[...,0]).astype(float)/255; h,w=m.shape
    def f(u,v):
        x=(u%1)*w-.5; y=(v%1)*h-.5; x0=np.floor(x).astype(int); y0=np.floor(y).astype(int); a=x-x0; b=y-y0; g=lambda i,j:m[j%h,i%w]; return (g(x0,y0)*(1-a)+g(x0+1,y0)*a)*(1-b)+(g(x0,y0+1)*(1-a)+g(x0+1,y0+1)*a)*b
    return f
def rows(E):
    s=F.text_of('fxg_export'); g={'__file__':R+'tools/fxg_export.py','__name__':'x'}; exec(s[:s.index('UNMEASURED_=0')],g); g['J']={'effects':E}; a=s.index("for e,f in J['effects'].items():"); g['out'][:]=[]; exec(s[a:s.index('KITS_=0')],g); return g['out']
def climbing(name,tr,uv,state,length,LAY,m,rng,steps=12):
    import numpy as np
    n=60000; ar=np.linalg.norm(np.cross(tr[:,1]-tr[:,0],tr[:,2]-tr[:,0]),axis=1); k=rng.choice(len(tr),n,p=ar/ar.sum()); u=bary(rng,n); Q=at(tr,k,u); M=at(uv,k,u); V=m(M[:,0],M[:,1]); hi=V.max(); t0=next((t for t in np.arange(0,length,.01) if 1-2*state(t)<hi),0.); ts=np.linspace(t0 if t0>.02 else 0,length,steps+1); o=['C g:'+name]; tot=np.zeros(len(LAY))
    for a,b in zip(ts,ts[1:]):
        c=Q[(V>1-2*state(b))&(V<1-2*state(a)+.02)]; sh=np.mean([np.mean((V>1-2*state(t))&(V<1-2*state(t)+.02)) for t in np.linspace(a,b,41)])
        if len(c)<5: continue
        c=c[rng.permutation(len(c))[:60]]
        for j,(w0,g0) in enumerate(LAY):
            w=list(w0); rate=float(g0[1])*12*(sh if j<4 else 1.); N=rate*(b-a); tot[j]+=N
            w[7]=str(max(2,math.ceil(rate*float(w[9])*1.4)+1)); w[10:16]=['%.4g'%v for v in BOX(c)]; o.append(' '.join(w)); pr=([(0,0)] if a>.02 else [])+[(a if a>.02 else 0,0),(b,N)]; o+=[' '.join(['G','0','0',*g0[3:9],str(len(pr))]+['%.4g'%v for z in pr for v in z]),MP(c)]
    print(name,'burns from %.2f to %.1f s, births'%(ts[0],length),tot.round(0).tolist()); return o
def banners():
    import linkraw as K, clip_links as C; from lt_dump import nm,comp; o={}; h=bytes.fromhex('a6f30bc2')
    for p in sorted(glob.glob(W+'m0[28]*/**/*.cgpr',recursive=True)):
        if 'legacy_inst' in p or b'burn_controller_banner' not in open(p,'rb').read(): continue
        for x in K.B.tree(p):
            if x.n!='banner': continue
            q={nm(c.sub):c for c in x.c}
            if 'DamageListener' not in q or 'Procedural' not in q: continue
            m=comp(q['Procedural'])[2]['Instance']['Model']
            for part,ev,g,a,ms,d,b in K.raw(q['DamageListener']):
                i=b.find(h)
                if nm(ms)=='#0abde197' and i>=0 and m not in o: o[m]=C.curve(b[i+5:i+5+b[i+4]] if b[i+4]<128 else b[i+6:])
    return o
def clothname(m): return 'scene_burn_cloth_'+re.sub(r'(_cloth)?_display_[0-9a-f]{8}$','',m.split('/')[-1][:-5])
def pieces(M_):
    import numpy as np; em={}
    for o in M_[ORANGE].values(): d=dict(o); r=d['rate_per_s']; d['rate_per_s']=r['mean'] if isinstance(r,dict) else r; em[o['name']]=dict(d,burst=None,child_of_parent=False,start_mesh=None,gust=r.get('max') if isinstance(r,dict) else None)
    T=[l for l in rows({'scene_burn_tpl':dict(emitters=em)}) if l[0]!='C']; A=[(T[i],T[i+1]) for i in range(0,len(T),2)]; assert len(A)==4 and all(a[0]=='E' and b[0]=='G' for a,b in A),T; gust=next(d['gust'] for d in em.values() if d['gust']); return A,gust,em
def table(rate,edge,curve,length):
    import numpy as np
    t=np.linspace(0,length,2001); p=.9*np.array([min(1.,max(0.,curve(x/length))) for x in t]); m=np.linspace(.005,.995,100)[:,None]; c=m-1+2*p[None]; s=((c>0)&(c<.2)).mean(0) if edge else (c>0).mean(0); n=np.concatenate([[0],np.cumsum((s[1:]+s[:-1])/2*np.diff(t))])*rate; up=next((x for x in t if curve(x/length)>.99),0.); return [(a,float(np.interp(a,t,n))) for a in((0,.15*up,.3*up,.45*up,.6*up,.75*up) if edge and up>.1 else (0,.2*up,.4*up,.6*up,length) if up>.1 else (0,length))]
def bridge():
    F.machine(); import numpy as np, clip_links as C, fx2_place as FP
    os.chdir(R+'out'); M_=load(OUT+'measured.json'); PM=load(X+'placements_m02_01.json'); RM=C.Rooms('m02_01_00_00/**/*.cgpr','m02_00_00_00/m02_00_sec09_firebridge/**/*.cgpr'); rng=np.random.default_rng(3); near=lambda a,b,r=.02:max(abs(x-y) for x,y in zip(a,b))<r
    room=lambda p:os.path.basename(p)[:-5]; tm=lambda v:'%.4g'%v; L_=RM.L; sc=[]; E={}; NEW=[]; CL=[]
    CF=collections.defaultdict(list); [CF[q['fx']].append((q['t'][9:12],q['config'])) for q in PM['placements']]
    ev=[(c,e['t'],m) for c,L in sorted(C.events('c5130_reddragon').items()) for e in L for m in e['msg']]; bridges={c:{room(h.file) for cc,t,m in ev if cc==c and 'brazier' in m for h in RM.on(m)} for c in {q[0] for q in ev}}; BR={r for c,s in bridges.items() for r in s if r.startswith('m02_01')}; print('bridge rooms',{c:s for c,s in bridges.items() if s})
    lit={}; FXP=without(read('fxp_Boletaria.txt')); down={}
    for c,v in PM['configs'].items():
        if re.match(r'm02_01_flowerpots_(flareup|controls)',v['fx']):
            d={**(PM['effects'].get(v['fx'],{}).get('emitters',{}).get('fire close flare down') or {}),**(v['emitters'].get('fire close flare down') or {})}; l=d.get('life_s') or {}
            if l: down[c]=(d['texture'].rsplit('.',1)[0],l['min'],l['max'])
    out=[]; cur=None; left=collections.Counter(); gone=0
    for l in FXP:
        w=l.split(' ')
        if w[0]=='C': cur=w[1].strip()
        if w[0]=='E':
            q=down.get(cur)
            if q and w[1].lstrip('%&')==q[0] and abs(float(w[8])-q[1])<2e-3*max(1,q[1]) and abs(float(w[9])-q[2])<2e-3*max(1,q[2]): gone+=1; continue
            left[cur]+=1
        out.append(l)
    print('flames that go down, out of the lasting sets:',gone)
    def flare(c):
        from fx2_rates import cont; f=PM['configs'][c]['fx']; e=next(e for e in FP.emitters(f) if e['name'].strip()=='fire close flare down'); Pa=FP.par(e); tb=FP.table(e)
        for q,x in PM['configs'][c]['values'].items():
            if q in tb and not isinstance(x,str): [Pa.__setitem__(tb[q][0]+4*j,FP.u(float(y))) for j,y in enumerate((x if isinstance(x,list) else [x])[:tb[q][1]//4])]
        o=[]
        for k in range(9): t=.5*k; o.append([t,round(max(0.,cont(e,max(t,.02),cam=1.,T={'u':.5,'start':5000,'par':Pa,'scale':(1.,1.,1.),'burst_index':-1})[0][1]),2)])
        return o
    def once(c):
        cf=PM['configs'][c]; ba=PM['effects'].get(cf['fx'],{}).get('emitters',{}); o={}
        for n in {**ba,**cf['emitters']}:
            q=n.strip()
            if q not in ONCE: continue
            d=json.loads(json.dumps({**(ba.get(n) or {}),**(cf['emitters'].get(n) or {})})); b=d.get('burst'); d['rate_per_s']=None; d.pop('rate_per_s_by_effect_age',None); d['child_of_parent']=False
            if q=='fire close flare down': d['burst']=None; d['rate_per_s_by_effect_age']=flare(c)
            else: b=sum(x[1] for x in b) if isinstance(b,list) else b.get('total_by_age',[[0,0]])[-1][1] if isinstance(b,dict) else b; d['burst']=[[0.0,float(b)]] if b else None
            if d['burst'] or any(x[1] for x in d.get('rate_per_s_by_effect_age') or []): o[q]=d
        return dict(file=PM['effects'].get(cf['fx'],{}).get('file'),emitters=o)
    MR=[]; VS=[]; done=set()
    for c,t,m in ev:
        H=RM.on(m); again={h.dst[1].g for h in H if h.dst and h.act==C.AGAIN}
        for h in H:
            if not h.dst or h.act!=C.ON or room(h.dst[0]) not in BR: continue
            p,x=h.dst; U=RM.under(p,x); lamps=[(y,RM.place(y)[0]) for y in U if any(a=='Light' and b=='Point' for a,b,v in RM.comp(y))]
            for y in U:
                f=RM.fx(y)
                if not f: continue
                q,s=RM.place(y); k=(c,round(t+h.delay,3),y.g)
                if k in done: continue
                done.add(k)
                if re.search('controller_(vine|wagon)',f): VS.append((c,t+h.delay,f,q,room(p))); continue
                cfg=next((g for a,g in CF.get(f,()) if near(a,q[9:12])),None)
                if not cfg: continue
                a=x.g in again or 'tower01_model' in f
                e=lit.get(cfg) or lit.setdefault(cfg,once(cfg)); kit='-'
                if e['emitters'] and (a or not left[cfg]): kit='scene_lit_'+cfg; E[kit]=e
                lp=min(lamps,key=lambda z:max(abs(u-v) for u,v in zip(z[1][9:12],q[9:12])),default=None) if f.find('smoke')<0 else None; lp='%s %s'%(lp[0].n.replace(' ','_'),' '.join('%.6g'%round(100*v,1) for v in(lp[1][9],lp[1][11],lp[1][10]))) if lp else '- 0 0 0'
                MR.append((c,t+h.delay,'M c5130 %d %s %d %s %s %s %s %s %s %s'%(c,tm(t+h.delay),a,cfg if left[cfg] else '-',P3(q[9:12]),ax(q),kit,'6' if kit!='-' else '0',lp,room(p))))
    seen={k[2] for k in done}
    for p,T in RM.T.items():
        if room(p) not in BR: continue
        by={x.i:x for x in T}
        for y in T:
            f=RM.fx(y); z=y; off=False
            if not f or y.g in seen or not re.match('m02_01_flowerpots',f): continue
            while z: off|=bool(z.fl&1) or any(l[0]==0xa606db74 and l[4]==C.OFF and l[3] and l[3][1] is z for l in RM.out(z)); z=by.get(z.p)
            q=RM.place(y)[0]; cfg=next((g for a,g in CF.get(f,()) if near(a,q[9:12])),None)
            if not off or not cfg: continue
            U=RM.under(p,by.get(y.p) or y); lp=next((RM.place(z)[0] for z in U if any(a=='Light' and b=='Point' for a,b,v in RM.comp(z))),None); ln=next((z.n for z in U if any(a=='Light' and b=='Point' for a,b,v in RM.comp(z))),None)
            MR.append((9e9,0,'M - 0 0 0 %s %s %s - 0 %s %s'%(cfg if left[cfg] else '-',P3(q[9:12]),ax(q),'%s %s'%(ln.replace(' ','_'),' '.join('%.6g'%round(100*v,1) for v in(lp[9],lp[11],lp[10]))) if lp is not None and left[cfg] else '- 0 0 0',room(p))))
    J=load(X+'gameplay_fx.json')['effects']; h_=F.text_of('fxp_export'); q_={'__file__':R+'tools/fxp_export.py'}; exec(h_[:h_.index('\nat={}')].replace('executioner|','').replace('pts=pts[::3]; ',''),q_); add=[]; nM=sum(l.startswith('M ') for l in out); cid={f:hashlib.md5(json.dumps([f,[1,1,1],{}]).encode()).hexdigest()[:8] for f in {v[2] for v in VS}}
    for f in cid:
        e=json.loads(json.dumps(J[f])); e['emitters']={('parent' if n.strip()=='parent sm' else n):d for n,d in e['emitters'].items()}; q_['J']={**q_['J'],f:e}
        for d in e['emitters'].values():
            m=d.get('start_mesh'); s=m and F.surface(m)
            if s and not s.get('error'): q_['SM'][m.split('/')[-1]]=s
    q_['NM'][0]=nM; q_['at']={i:(0,0,0) for i in cid.values()}; q_['out'][:]=[]; [q_['emit'](i,dict(fx=f,box_scale=[1,1,1],values={},emitters={})) for f,i in sorted(cid.items())]; add+=q_['out']; nM+=sum(l.startswith('M ') for l in q_['out'])
    for c,t,f,q,r in VS: add.append('P Boletaria %s %s %s'%(cid[f],P3(q[9:12]),ax(q))); MR.append((c,t+1e-4,'M c5130 %d %s 1 %s %s %s - 0 - 0 0 0 %s'%(c,tm(t),cid[f],P3(q[9:12]),ax(q),r)))
    MR=[l for _,_,l in sorted(MR,key=lambda z:(z[0],z[1]))]
    num=lambda x:(x.get('mean') or 0) if isinstance(x,dict) else (x or 0); r3=lambda p:' '.join('%.0f'%v for z in p for v in z); g=q_
    def surf(m,k):
        import cmsh; a=cmsh.read(F.mesh_file(m)); t=np.asarray(a['pos'],float)[np.asarray(a['idx']).reshape(-1,3)]; w=np.linalg.norm(np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]),axis=1); return at(t,rng.choice(len(t),k,p=w/w.sum()),bary(rng,k))[:,[0,2,1]]*100
    for n in(1,2,3):
        f=SCAF%n; cfg=next((c for c,v in PM['configs'].items() if v['fx']==f),None)
        if not cfg or 'C '+cfg not in out: print('no set',f); continue
        Z={int(i):o for i,o in M_[f].items() if not o.get('sim_error')}; par={i:surf(o['start_mesh'],min(int(sum(x[1] for x in o['births'])),o['max'])) for i,o in Z.items() if o['name'].startswith('parent')}; mine=[]; first=[]
        def one(i,d): g['J'][f]={'emitters':{'%d %s'%(i,d['name']):d}}; g['out'][:]=[]; g['emit'](cfg,{'fx':f,'emitters':{}}); return [l for l in g['out'] if l[0]=='E']
        for i,o in sorted(Z.items()):
            if i in par: continue
            if o['parent'] in par: Q=par[o['parent']]; j=[v for v in o['jit'] if v]; jit=abs(j[2])*100 if len(j)>3 and abs(j[2]+j[3])<1e-6 and abs(j[2])<.5 else 0; Q=np.repeat(Q,max(1,48//len(Q)) if jit else 1,0); Q=Q+(rng.random(Q.shape)*2-1)*jit; rate=o['rate']*len(par[o['parent']])
            else: Q=surf(o['start_mesh'],160); rate=o['rate']
            d=dict(o,child_of_parent=False,start_mesh=None,rate_per_s=rate,burst=0,max_alive=o['max'],start_cm={a:0 for a in 'xyz'}); b=int(sum(x[1] for x in o['births']))
            for l in one(i,d) if rate>0 else (): w=l.split(' '); w[10:16]=['0']*6; w[36]=str(nM); w[37]='%.0f'%np.abs(Q).max(); add.append('M '+r3(Q)); nM+=1; mine.append(' '.join(w))
            if b and o['name'] in ONCE: l=one(i,dict(d,rate_per_s=b/max(.05,num(o['life_s'])),max_alive=b))[0]; w=l.split(' '); w[7]=str(b); p=surf(o['start_mesh'],120); w[10:16]=['%.4g'%v for a in range(3) for v in(p[:,a].min(),p[:,a].max())]; w[36]='-1'; w[37]='0'; w[38]='1'; first+=[' '.join(w),'G 0 0 0 0 0 0 -1 0 2 0 0 0.001 %d'%b,'Mp '+r3(p)]
        a=out.index('C '+cfg); b=a+1
        while b<len(out) and out[b][:2] in('E ','Z '): b+=1
        print(f,'layers',b-a-1,'->',len(mine),'at the start',len(first)//3); out[a+1:b]=mine
        if first and 'scene_lit_'+cfg in E: E.pop('scene_lit_'+cfg); CL+=['C g:scene_lit_'+cfg]+first
    write('fxp_Boletaria.txt',out+[MARK[0]]+add+[MARK[1]])
    A,gust,em=pieces(M_); BRK=np.array([p['t'][:3] for p in load(D+'brk_Boletaria.json')['places']]); SC=without(read('scene_Boletaria.txt')); have={l.split(' ')[1] for l in SC if l.startswith('R ')}; RR=[]; WR=[]; JR=[]; DR=[]; cnt=collections.Counter(); MOD={}; miss=0
    FS=read('fxg_scene.txt'); i=FS.index('C g:scene_burn_banner_fire')+1; BN=[]
    while FS[i][:1] in('E','G','X'): BN.append(FS[i]); i+=1
    LAY=[(BN[k].split(' '),BN[k+1].split(' ')) for k in range(0,len(BN),2)]; assert all(a[0]=='E' and b[0]=='G' for a,b in LAY); m=mask()
    def ctl(x):
        v=next((v for a,b,v in RM.comp(x) if b=='BurnController'),{}); q=(v.get('#f4379f69') or {}).get('R'); return v.get('#b8237071') or 10.,C.curve(q) if isinstance(q,str) and len(q)>50 else (lambda t:1.)
    fire=[]
    for c,t,ms in ev:
        for h in RM.on(ms):
            if h.act==C.FIRE:
                if h.dst: fire.append((c,t+h.delay,*h.dst))
                else: miss+=1
            elif h.act==C.TRIGGER and h.dst and h.dst[1] is not h.src:
                fire+=[(c,t+h.delay+l[5],*l[3]) for l in RM.out(h.dst[1]) if l[4]==C.FIRE and l[3]]
    seen=set()
    for c,t,p,x in fire:
        k=(c,round(t,3),x.g)
        if k in seen: continue
        seen.add(k); q,s=RM.place(x); mo=RM.model(x); n=mo and mo.split('/')[-1][:-5]
        if x.n in('Destructible_Asset','Bumpable_Asset'):
            d=np.linalg.norm(BRK-np.array([q[9]*100,q[11]*100,q[10]*100]),axis=1); k=int(np.argmin(d))
            if d[k]>1: print('no breakable at',x.n,x.i,round(float(d[k]),1)); continue
            WR.append('W c5130 %d %s %d'%(c,tm(t),k))
            if str(k) not in have:
                dust=next((RM.fx(y) for y in RM.under(p,x) if (RM.fx(y) or '').startswith('generic_dust')),None) if x.n=='Destructible_Asset' else None; have.add(str(k)); RR.append('R %d 0 %s %s 1 %s'%(k,P3(q[9:12]),ax(q),'%s %s %s 1'%(dust,P3(q[9:12]),ax(q)) if dust else '- 0 0 0 %s 1'%ONE))
            continue
        if not mo: continue
        ln,cu=ctl(x)
        if 'banner_drape' in n:
            tr,uv=shape(mo); name='scene_burn_'+n[:-9]; CL+=climbing(name,tr,uv,lambda z,cu=cu,ln=ln:cu(z/ln),ln,LAY,m,np.random.default_rng(5)); DR.append('B c5130 %d %s %d %s %s %s'%(c,tm(t),ln,P3(q[9:12]),ax(q),name)); continue
        if n not in MOD:
            tr,_=shape(mo); nr=np.cross(tr[:,1]-tr[:,0],tr[:,2]-tr[:,0]); MOD[n]=(tr,nr*(1 if np.einsum('ij,ij->i',tr[:,0]-tr.mean((0,1)),nr).sum()>=0 else -1))
        tr,nr=MOD[n]; ar=np.linalg.norm(nr,axis=1)/2; up=nr@np.array([q[1],q[4],q[7]])>1e-9; sh=float(ar[up].sum()/ar.sum()); w_=ar*up; Q=at(tr,rng.choice(len(tr),120,p=w_/w_.sum()),bary(rng,120)); cnt[n]+=1; name='scene_burn_orange_%s_%d'%(n,cnt[n]); NEW.append('C g:'+name)
        for a,b in A:
            w=a.split(' '); z=b.split(' '); rate=float(z[1])*sh; edge=w[1].startswith('ember'); tb=table(rate,edge,cu,ln); life=float(w[9]); w[7]=str(max(4,int(np.ceil(tb[-1][1] if edge else rate*life*1.15))) if not w[1].startswith('fire_large') else max(8,int(np.ceil(gust*sh*life)))); w[10:16]=['%.4g'%v for v in BOX(Q)]; NEW+=[' '.join(w),'G 0 0 %s %d '%(' '.join(z[3:9]),len(tb))+' '.join('%.4g'%v for y in tb for v in y),MP(Q)]
        JR.append('J c5130 %d %s %.4g %s - W %s %s %.3g'%(c,tm(t),ln if ln<20 else 10,name,P3(q[9:12]),ax(q),sum(s)/3))
    IR=[]
    for p,T in RM.T.items():
        c=next((c for c,s in bridges.items() if room(p) in s and room(p) in BR),None)
        if c: IR+=['I %d %s'%(c,P3(RM.place(x)[0][9:12])) for x in T if re.match('red_dragon_impact_',RM.fx(x) or '')]
    write('scene_Boletaria.txt',SC+[MARK[0]]+RR+IR+MR+JR+WR+DR+[MARK[1]]); print({k:len(v) for k,v in dict(R=RR,I=IR,M=MR,J=JR,W=WR,B=DR).items()},'targets in no room',miss)
    for mo,cu in sorted(banners().items(),key=lambda z:clothname(z[0])):
        n=clothname(mo)
        if 'C g:'+n not in CL: tr,uv=shape(mo); CL+=climbing(n,tr,uv,cu,cu.keys[-1][0],LAY,m,np.random.default_rng(5))
    keep=[]; skip=False
    for l in FS:
        if l.startswith('C '): skip=l[4:].startswith(OURS)
        if not skip: keep.append(l)
    while keep and not keep[-1].strip(): keep.pop()
    write('fxg_scene.txt',keep+rows(E)+NEW+CL)
    j=load(X+'scene_fx.json'); j['effects']={k:v for k,v in j['effects'].items() if not k.startswith(('lit_','scene_burn_orange'))}; j['effects'].update({k[6:]:v for k,v in E.items()}); j['effects']['scene_burn_orange']=dict(file=next(f for f in F.all_effects() if f.endswith('/'+ORANGE)),emitters=em); F.keep(X+'scene_fx.json',j)
    Fr=[l for l in without(read('fxframe.txt')) if l.strip() and not l.startswith('W scene_burn_')] if os.path.exists(D+'fxframe.txt') else []; cur=''; k=0; Fr.append(MARK[0])
    for l in read('fxg_scene.txt'):
        w=l.split(' ')
        if w[0]=='C': cur=w[1][2:]; k=0
        elif w[0]=='E':
            if cur.startswith('scene_burn_') and cur not in('scene_burn_banner_fire','scene_burn_banner_magic'): Fr.append('W %s %d %s 2 0 0'%(cur,k,w[1]))
            k+=1
    write('fxframe.txt',Fr+[MARK[1]])
def side():
    import fxlit as K; key=lambda cur,w:K.fnv('|'.join([cur,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])])); S=collections.OrderedDict(); cur=''
    for l in read('fxg_scene.txt'):
        w=l.split()
        if w[:1]==['C']: cur=w[1]; S[cur]=[]
        elif w[:1]==['E'] and len(w)>46: S[cur].append((w,'%016x'%key(cur,w)))
    pic=lambda w:w[1].lstrip('%&'); nth=lambda L:[(pic(w),sum(pic(q[0])==pic(w) for q in L[:i])) for i,(w,_) in enumerate(L)]
    for f in('fxlit.txt','fxtwo.txt','fxturn.txt'):
        L=[l for l in without(read(f)) if l.strip()]; H={}
        for l in L:
            w=l.split()
            if len(w)>2 and w[0]!='#': H.setdefault(w[1],[]).append(w)
        new=[]
        for c,q in S.items():
            b='g:scene_burn_banner_fire' if c.startswith(('g:scene_burn_bol_banner','g:scene_burn_cloth_')) else 'g:scene_flowerpot_flareup_start' if c.startswith('g:scene_lit_') else 'g:scene_burn_piece_fire' if c.startswith('g:scene_burn_orange') else None
            if not b or b not in S: continue
            B={}; [B.setdefault(z[0],S[b][i][1]) for i,z in enumerate(nth(S[b]))]
            for (w,h),z in zip(q,nth(q)):
                if h in H or z[0] not in B: continue
                r=H.get(B[z[0]])
                if r: new+=[' '.join([r_[0],h]+r_[2:]) for r_ in r]; H[h]=r
        write(f,L+[MARK[0]]+new+[MARK[1]]); print(f,'rows of a neighbour',len(new))
if __name__=='__main__': globals()[sys.argv[1]](*sys.argv[2:])
