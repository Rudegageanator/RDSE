import sys,os,json,re,glob,struct; T=os.path.dirname(os.path.abspath(__file__))+'/'; sys.path.insert(0,T)
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; O=R+'export_void/tut/'; W2=D+'other/scripts/worlds/m08_02_00_00/'
def conv(out,rooms):
    import runpy,tut_scene as S
    S.ROOMS=list(rooms); S.WDIRS=dict(rooms); s=open(T+'tut_convert.py',encoding='utf8').read(); a="OUT='E:/DemonsSouls/source/nexus_ue/export_tut/'"; assert a in s; s=s.replace(a,'OUT=%r'%out)
    a="for er in ('m08_00_00_00_everywhere', 'm08_01_00_00_everywhere'):"; assert a in s; exec(compile(s.replace(a,'for er in ():'),'tut_convert','exec'),{'__name__':'__main__','__file__':T+'tut_convert.py'})
def scene(): conv(O+'m08_02/',{'m08_02_sec01_interior':W2,'m08_02_sec02_exterior':W2,'m08_02_sec03_vista':W2,'m08_02_everywhere':W2})
def every():
    import tut_scene as S; conv(O+'every/',{'m08_00_everywhere':S.W0,'m08_01_everywhere':S.W1})
def _start(o): import tut_tex; tut_tex.E=o
def _one(a): import tut_tex; return tut_tex.one(a)
def tex():
    from multiprocessing import Pool
    J=lambda f:json.load(open(f,encoding='utf8')); t={}; [t.update(J(O+x+'/scene.json')['tex']) for x in('m08_02','every')]; old=J(R+'export_tut/scene.json')['tex']; new={k:v for k,v in t.items() if old.get(k)!=v}
    os.makedirs(O+'m08_02/tex',exist_ok=True)
    with Pool(2,_start,(O+'m08_02/',)) as p: r=p.map(_one,list(new.items()),4)
    json.dump({x[0]:x[1:] for x in r},open(O+'m08_02/tex.json','w')); b=[x for x in r if x[4]]; print('pictures',len(t),'already in export_tut',len(t)-len(new),'made',len(r)-len(b),'failed',b)
ANI=D+'animations/characters/'
def names():
    import obj_export as X
    out={}
    for m,k in(('m08_00_00_00','Tutorial'),('m08_01_00_00','Tutorial'),('m02_00_00_00','Boletaria')):
        E=X.ents(X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(m,m))
        for n,par,q in E:
            if par<0 and re.match(r'c[1-9]\d\d\d_',n):
                s=[x.decode() for x in re.findall(rb'(?i)(?:StartIdle_[A-Za-z0-9_]+|IdleInitial[A-Za-z0-9_]+)',q)]
                if s: out.setdefault(k,{})[n]=s[0]
    return out
def idles():
    import numpy as np, char_export as X, char_anim as A, char_skel as K, enemy_export as E
    N=names(); os.makedirs(O+'idles',exist_ok=True); want={}; miss=set(); ids={}
    for k,v in N.items():
        for n,s in v.items():
            c=n[:5]; fo=os.path.basename(glob.glob(ANI+c+'_*')[0]); L={os.path.basename(f)[:-5]:f for f in glob.glob(ANI+fo+'/animation/startidle*/_cmn/*.cani')+glob.glob(ANI+fo+'/animation/_cmn/bp*startidle*.cani')}
            w=re.sub('_flame$','',re.sub('_bol_','_',s.lower()))
            g=[x for x in L if re.fullmatch(r'bp\d\d_'+re.escape(w),x)] if s!='IdleInitialTutorial' else ['bp00_startidle01']
            if len(g)!=1: miss.add((c,s,tuple(g))); continue
            want.setdefault(c,{})[g[0]]=L[g[0]]; ids[k,n]=(c,g[0])
    num={}; J={}
    for c,L in sorted(want.items()):
        fo=os.path.basename(glob.glob(ANI+c+'_*')[0]); SK=K.load(glob.glob(ANI+fo+'/_cmn/*.cskl')[0]); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1; X.IB=IB; os.makedirs(O+'idles/'+c,exist_ok=True)
        keep=[X.N.index(x) for x in json.load(open(R+'export_bol/enemy/%s/parts.json'%c))['bones']]
        allc=sorted({os.path.basename(f)[:-5] for f in glob.glob(ANI+fo+'/animation/startidle*/_cmn/*.cani')+glob.glob(ANI+fo+'/animation/_cmn/bp*startidle*.cani')})
        if c=='c1030': L['bp00_startidle01_transition']=ANI+fo+'/animation/_cmn/bp00_startidle01_transition.cani'
        for n,f in sorted(L.items()):
            k='a90_%04d'%(allc.index(n)+1); a=A.load(f)
            if a['quat'].shape[1]!=SK['n']: print('  bad tracks',f); continue
            E.build_anim(O+'idles/%s/%s.glb'%(c,k),keep,k,a); num[c,n]=900001+allc.index(n); J.setdefault(c,{})[k]=dict(file='idles/%s/%s.glb'%(c,k),source=f[len(D):],seconds=round((a['n']-1)/a['fps'],4))
    R_={k:{n:num[ids[k,n]] for n in v if (k,n) in ids and ids[k,n] in num} for k,v in N.items()}
    json.dump(dict(clips=J,stand=R_,names=N,not_found=sorted(map(str,miss))),open(O+'idles.json','w'),indent=1); print({c:len(v) for c,v in J.items()},'placements',{k:len(v) for k,v in R_.items()},'not found',miss)
def steady():
    import char_anim as A, numpy as np
    if getattr(A,'_steady',0): return
    old=A.load; A._steady=1
    def load(f,*a,**k):
        r=old(f,*a,**k); q=r['quat']; bad=~(abs(np.linalg.norm(q,axis=-1)-1)<.01)
        if bad.any():
            q=q.copy()
            for b in np.where(bad.any(0))[0]:
                good=np.where(~bad[:,b])[0]
                for i in np.where(bad[:,b])[0]: q[i,b]=q[good[max(0,np.searchsorted(good,i)-1)],b] if len(good) else [0,0,0,1]
            r=dict(r,quat=q); print('   turn keys held:',os.path.basename(f),int(bad.sum()),'of',bad.size,'bones',int(bad.any(0).sum()),'longest',int(bad.sum(0).max()),'frames of',len(q))
        return r
    A.load=load
def dragon():
    steady()
    import enemy_export as E
    E.CH['c6050']=dict(s='c6050_dragongod'); E.OUT=O; print(E.safe('c6050'))
def film():
    steady(); x=open(T+'film_new.py',encoding='utf8').read()
    def sub(a,b):
        nonlocal x
        assert a in x,a; x=x.replace(a,b)
    sub("OUT=R+'export_void/films/'","OUT=R+'export_void/tut/film/'"); sub("w='films/sound/","w='tut/film/sound/"); sub("clip='films/anim/","clip='tut/film/anim/")
    sub("FILMS={15:'scn000015_postphalanxreturn',25:'scn000025_crestfallenconversation'}","FILMS={80200:'scn080200_killedbydragongod'}"); sub("{'c7150':('characters/c7150_maideninblack','master','/Game/Ds/c7150/c7150_moves',None)","{'c6050':('characters/c6050_dragongod','master','/Game/Ds/c6050/c6050_moves',None)")
    sub("worlds/m01_00_00_00/_cmn/m01_00_everywhere","worlds/m08_02_00_00/_cmn/m08_02_everywhere"); sub("97 if film==15 else 98,shot*100+i","99,shot*100+i"); sub("(97 if film==15 else 98)*10000","99*10000")
    sub("g={'__name__'","s=s.replace(\"open(R+'export_bol/enemy/%s/parts.json'%m)\",\"open(R+('export_void/tut/' if m=='c6050' else 'export_bol/enemy/')+'%s/parts.json'%m)\")\ng={'__name__'")
    exec(compile(x,'film80200','exec'),{'__name__':'f80200','__file__':T+'film_new.py'})
if __name__=='__main__':
    for n in sys.argv[1:] or ['scene','every','tex','idles','dragon','film']: print('====',n,flush=True); globals()[n]()
    print('FINISHED')
