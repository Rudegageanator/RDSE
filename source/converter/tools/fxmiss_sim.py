import sys,os,json,random,struct,collections
O='E:/DemonsSouls/source/nexus_ue/out'; T_='E:/DemonsSouls/source/nexus_ue/tools'; sys.path[:0]=[O,T_]; os.chdir(O)
import numpy as np, _uvmask as UM
from PIL import Image
import fx2_map as MP, fx2_png as PN
J={}
for f in ('../export_fx2/gameplay_fx.json','fxaudit/all_fx.json','fxwire/fx_new.json'):
    d=json.load(open(f,encoding='utf8')); d=d.get('effects',d)
    for k,v in d.items(): J.setdefault(k,v)
if os.path.exists('fxmiss/sim_list.json'):
    for k,p in json.load(open('fxmiss/sim_list.json')).items(): J.setdefault(k,dict(file=p,emitters={}))
for v in J.values():
    if v.get('file') and v['file'] not in MP.F: MP.F.append(v['file'])
from fx2_place import *
import fx2_place as FP, fx2_sim as S, fx2_game as GM
M={}; CUR={}; CNT=collections.Counter(); SD={}
def mfile(s):
    p=s.replace('$/','E:/DemonsSouls/data/models/').replace('****/',''); d,b=os.path.split(p); return d+'/_cmn/'+b
def weights(s):
    p=mfile(s); return os.path.exists(p) and b'WNOB' in open(p,'rb').read()
def mesh(p):
    if p not in M:
        f=mfile(p); r,T,st=UM.load(f); b=open(f,'rb').read(); base=b.find(b'0SOP')-8; n=len(r['pos']); two=lambda x: np.zeros((n,2)) if x is None else x
        col=lambda t,d: np.frombuffer(b,np.uint8,n*4,base+st[t][2]).reshape(-1,4)/255. if t in st else np.full((n,4),d); q=np.stack([((r['qut']>>(10*k))&1023)/1023. for k in range(3)],1)
        A=np.frombuffer(b,np.float32,st['SAT_'][3]//4,base+st['SAT_'][2]) if 'SAT_' in st else None
        M[p]=(np.asarray(r['idx']).reshape(-1,3),A,{1:r['pos'],2:col('COL0',1.),3:col('COL1',0.),4:r['uv0'][:,:2],5:two(T['TEX1']),6:two(T['TEX2']),7:col('COL2',1.),8:q,9:r['pos'],10:two(T['TEX3'])})
    return M[p]
PIC={}
def pic(p):
    if p not in PIC:
        q='E:/DemonsSouls/data/textures_dds/'+p[2:].replace('****/','_ps5/')[:-5]+'.dds'; t='fxmiss/tex_%d.png'%os.getpid()
        PIC[p]=np.asarray(PN.dds(q,t)[0].convert('RGBA'))/255.; os.remove(t)
    return PIC[p]
def lookup(e):
    ex=[p for p in e['paths'] if p.endswith('.ctxr')][1:]; fl=[p for p in ex if 'sdf' not in p and 'collision' not in p and 'nxyz' not in p]; vo=next((p for p in ex if 'sdf' in p),None); vs=None
    if vo:
        try:
            import fx2_dragon as DR; k=vo.split('/')[-1][:-5]
            if k not in DR._V:
                b=open('E:/DemonsSouls/data/textures_dds/'+vo[2:].replace('****','_ps5')[:-5]+'.dds','rb').read(); h,w=struct.unpack_from('<2I',b,12); d=struct.unpack_from('<I',b,24)[0]
                if struct.unpack_from('<I',b,128)[0]!=28: raise ValueError('volume format')
                DR._V[k]=np.frombuffer(b,np.uint8,w*h*d*4,148).reshape(d,h,w,4).astype(np.float32)/255
            vs=DR.sampler(k)
        except Exception as x: vs=None
    A=None
    if fl:
        try: A=pic(fl[0])
        except Exception as x: A=None
    def f(q):
        if len(q)>=3 and vs: return vs(q)
        if A is None or any(x!=x or abs(x)>1e6 for x in q[:2]): return [.5]*4
        h,w=A.shape[:2]; return [float(x) for x in A[int((q[1]%1)*h)%h,int((q[0]%1)*w)%w]]
    return f
_mb=S.meshbind
def mb(m):
    _mb(m)
    if 't' not in CUR: return
    for sl,X in CUR['t'].items():
        o=16*sl; seg=42 if sl==1 else 200+sl; w=X.shape[1]; m.u(40,o,0); m.u(40,o+4,(seg<<8)|((4*w)<<16)); m.u(40,o+8,3); m.u(40,o+12,3<<28)
        for i in range(3):
            for j in range(w): m.f(seg,4*w*i+4*j,float(X[i][j]))
S.meshbind=mb
_sp,_tr=S.spawn,S.track; TRY=400
def prep(e,T,fs=None):
    T=dict(T); cbs=struct.unpack_from('<I',e['raw'],0)[0]; old=T.get('pre')
    T['pre']=lambda m:([m.u(2,q,0) for q in range(cbs,cbs+4096,4)],old and old(m),fs is not None and m.f(3,0,fs)); T['tex']=e.setdefault('look',lookup(e)); return T
def tri(p,rnd):
    I,A,X=mesh(p); q=I[rnd.randrange(len(I)) if A is None else min(int(np.searchsorted(A,rnd.random(),side='right')),len(I)-1)]; CUR['t']={sl:x[q] for sl,x in X.items()}
SEEK=[False]
def spawn2(e,now,T={},seed=1,idx=0,iv=(0,0,1.0)):
    p=next((p for p in e['paths'] if p.endswith('.cmsh')),None)
    if not p: CUR.clear(); return _sp(e,now,T,seed,idx,iv)
    rnd=random.Random(seed*7919+idx); T0=T; st=T.get('start',5000)
    for k in range(TRY*(12 if SEEK[0] else 1)):
        tri(p,rnd); fs=rnd.random(); T=prep(e,T0,fs); sd=seed+k*131; nw=now+k*.0173; T['start']=st+(int(1000*k*.0173) if FP.AGES and k%4 else 0)-(k*7%40 if FP.AGES else 0); nw=nw if not FP.AGES or k%4 else now; r=_sp(e,nw,T,sd,idx,iv); CNT['try']+=1
        if pstate(r[1]) and (not SEEK[0] or any(y[2] and y[2]['op']>.002 for y in _tr(e,nw,dict(T),seed=sd,idx=idx,dt=.08,maxs=1.2)[1])): CNT['born']+=1; SD[seed,idx]=(sd,CUR['t'],nw,T['start'],fs); return r
    SD[seed,idx]=(seed,CUR['t'],now,st,None); return r
def track2(e,now,T={},seed=1,idx=0,**k):
    if any(p.endswith('.cmsh') for p in e['paths']): sd,CUR['t'],now,st,fs=SD.get((seed,idx),(seed,CUR.get('t'),now,T.get('start',5000),None)); T=prep(e,T,fs); T['start']=st; return _tr(e,now,T,seed=sd,idx=idx,**k)
    CUR.clear(); return _tr(e,now,T,seed=seed,idx=idx,**k)
for m_ in (FP,GM): m_.spawn=spawn2; m_.track=track2
GM.meshbox=lambda R:None
import fx2_move as MV
CURP={}; _mats,_rate=MV.mats,MV.rate
def mats2(T):
    f=_mats(T)
    def g(m):
        f(m)
        for k,x in CURP.items(): m.u(5,220+k,x); m.u(6,220+k,x)
    return g
def rate2(e,age,v=0.):
    CURP.clear(); CURP.update(par(e)); a,b=(MV.mcont(e,age,v=v,h=h)[1] for h in(2.9e-7,1.1e-7)); return float('%.4g'%a) if abs(a)>2e4 and abs(a-b)<.02*abs(a) else _rate(e,age,v=v)
MV.mats,MV.rate=mats2,rate2
def share(e,AG,n=1500):
    p=next(p for p in e['paths'] if p.endswith('.cmsh')); P=par(e); env(e); rnd=random.Random(5); b=0
    for k in range(n):
        tri(p,rnd); T=prep(e,{'u':.5,'start':int(1000*(20+k*.0173)-1000*(AG[k%len(AG)]+rnd.random()*.05)) if AG else 5000,'par':P,'burst_index':-1,'cam':20.,'frac':rnd.random()},rnd.random())
        try: b+=bool(pstate(_sp(e,20+k*.0173,T,k+1,k*37%64)[1]))
        except Exception as x: return None
    return share(e,AG,8000) if n<8000 and 0<b<n*.03 else b/n
def vis(e,n=100):
    P=par(e); v=b=0
    for k in range(n):
        T=dict(u=.5,start=5000,par=P,scale=(1.,1.,1.),burst_index=-1,cam=20.)
        try:
            if not pstate(spawn2(e,20.,T,seed=101+k,idx=k%64)[1]): continue
            _,o=track2(e,20.,T,seed=101+k,idx=k%64,dt=.08,maxs=1.2)
            if o: b+=1; v+=any(y[2] and y[2]['op']>.002 for y in o)
        except Exception: pass
    return v/b if b>20 else None
ONCE={}
def job(a):
    f,i=a; e=emitters(f)[i]; p=next((p for p in e['paths'] if p.endswith('.cmsh')),None); sk=bool(p and '/characters/' in p and weights(p))
    if p and not ONCE.get(f):
        try:
            if share(e,None,700)==0 and share(e,[.02,.1,.2,.4,.7,1.,1.5,2.,3.,5.],900)==0: return f,i,e['name'],dict(sim_error='no birth in 1600 tries')
        except Exception as x: return f,i,e['name'],dict(sim_error='share '+repr(x)[:150])
    try:
        r=GM.job((f,i,sk)); R=r[2]
    except Exception as x: return f,i,e['name'],dict(sim_error='job '+repr(x)[:150])
    if p:
        ag=None
        if R.get('one_shot'): b=R.get('burst'); ag=[x[0]+.001 for x in (b.get('total_by_age') if isinstance(b,dict) else b) or [] ][:20] or None
        try: s=share(e,ag)
        except Exception as x: s=None; R['share_error']=repr(x)[:90]
        R['birth_share']=s; q=R.get('samples') or [0,0]
        if s and 0<q[1]<q[0]:
            w=vis(e); R['seen_share']=w
            if w: s*=w
            if w and q[1]<8:
                SEEK[0]=True
                try: K={k:v for k,v in GM.job((f,i,sk))[2].items() if k not in('rate_per_s','burst','rate_per_s_by_effect_age','birth_share')}; R.update(K); R['samples_note']='only births that are seen'
                except Exception as x: R['seek_error']=repr(x)[:90]
                SEEK[0]=False
        if '/characters/' in p and not sk: R['start_mesh_rigid']=R.pop('start_mesh'); R['start_mesh_note']='carried by a bone, no skin weights: start_cm = its real triangles'
        elif not sk: R['start_mesh_note']='start_cm = real triangles of the mesh'
        if s:
            x=R.get('rate_per_s'); 
            if isinstance(x,dict): R['rate_per_s']={k:(v*s if isinstance(v,(int,float)) and not isinstance(v,bool) else v) for k,v in x.items()}
            elif x: R['rate_per_s']=x*s
            if R.get('rate_per_s_by_effect_age'): R['rate_per_s_by_effect_age']=[[t,v*s] for t,v in R['rate_per_s_by_effect_age']]
            b=R.get('burst')
            if isinstance(b,dict) and b.get('total_by_age'): b['total_by_age']=[[t,v*s] for t,v in b['total_by_age']]
            elif isinstance(b,list) and b: R['burst']=[[t,max(1,round(v*s))] for t,v in b]
            if R.get('spawn_per_metre_moved'): R['spawn_per_metre_moved']*=s
    return f,i,e['name'],R
def bad(e): s=e.get('samples'); return bool(e.get('start_mesh') and (not s or not s[0] or not s[1] or e.get('born_only_if')))
if __name__=='__main__':
    import multiprocessing as MU,time
    names=sys.argv[1:] or [k for k,v in J.items() if any(bad(e) for e in (v.get('emitters') or {}).values())]
    jobs=[]
    for n in names:
        Q=J[n].get('emitters') or {}; NM=GM.named(n,{e['i']:{'q':e['i']} for e in emitters(n)}) if Q else {}
        try: jobs+=[(n,e['i']) for e in emitters(n)] if os.environ.get('ALL') or not Q or any(m not in Q for m in NM) else [(n,v['q']) for m,v in NM.items() if bad(Q[m])]
        except Exception as x: print('no emitters',n,repr(x)[:100])
    print(len(names),'effects',len(jobs),'emitters',flush=True); W={}; t0=time.time(); OUTJ='fxmiss/fx_mesh.json'
    with MU.Pool(int(os.environ.get('NP','5')),maxtasksperchild=6) as p:
        for f,i,n,R in p.imap_unordered(job,jobs,1): W.setdefault(f,{})[i]=R; R.pop('index',None); print(round(time.time()-t0),f,n,R.get('samples'),'share',R.get('birth_share'),R.get('sim_error') or '',flush=True)
    A=json.load(open(OUTJ,encoding='utf8')) if os.path.exists(OUTJ) else {}
    for f,w in W.items():
        full=GM.named(f,{e['i']:w.get(e['i'],{'no':1}) for e in emitters(f)}); A[f]=dict(file=J[f].get('file'),emitters={m:v for m,v in full.items() if not v.get('no')})
    json.dump(A,open(OUTJ,'w'),indent=1); print('wrote',len(A))
