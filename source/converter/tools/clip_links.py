import sys,os,re,glob,struct,builtins,functools,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[p for p in(R+'tools',R+'out') if p not in sys.path]
import numpy as np
D='E:/DemonsSouls/data/other/'; W=D+'scripts/worlds/'
def fnv(s,h=0x811c9dc5):
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
ON,AGAIN,FIRE,OFF,PLAY=0x75e259ad,0xc8a5d2ff,0x7fc883d6,0x40d5953a,0x74f49552; TRIGGER=fnv('TRIGGER'); Hit=collections.namedtuple('Hit','file src dst act delay')
@functools.lru_cache(None)
def props(): return {os.path.basename(p)[:-5]:p.replace('\\','/') for p in glob.glob(D+'props/**/_cmn/*.caws',recursive=True)}
@functools.lru_cache(None)
def events(n):
    import snd_build as SB, caws_events as CE, clip_frames as CF
    P=props(); k=n if n in P else next((q for q in sorted(P) if q==n or q.startswith(n+'_')),None) if n[0]=='o' else None; had=SB.__dict__.get('open'); op=builtins.open
    if k: SB.open=lambda p,*a,**q: op(P[k] if str(p).endswith(k+'.caws') else p,*a,**q)
    try: w,_,M=CE.events(k or n)
    finally:
        if k:
            if had is None: del SB.open
            else: SB.open=had
    O=collections.defaultdict(list)
    for (cl,st),L in M.items():
        m=re.match(r'^a(\d\d)_(\d{4})$',cl)
        if not m: continue
        for t,en,As,z in L:
            e=dict(t=t,len=z.get('2d49c7d4'),name=en,track=z.get('track',''),msg=z.get('msg',[]),fx=None,bone='',at=(0.,0.,0.),turn=np.eye(3)); o=[]
            for y in z['objects']:
                h,a,p,x=w.o[y]; b=CF.block(w.b,a,x)
                if b is None: continue
                q=w.b[a:x]; f=[u.decode().split('/')[-1] for u in re.findall(rb'\$/[\w/*.-]+\.(?:cprt|cgpr)',q)]; bn=b.get('f4ea7e49'); r=CF.vec(b.get('24cc5387')); o.append(dict(e,fx=f[0] if f else None,bone=CF.SB.st(bn) or '' if bn else '',at=CF.vec(b.get('f7d9ae0f')) or (0.,0.,0.),turn=CF.rot(r) if r else np.eye(3)))
            O[int(m[1])*10000+int(m[2])]+=o or [e]
    return dict(O)
def curve(b):
    if isinstance(b,str): b=bytes.fromhex(b[4:])
    K=[struct.unpack_from('<6f',b,7+24*i) for i in range(b[3])]; sl=lambda dx,dy: dy/dx if abs(dx)>1e-6 else 0.
    def f(x):
        if x<=K[0][0]: return K[0][1]
        for p,q in zip(K,K[1:]):
            if x<=q[0]: w=q[0]-p[0]; s=(x-p[0])/w if w else 1.; a,c=sl(p[4],p[5])*w,sl(q[2],q[3])*w; return (2*s**3-3*s**2+1)*p[1]+(s**3-2*s**2+s)*a+(3*s**2-2*s**3)*q[1]+(s**3-s**2)*c
        return K[-1][1]
    f.keys=K; return f
def sent(n):
    o=collections.defaultdict(list)
    for c,L in events(n).items():
        for e in L:
            for m in e['msg']:
                if (c,e['t'],e['len']) not in o[m]: o[m].append((c,e['t'],e['len']))
    return dict(o)
@functools.lru_cache(None)
def breaths(n='c5130_reddragon'):
    K=Rooms('../cp11/characters/_cmn/%s.cgpr'%n); o={}
    for c,L in events(n).items():
        d={}
        for e in L:
            for m in e['msg']:
                if m.startswith('red_dragon_') and m.endswith('_vfx_start'):
                    k='light' if '_light_' in m else 'hurt' if 'damage_volume' in m else 'breath'; d.setdefault(k,(e['t'],e['len']))
                    if k=='breath': d['fx']=next((K.fx(h.dst[1]) for h in K.on(m) if h.dst and h.act==PLAY and K.fx(h.dst[1])),None)
        if d.get('fx') and 'hurt' in d and 'light' in d: o[c]=d
    return o
def fires(n):
    K=Rooms('../cp11/characters/_cmn/%s.cgpr'%n); w=n.split('_')[1].replace('dragon','_dragon_'); o=[]
    for c,L in sorted(events(n).items()):
        E=sorted((e['t'],e['len'],'light' if '_light_' in m else 'hurt' if 'damage_volume' in m else 'breath',m) for e in L for m in e['msg'] if m.startswith(w) and m.endswith('_vfx_start')); B=[x for x in E if x[2]=='breath']
        for i,(t,l,_,m) in enumerate(B):
            z=B[i+1][0] if i+1<len(B) else 1e9; d=dict(clip=c,breath=(t,l),fx=next((K.fx(h.dst[1]) for h in K.on(m) if h.dst and h.act==PLAY and K.fx(h.dst[1])),None),**{k:next(((a,b) for a,b,q,_ in E if q==k and t<=a<z),None) for k in('light','hurt')})
            if d['fx'] and d['light'] and d['hurt']: o.append(d)
    return o
def stand(part,name):
    import obj_export as X
    for n,par,b in X.ents(X.SCR+'worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(part,part)):
        if n==name and par<0: t=X.tr(b); return np.array(t[:9],float).reshape(3,3),np.array(t[9:12],float)
def region(part,ent):
    import map_data as M; b,S=M.sections(part+'_00_00')
    for e in S['POINT_PARAM_ST']:
        if struct.unpack_from('<i',b,e+struct.unpack_from('<4Q',b,e+0x30)[3])[0]==ent: v=struct.unpack_from('<3f',b,e+20); return np.array([-v[0],v[1],v[2]])
class Rooms:
    def __init__(s,*pat):
        import linkraw as K, lt_dump as L
        L.CUT=max(getattr(L,'CUT',0),4000)
        s.L=L; s.T={}; s.links=[]; G={}
        for g in pat:
            for p in sorted(glob.glob(W+g,recursive=True)):
                p=p.replace('\\','/')
                if p in s.T or re.search(r'_low|_vista|legacy_inst',os.path.basename(p)): continue
                try: s.T[p]=L.B.tree(p)
                except Exception: continue
        for p,T in s.T.items():
            for x in T:
                G.setdefault(x.g,(p,x))
                for c in x.c: G.setdefault(c.g,(p,x))
        for p,T in s.T.items():
            for x in T:
                for c in x.c:
                    try: Q=K.raw(c)
                    except Exception: continue
                    for part,ev,g,a,m,d,pl in Q: s.links.append((ev,p,x,G.get(g),m,struct.unpack('<f',a[:4])[0]))
        s.by=collections.defaultdict(list)
        for l in s.links: s.by[l[0]].append(l)
    def on(s,msg): return [Hit(p,x,z,m,d) for ev,p,x,z,m,d in s.by.get(fnv(msg) if isinstance(msg,str) else msg,())]
    def out(s,x): return [l for l in s.links if l[2] is x]
    def comp(s,x): return [s.L.comp(c) for c in x.c]
    def fx(s,x):
        for a,b,v in s.comp(x):
            m=re.search(r"/([\w-]+)\.cprt",str(v)) if a.startswith('Particle') or b.startswith('Particle') else None
            if m: return m[1]
    def model(s,x):
        for a,b,v in s.comp(x):
            m=re.search(r'\$/[\w/*. -]*?\.cmdl',str(v)) if a=='Model' else None
            if m: return m[0]
    def place(s,x):
        t,q=s.L.B.xform(x); t=list(t); v=next((v.get('Translation') for a,b,v in s.comp(x) if a=='TransformConstraint' and isinstance(v,dict)),None); v=v.get('Vector') if isinstance(v,dict) else None
        if v and len(v)==3: t[9:12]=[t[9+i]+sum(v[k]*t[3*k+i] for k in range(3)) for i in range(3)]
        return t,q
    def under(s,p,x):
        T=s.T[p]; k=collections.defaultdict(list); [k[y.p].append(y) for y in T]; o=[]; st=[x]
        while st: y=st.pop(); o.append(y); st+=k[y.i]
        return o
