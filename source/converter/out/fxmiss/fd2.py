import sys,os; sys.path[:0]=["E:/DemonsSouls/source/nexus_ue/out","E:/DemonsSouls/source/nexus_ue/out/fxmiss"]; os.chdir("E:/DemonsSouls/source/nexus_ue/out")
from fx2_place import *
import fx2_place as FP, fx2_stop as SP, fx2_leg as LG, fx2_msb as MB, fx2_prefab as PF_, fx2_eff as EF
from fx2_run import cb
import numpy
FP.MAXS=125
def job(a):
    f,i,kind=a; e=emitters(f)[i]; n=e['name']; back='back' in n; card='card' in n
    if kind=='sim':
        FP.CAMS=tuple((-c if back else c) for c in ((.15,.3,.5,.75,1.,1.25,1.5,2.,3.) if card else (1.5,3.,6.,10.,20.,40.,80.,150.)))
        o=sim((f,i,(1.,1.,1.),{},16)); return kind,f,n,{**static(e),**o}
    if kind=='stop': 
        s=SP.stopcurve((f,i,-20. if back else .5 if card else 20.,3.0)); return kind,f,n,s
    T={'u':.5,'start':5000,'par':par(e),'cam':-20. if back else .5 if card else 20.}; S=[]
    for k in range(90):
        try: m,g=spawn(e,20.,dict(T,burst_index=k*13+1),seed=k+1,idx=k%64)
        except Exception: continue
        P=pstate(g)
        if P: S.append([fl(P.get(q,0)) for q in(0,8,4)]+[fl(P[32])])
    return kind,f,n,{q:mm([100*s[j] for s in S],3) for j,q in enumerate('xyz')} if S else None
import doorids as DI
def table():
    R=DI.ids(); T={}
    for n,v in R.items(): v=[x for x in v if 'ダミー' not in x[4]]; i,m,pt,ev,t=v[0]; T[n]=(i,m,pt,ev,None)
    return T
ID={}; ALL=['fd_m01_00_oldone_entry','fd_m02_02_penetrator_entry','fd_m02_02_penetrator_exit','fd_m02_02_sec10_archbridge_ext','fd_m02_03_allant_entry']+[os.path.basename(p)[:-5] for q in('m03','m04','m05','m06') for p in sorted(__import__('glob').glob('E:/DemonsSouls/data/effects/particles/fogdoors/_cmn/fd_'+q+'*.cprt')) if 'scn0' not in p and '_yellow' not in p]
for n in ALL:
    q='fogdoors/_cmn/'+n
    if not any(x.split('/')[-1]==n for x in MP.F): MP.F.append(q)
WHAT={}
if __name__=='__main__':
    ID.update(table()); fs=ALL if len(sys.argv)<2 else sys.argv[1:]
    out='fxmiss/fogdoors2.json'; J={}; jobs=[(f,e['i'],k) for f in fs for e in emitters(f) for k in('sim','stop','pre') if not(k!='sim' and f.startswith('fogdoor_'))]
    J['_notes']=dict(units='cm, seconds, z up. Unreal = game x, z, y * 100. Emitter values are in the door\'s own axes: x = across, y = out of the FRONT side, z = up, origin = floor centre of the door point.',
      front_and_back='front_* , fog: drawn only while the camera is on the front side (+y); back_wisps only from the back side (y<0); *_ulr (floor mist) and distortion from both sides. These are programs\' own camera tests.',
      start='at_start_cm = where the "burst" particles stand when the effect starts (the door is full at once); start_cm = where the continuous ones are born (top edge, they sink down).',
      blend='colour = opacity*rgb*sheet + scene*(1 - opacity); additive_share 0 = pure alpha. lit_by_scene true: rgb is multiplied by the light falling on the sprite, so it is never brighter than a surface of that reflectance (rgb about 0.5 = mid grey/white smoke) in the same light; the door\'s own lamp (light) is what makes it glow. lit_by_scene false: rgb is direct brightness.',
      mode_7='render mode 7 (3_fog) and 1 (ulr): exact difference to the normal pass not established.',
      vanish='after_stop = factors on opacity by seconds since the effect was told to stop, measured by running the update programs with the stop time set. Spawning ends at the same moment. Lamp and sound: no fade value is stored in the door prefab, null.')
    legs={m:LG.legacy(m) for m in sorted({v[1] for v in ID.values()})}
    for f in fs:
        i,mp,pt,ev,obj=ID.get(f,(None,None,None,None,None)); pre=[] if i is None else PF_.dump(PF_.path(EF.E[i])); root=pre[0][4] if pre else [1,0,0,0,1,0,0,0,1]; root=[float(v) for v in (root.flatten() if hasattr(root,'flatten') else root)]
        d=J[f]=dict(file=next(q for q in MP.F if q.split('/')[-1]==f),effect_id=i,official_name=EF.N.get(i) if i else None)
        if not f.startswith('fogdoor_'):
            c=cb(emitters(f)[0]); q=lambda o:c[o//4]
            d['door_opening_cm']=dict(width=r(100*q(140)),height=r(100*q(148)),source='constants 140 / 148 of every emitter of this door')
            t=next((LG.D.tr(h['c1a69458']) for n,p,h in legs.get(mp,[]) if n==pt and '629b7a04' in h),None) or next((LG.D.tr(h['c1a69458']) for n,p,h in legs.get(mp,[]) if n==pt),None)
            if t:
                A=numpy.array(root[:9]).reshape(3,3)@numpy.array(t[:9]).reshape(3,3); u3=lambda v:[r(float(v[0]),5)+0.0,r(float(v[2]),5)+0.0,r(float(v[1]),5)+0.0]
                d['placement']=dict(map=mp,script_point=pt,script_event_id=ev,door_object=obj,game_m=t[9:],unreal_cm=[r(100*t[9],7),r(100*t[11],7),r(100*t[10],7)],front_direction_unreal=u3(A[2]),across_direction_unreal=u3(A[0]),source='map file (.msb) event with effect id %d + legacy instances; turn of the prefab\'s mainEntity included'%i)
            else: d['placement']=None
        L=[]
        for k,n,fl_,par_,tt,s,C in pre:
            for c in C:
                if c[0]=='Light': tt_=[float(v) for v in (tt.flatten() if hasattr(tt,'flatten') else tt)]; b=c[2].get('Brightness'); L.append(dict(kind=c[1].lower(),pos_cm=[r(100*tt_[9]),r(100*tt_[11]),r(100*tt_[10])],color_linear=c[2]['#fd4b7b3d']['Color'][:3],lumens=b,candela=r(b/(4*math.pi)),range_cm=r(100*c[2].get('Radius',50)),flicker=None))
                if c[0]=='SoundAmbient': d['ambient_sound']=dict(event=c[2]['Common']['Event']['#2fc7b71c'],heard_within_cm=r(100*next(x[2]['Radius'] for x in C if x[0]=='TouchSensor')),centre_height_cm=150)
        d['light']=L; d['what_happens']=''; d['emitters']={}
    with M.Pool(8) as p:
        done=0
        for k,f,n,o in p.imap_unordered(job,jobs,1):
            E=J[f]['emitters'].setdefault(n,{}); E.update(o if k=='sim' else {'after_stop':o} if k=='stop' else {'at_start_cm':o}); done+=1
            if done%12==0: save_(out,J); print(done,len(jobs),flush=True)
    for f in fs: J[f]['emitters']={e['name']:J[f]['emitters'][e['name']] for e in emitters(f)}
    save_(out,J); print('OK')
