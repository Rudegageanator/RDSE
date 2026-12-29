import sys,os,io,contextlib,json,struct,glob,collections; R='E:/DemonsSouls/source/nexus_ue/'
def tables_():
    import fx_arena_sets as Z; globals().update({k:v for k,v in vars(Z).items() if k[0]!='_'})
def place(s):
    import numpy as np; tables_(); c,k,t=SETS[s]
    if not isinstance(c,str): M=np.eye(4); M[:3,3]=(c,k,t); return M
    p,y=BOSS[c]; a=np.radians(y); B=np.eye(4); f=np.array([np.cos(a),0,np.sin(a)]); B[:3,2]=-f; B[:3,1]=(0,1,0); B[:3,0]=np.cross(B[:3,1],B[:3,2]); B[:3,3]=p
    sys.path[:0]=[R+'tools']; import clip_frames as CF
    n=NR.get(s,s[-5:]); d=next(x for x in CF.frames(c)[k] if abs(x['t']-t)<.003 and (s in str(x['fx']) or n in str(x['fx']))); return B@CF.world(c,k,t,d)
def fields():
    import numpy as np; V={}
    def vol(n):
        if n not in V:
            b=open((glob.glob('E:/DemonsSouls/data/textures_dds/textures/vfx/vector_field/*/_ps5/%s.dds'%n) or glob.glob('E:/DemonsSouls/data/textures_dds/particles/character/*/_ps5/%s.dds'%n))[0],'rb').read(); h,w=struct.unpack_from('<2I',b,12); d=struct.unpack_from('<I',b,24)[0]; V[n]=np.frombuffer(b,np.uint8,w*h*d*4,148).reshape(d,h,w,4).astype(np.float32)/255
        return V[n]
    return vol
def engine():
    if 'DR' in globals(): return
    a=sys.argv; sys.argv=['x']; sys.path[:0]=[R+'out',R+'out/fxaudit',R+'tools']; os.chdir(R+'out'); g=globals()
    with contextlib.redirect_stdout(io.StringIO()):
        import numpy as np,fx2_map,fx2_run,fx2_place,fx2_dragon,fx2_game,fx2_sim,fx2_all,sim_all
    g.update(np=np,RN=fx2_run,FP=fx2_place,DR=fx2_dragon,GM=fx2_game,SSM=fx2_sim,AL=fx2_all,SA=sim_all); sys.argv=a; DR.vol=fields()
    def go(e,stage,now,part=None,eage=None,rnd=None,pre=None,parent=None):
        m=AL.setup(e,now=now); m.now=int(round(now*1000)); AL.base(m,e); m.u(4,0,m.now); m.u(6,196,(getattr(AL.go,"start",5000)))
        for o,v in (part or {}).items(): m.u(8 if stage==2 else 25,o,v)
        if rnd is not None: rnd(m)
        if pre: pre(m)
        n=next((x[:-5] for x in e['tex'] if 'sdf' in x or 'falseking_arena' in x),None); tx=DR.sampler(n) if n else (lambda q:[.5]*4)
        m.st={}; s=[0]*256; s[1]=1<<8; v=[0]*256; AL.prog(e['prog']+'_%d'%stage)['run'](s,v,m.LD,m.ST,tx,{},m.AT); o={}
        for (k,q),x in m.st.items(): o.setdefault(k,{})[q]=x
        return m,o
    SSM.go=go; ORG=[None]
    def back(P):
        if not P or 0 not in P: return P
        fl,u=FP.fl,FP.u; o=DR.CUR['at'] if ORG[0] is None else ORG[0]; Q=dict(P); a=DR.CUR['R'].T@(np.array([fl(P.get(q,0)) for q in(0,4,8)])-o); v=DR.CUR['R'].T@np.array([fl(P.get(q,0)) for q in(16,20,24)])
        for q,x in zip((0,4,8,16,20,24),[*a,*v]): Q[q]=u(float(x))
        return Q
    DR.back=back
    prep0=DR.prep
    def prep(e,T,seed):
        q=prep0(e,T,seed); pa=DR.PARENT.get((DR.EFF[0],seed%DR.PN)) if DR.PARENT.get(DR.EFF[0]) else None; ORG[0]=np.array([FP.fl(pa.get(o,0)) for o in(0,4,8)]) if pa else None; return q
    DR.prep=prep
    def track(e,now,T={},seed=1,idx=0,dt=1/60,maxs=20,every=1):
        P,o=DR.TR0(e,now,DR.prep(e,T,seed),seed,idx,dt,maxs,every); O=[]; z=DR.CUR['at'] if ORG[0] is None else ORG[0]
        for t,p,q,m in o:
            if q: q=dict(q); q['p']=list(DR.CUR['R'].T@(np.array(q['p'],float)-z))
            O.append((t,back(p),q,m))
        return back(P),O
    FP.spawn=DR.spawn; FP.track=track; DR.track=track; FP.pstate=lambda x:back(DR.PS0(x)); g['ORG']=ORG
def parents(f,e,M):
    DR.PARENT.clear(); up=struct.unpack_from('<I',e['raw'],0x1C)[0]
    if up==0xffffffff: return None
    q=FP.emitters(f)[up]; T0={'u':.5,'par':FP.par(q),'scale':(1.,1.,1.),'burst_index':-1,'cam':10.}; FP.env(q); got=k=0
    while got<DR.PN and k<DR.PN*30:
        k+=1; T=dict(T0); age=[.001,.03,.07,.1,.15,.2,.3,.4][k%8]; T['start']=int(20000-1000*age); T['frac']=(k*.618)%1; sd=got+1
        try: m,g=DR.SP0(q,20.,DR.prep(q,T,sd),sd+1000*k,(k*37)%64); P=DR.PS0(g)
        except Exception: continue
        L=FP.fl(P[32]) if P else 0
        if not L>0: continue
        try: _,tr=DR.TR0(q,20.,DR.prep(q,T,sd),sd+1000*k,(k*37)%64,max(1/60,min(L,10)/40),min(L,10)); tr=[p for t,p,_,_ in tr if p and 0 in p]; P=tr[int(len(tr)*((k*.382)%1)*.5)] if tr else P
        except Exception: pass
        DR.PARENT[(f,sd%DR.PN)]={o:x for o,x in P.items() if o<256}; got+=1
    if got: DR.PARENT[f]=True
    return up,got,k
def job(a):
    s,i,M,skin=a; engine(); np_=np
    with contextlib.redirect_stdout(io.StringIO()):
        f=s; p=next((q for q in glob.iglob(RN.P+'**/%s.cprt'%s,recursive=True))); p=os.path.relpath(p,RN.P)[:-5].replace('\\','/')
        if p not in RN.F: RN.F.append(p)
        M=np_.array(M); DR.cfg=lambda seed: dict(at=M[:3,3],R=M[:3,:3],wind=M[:3,3],imp=M[:3,3],light=M[:3,3]); DR.EFF[0]=f; e=FP.emitters(f)[i]; ORG[0]=None; q=parents(f,e,M); r=SA.job((f,i,skin))
    r[2]['parents']=q; return s,i,r[1],r[2]
def young(who):
    sys.path[:0]=[R+'tools']; import fx_world as W; S,_,_=W.tables(who); a=sys.argv; N=W.names_of(list(YOUNG),S); W.engine(); np=W.np; FP,DR=W.FP,W.DR; fl=FP.fl; T={}; D=R+'out/next/%s/src/Content/Ds/Data/'%who
    for s,(nm,end) in YOUNG.items():
        p=W.FILES[s]; W.RN.F.append(p) if p not in W.RN.F else None; E=FP.emitters(s); J=W.jsons(s)['emitters']
        for r,(x,m) in enumerate(zip(S[s],N[s])):
            if m not in nm: continue
            e=next((e for e in E if e['name']==m),None) or E[list(J).index(m)]; B=[]; W.CUR[0]=W.FR['I']
            for k in range(48):
                now=20.+k*.137; A={'u':.5,'start':int(round(1000*(now-end*(k%12+.5)/12))),'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':float(J[m].get('curves_measured_with_camera_at_m') or 3.),'frac':(k*.618)%1}
                try: FP.env(e); mm,g=DR.SP0(e,now,DR.prep(e,A,k+1),k+1,(k*37)%64); P=FP.pstate(g)
                except Exception: continue
                if P and 0 in P and fl(P[32])>0: B.append([100*fl(P[c]) for c in(0,8,4)])
            if len(B)<8: print(s,m,'only',len(B),'born'); continue
            B=np.array(B); lo,hi=B.min(0),B.max(0); f=T.setdefault(x['f'],open(D+x['f'],encoding='utf8').read().split('\n')); assert f[x['n']-1]==x['l']; w=x['l'].split(); w[10:16]=['%.4g'%v for q in range(3) for v in(lo[q],hi[q])]
            print('  %-46s %-26s row %d %s:%d start %s -> %s'%(s[-46:],m,r,x['f'],x['n'],' '.join(x['l'].split()[10:16]),' '.join(w[10:16]))); f[x['n']-1]=' '.join(w)
    for n,f in T.items(): open(D+n,'w',encoding='utf8',newline='\n').write('\n'.join(f)); print(D+n)
def rows(who):
    import copy; sys.path[:0]=[R+'tools']; import fx_world as W; J=json.load(open(R+'export_fx2/arena_fx.json',encoding='utf8')); S,_,_=W.tables(who); a=sys.argv; sys.argv=['x']; rec=[]
    with contextlib.redirect_stdout(io.StringIO()): WA,ns=W.writer()
    L0=ns['layer']
    def lay(d,m,par,ems): n=len(ns['out']); r=L0(d,m,par,ems); rec.append((m,[x.rstrip('\n') for x in ns['out'][n:]])); return r
    ns['layer']=lay; D=R+'out/next/%s/src/Content/Ds/Data/'%who; T={}; X={}
    def lines(s,j):
        rec.clear()
        with contextlib.redirect_stdout(io.StringIO()): WA.effect(ns,s,copy.deepcopy(j),skip=[])
        return dict(rec)
    for s in SETS:
        j0=W.jsons(s); em=list(j0['emitters']); new=J[s]['emitters']; ne=list(new); fl=FLOOR.get(s,()); ag=AGAIN.get(s,()); j1=copy.deepcopy(j0); c=SETS[s][0]
        up=0 if not isinstance(c,str) else 100*(J[s]['place'][1][3]-BOSS[c][0][1])
        for i in(*fl,*ag):
            m=ne[i]
            if m not in j1['emitters']: print(s,'no old layer',m); continue
            o=j1['emitters'][m]; o.update({k:copy.deepcopy(v) for k,v in new[m].items() if v is not None and k not in('parents','sim_error')})
        A,B=lines(s,j0),lines(s,j1); wo=WORLD.get(s,())
        for name in([s,'015002'] if s.endswith('015002') else [s]):
            nm=W.names_of([s],{s:S[name]})[s] if name==s else [m for x in S[name] for m in ne if x['l'].split()[1]==(B[m][0].split()[1] if B.get(m) else '')]; X[name]={}
            for r,(x,m) in enumerate(zip(S[name],nm)):
                i=ne.index(m); fx=7 if i in fl else 3 if wo=='all' or i in wo else 0
                if fx: X[name][r]=fx
                if i not in fl and i not in ag: continue
                w=B[m][0].split(); f=T.setdefault(x['f'],open(D+x['f'],encoding='utf8').read().split('\n')) if x['f'] in T or os.path.exists(D+x['f']) else None; assert f is not None,x['f']
                if i in fl: w[14:16]=['%.4g'%(float(q)+up) for q in w[14:16]]
                assert f[x['n']-1]==x['l'] and f[x['n']]==x['more'][0]; g=B[m][1].split(); old=x['more'][0].split(); base=A[m][1].split()
                if len(old)>len(base): g+=old[len(base):]
                print('  %-46s %-24s row %d %s:%d start %s -> %s fixed %d'%(name[-46:],m[:24],r,x['f'],x['n'],' '.join(x['l'].split()[10:16]),' '.join(w[10:16]),fx)); f[x['n']-1]=' '.join(w); f[x['n']]=' '.join(g)
    for n,f in T.items(): open(D+n,'w',encoding='utf8',newline='\n').write('\n'.join(f)); print(D+n)
    json.dump(X,open(R+'export_fx2/arena_fixed.json','w'),indent=0); sys.argv=a; print({k:len(v) for k,v in X.items()})
if __name__=='__main__' and sys.argv[1:2]==['rows']: tables_(); rows(sys.argv[2]); young(sys.argv[2])
elif __name__=='__main__':
    import multiprocessing as mp; tables_(); A=sys.argv[1:] or list(SETS); p=R+'export_fx2/arena_fx.json'; J=json.load(open(p,encoding='utf8')) if os.path.exists(p) else {}; engine(); jobs=[]
    for s in A:
        q=os.path.relpath(next(glob.iglob(RN.P+'**/%s.cprt'%s,recursive=True)),RN.P)[:-5].replace('\\','/'); RN.F.append(q) if q not in RN.F else None; M=place(s); print(s,'at',M[:3,3].round(2),'up',M[:3,1].round(2),flush=True); M[:3,:3]=np.eye(3)
        jobs+=[(s,e['i'],M.tolist(),False) for e in FP.emitters(s)]
    W=collections.defaultdict(dict)
    with mp.Pool(7,maxtasksperchild=6) as P:
        for s,i,n,o in P.imap_unordered(job,jobs,1): W[s][i]={k:v for k,v in o.items() if k!='index'}
    for s,w in W.items(): J[s]=dict(emitters=GM.named(s,w),place=[[round(x,4) for x in r] for r in place(s).tolist()])
    json.dump(J,open(p,'w',encoding='utf8'),indent=0)
    for s in W:
        print('==',s)
        for m,x in J[s]['emitters'].items(): print('   %-26s parents %s samples %s life %s start %s | end of the way %s | err %s'%(m[:26],x.get('parents'),x.get('samples'),(x.get('life_s') or {}).get('mean') if isinstance(x.get('life_s'),dict) else x.get('life_s'),{k:(round(v['min']),round(v['max'])) for k,v in (x.get('start_cm') or {}).items() if isinstance(v,dict) and v.get('min') is not None},((x.get('curves') or [{}])[-1]).get('move'),x.get('sim_error')))
