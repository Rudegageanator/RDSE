import sys,os,glob,struct,json,time,math
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import numpy as np
import fx2_game as GM, fx2_place as FP
from fx2_place import emitters,table,par,u,fl,save_,r
D='E:/DemonsSouls/data/animations/characters/c5130_reddragon/'; OUTD='E:/DemonsSouls/source/nexus_ue/export_fx2/dragon_fx.json'
import clip_links as CL
REST=CL.stand('m02_00','c5130_0000'); BR=(np.eye(3),CL.region('m02_00',2032)); B12=(np.eye(3),CL.region('m02_01',2330))
FI={b['fx']:('%d'%c,b['hurt'][0]+.07,sum(b['hurt'])-.13,B12 if '_fire_bridge_' in b['fx'] and '_bol_' not in b['fx'] else BR if '_bol_' in b['fx'] else REST) for c,b in sorted(CL.breaths().items())}
IM={'red_dragon_impact_resting':('m02_00_sec08_resting',['3001','3002','3003']),'red_dragon_impact_bol_1_fire_bridge':('m02_00_sec09_firebridge',['7004']),
    'red_dragon_impact_bol_2_section_1':('m02_01_sec02_bridge01',['7007']),'red_dragon_impact_bol_2_section_2':('m02_01_sec03_bridge02',['7008']),'red_dragon_impact_bol_2_section_3':('m02_01_sec04_bridge03',['7009'])}
JN='c5130_'
if os.environ.get('DRAGON')=='blue':
    D='E:/DemonsSouls/data/animations/characters/c5120_bluedragon/'; JN='c5120_'; PERCH=(np.eye(3),CL.region('m02_03',2700)); ARC=(np.eye(3),CL.region('m02_03',2701)); FI={}
    for b in sorted(CL.fires('c5120_bluedragon'),key=lambda b:b['hurt'][1]): FI[b['fx']]=('%d'%b['clip'],b['hurt'][0]+.07,sum(b['hurt'])-.13,PERCH if '_perch_' in b['fx'] else ARC)
    IM={'blue_dragon_impact_bol_4_perch':('m02_03_sec04_dragonperch',['7002','7003','7004']),'blue_dragon_impact_arcade':('m02_03_sec06_palacearcade',['7005','7017','7019'])}
WIN={v[0]:v for v in FI.values()}; _P={}
def poses(c):
    if c not in _P:
        import char_skel as K, char_anim as A
        S=K.load(glob.glob(D+'_cmn/*.cskl')[0]); a=A.load(D+'animation/_cmn/a00_%s.cani'%c); W=K.world(K.mats(a['scale'],a['quat'],a['trans']),S['parent']); N=S['name']; _P[c]=[W[:,N.index(b)] for b in(JN+'head',JN+'wind_jnt',JN+'fireBreath_light_jnt')]
    return _P[c]
def scene(c,t):
    _,_,_,(R,O)=WIN[c]; h,w,l=poses(c); k=min(len(h)-1,int(round(t*30))); q=lambda p:p@R+O; im=(l[k]@np.array([0,0,-16.,1]))[:3]
    H=q(h[k][:3,3]); I=q(im); return H,I,q(w[k][:3,3]),q(l[k][:3,3])
def look(y):
    z=y/np.linalg.norm(y); x=np.cross([0,1.,0],z); x/=np.linalg.norm(x); return np.stack([x,np.cross(z,x),z],1)
_V={}
def vol(n):
    if n not in _V:
        b=open(glob.glob('E:/DemonsSouls/data/textures_dds/textures/vfx/vector_field/m02_0*/_ps5/%s.dds'%n)[0],'rb').read(); h,w=struct.unpack_from('<2I',b,12); d=struct.unpack_from('<I',b,24)[0]; _V[n]=np.frombuffer(b,np.uint8,w*h*d*4,148).reshape(d,h,w,4).astype(np.float32)/255
    return _V[n]
def sampler(n):
    v=vol(n); S=np.array(v.shape[2::-1])
    def f(q):
        if len(q)<3 or any(x!=x for x in q): return [.5]*4
        p=np.clip(np.array(q[:3],float)*S-.5,0,S-1.001); i=p.astype(int); g=p-i; o=np.zeros(4)
        for a in range(8): b=[(a>>k)&1 for k in range(3)]; o+=v[i[2]+b[2],i[1]+b[1],i[0]+b[0]]*np.prod([g[k] if b[k] else 1-g[k] for k in range(3)])
        return [float(x) for x in o]
    return f
SP0,TR0,PS0=FP.spawn,FP.track,FP.pstate; CUR={}; EFF=[None]
def cfg(seed):
    f=EFF[0]
    if f in FI: c,a,b,_=FI[f]; H,I,W,L=scene(c,a+(b-a)*((seed*.618)%1)); return dict(at=H,R=look(I-H),wind=W,imp=I,light=L)
    room,cl=IM[f]; P=POINTS[f]; O=[]
    for p in P:
        for c in cl:
            _,a,b,_2=WIN[c]
            for k in range(12):
                H,I,W,L=scene(c,a+(b-a)*k/11); O.append((np.linalg.norm(W-p),p,W,I,L))
    O=[o for o in O if o[0]<20]; o=O[(seed*61)%len(O)]; return dict(at=o[1],R=np.eye(3),wind=o[2],imp=o[3],light=o[4])
POINTS={}
def load_points():
    for f,(room,_) in IM.items():
        K=CL.Rooms('%s_00_00/%s/_cmn/%s.cgpr'%(room[:6],room,room)); POINTS[f]=[np.array(K.place(x)[0][9:12],float) for T in K.T.values() for x in T if K.fx(x)==f]
SDF={}
def prep(e,T,seed):
    C=cfg(seed); CUR.update(C); at=C['at']; R=C['R']; T=dict(T); P=dict(T['par']); tb=table(e)
    for k,v in(('wind_pos',C['wind']),('impact_pos',C['imp']),('light_pos',C['light']),('wind_is_on',[1.])):
        if k in tb:
            for j,x in enumerate(v): P[tb[k][0]+4*j]=u(float(x))
    T['par']=P; n=next((x[:-5] for x in e['tex'] if 'sdf' in x or 'falseking_arena' in x),None)
    if n: T['tex']=sampler(n)
    Ri=R.T; inv=-(Ri@at); pa=PARENT.get((EFF[0],seed%PN)) if PARENT.get(EFF[0]) else None
    def pre(m):
        for b in(0,96):
            for a in range(3):
                for c in range(3): m.f(6,b+16*a+4*c,R[a][c])
                m.f(6,b+16*a+12,at[a])
        for b in(48,144):
            for a in range(3):
                for c in range(3): m.f(6,b+16*a+4*c,Ri[a][c])
                m.f(6,b+16*a+12,inv[a])
        cz=T.get('cam',3.0); m.f(4,7612,at[0]); m.f(4,7628,at[1]); m.f(4,7644,at[2]+cz)
        for b in(7648,7744):
            for a in range(3): m.f(4,b+16*a+12,-at[a]-(cz if a==2 else 0))
        if pa:
            for o,x in pa.items():
                if o<256: m.u(0x1b,o,x)
    T['pre']=pre; return T
PARENT={}; PN=24
def back(P):
    if not P or 0 not in P: return P
    Q=dict(P); a=CUR['R'].T@(np.array([fl(P.get(o,0)) for o in(0,4,8)])-CUR['at']); v=CUR['R'].T@np.array([fl(P.get(o,0)) for o in(16,20,24)])
    for o,x in zip((0,4,8,16,20,24),[*a,*v]): Q[o]=u(float(x))
    return Q
def spawn(e,now,T={},seed=1,idx=0,iv=(0,0,1.0)): return SP0(e,now,prep(e,T,seed),seed,idx,iv)
def track(e,now,T={},seed=1,idx=0,dt=1/60,maxs=20,every=1):
    P,o=TR0(e,now,prep(e,T,seed),seed,idx,dt,maxs,every); O=[]
    for t,p,q,m in o:
        if q: q=dict(q); q['p']=list(CUR['R'].T@(np.array(q['p'],float)-CUR['at']))
        O.append((t,back(p),q,m))
    return back(P),O
def arm(f):
    EFF[0]=f; load_points() if not POINTS else None; FP.spawn=spawn; FP.track=track; FP.pstate=lambda g:back(PS0(g)); GM.TESTV.clear(); GM.TESTV['wind_is_on']=[1.]; E=emitters(f); PARENT.clear(); st=[0,0]
    pr={'fire_parent','ground_fire_parent'}; kid=lambda n:'flare_parent' if 'flare' in n else 'fire_parent'
    return E
def parents(f,name):
    E=arm(f); n='flare_parent' if 'flare' in name and f in FI else 'fire_parent' if f in FI else 'ground_fire_parent'
    e=next((x for x in E if x['name'].strip()==n),None); ok=0; tot=0
    if e is None or e['name']==name: return None
    k=0; got=0; T0={'u':.5,'start':19000,'par':par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':10.,'frac':0.}; FP.env(e) if hasattr(FP,'env') else None
    while got<PN and k<PN*(40 if f in FI else 60):
        k+=1; s=got if f in FI else got
        sd=got+1; T=dict(T0); age=.1+((k*.37)%1)*.8; T['start']=int(20000-1000*age); T['frac']=(k*.618)%1; T['burst_index']=-1 if f in FI else (k*181)%2197
        try: m,g=SP0(e,20.-(age if f in FI else 0),prep(e,T,sd),sd+1000*k,(k*37)%64)
        except Exception: continue
        P=PS0(g)
        if not P or not fl(P[32])>0: continue
        PARENT[(f,sd%PN)]=dict(P); got+=1
    if got: PARENT[f]=True
    return got,k
def work(a):
    f,i=a; e=emitters(f)[i]; q=parents(f,e['name']); x=GM.job((f,i,False)); x[2]['parents']=q; return f,i,e['name'],x[2]
if __name__=='__main__':
    import multiprocessing as M; J={}; t0=time.time(); jobs=[(f,e['i']) for f in [*FI,*IM] for e in emitters(f)]
    with M.Pool(min(3,int(sys.argv[1]) if len(sys.argv)>1 else 3),maxtasksperchild=4) as p: W=p.map(work,jobs,1)
    for f in [*FI,*IM]:
        w={i:{k:v for k,v in o.items() if k!='index'} for g,i,n,o in W if g==f}; tb=table(emitters(f)[0]); J[f]=dict(parameters={q:(v[2] if len(v[2])>1 else r(v[2][0],6)) for q,v in tb.items()},emitters=GM.named(f,w))
    for f_,v in J.items():
        for o in (v['emitters'].values() if f_ in FI else ()):
            if o.get('born_only_if'): o['start_cm']=None
    save_(OUTD,dict(effects=J)); print('done',round(time.time()-t0))
