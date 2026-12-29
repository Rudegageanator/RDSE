from fx2_stat import *
from fx2_rates import cont
import json,os,statistics as ST,multiprocessing as M
OUT='E:/DemonsSouls/source/nexus_ue/export_fx2/'; JF=OUT+'fx.json'
r=lambda x,d=4:None if x!=x else float('%.*g'%(d,x))
SOUL=('soul_collection','soul_collection_bonus','soul_collection_soulsucker')
def cv(p,f): return [r(100*p[0]),r(100*p[1]),r(100*p[2])] if f=='loading_fog' else ([r(100*p[2]),r(100*p[0]),r(100*p[1])] if f in SOUL else [r(100*p[0]),r(100*p[2]),r(100*p[1])])
def one(a):
    f,i,k,dt,maxs,par_,cam=a; e=emitters(f)[i]; T=env(e); T['par'].update({kk:u(float(v)) for kk,v in par_.items()})
    if cam: T['pre']=lambda m:m.f(4,7644,cam)
    now=20.0+k*.737
    if f in SOUL: T['u']=((k*.618034)%1); T['start']=int(now*1000)-int(1000*((k*.414)%.75))
    try: P,o=track(e,now,T,idx=(k*37)%64,seed=k+1,dt=dt,maxs=maxs)
    except Exception as x: return repr(x)[:80]
    if not P: return None
    q0=[]; 
    for t,p,q,_ in o:
        pos=[fl(p.get(j,0)) for j in(0,4,8)]
        q0.append(dict(t=t,p=q['p'] if q else pos,w=q['w'] if q else 0,h=q['h'] if q else 0,rgb=q['rgb'] if q else None,op=q['op'] if q else 0,add=q['add'] if q else None,lit=q['lit'] if q else None,fi=fidx(q) if q else None,rot=math.degrees(math.atan2(q['ax'][1],q['ax'][0])) if q else None,ax=q['ax'] if q else None,ay=q['ay'] if q else None))
    return dict(life=fl(o[0][1].get(32,0)),vel=[fl(o[0][1].get(j,0)) for j in(16,20,24)],u=T['u'],o=q0)
def mm(v,d=4): v=[x for x in v if x is not None and x==x]; return dict(mean=r(ST.mean(v),d),min=r(min(v),d),max=r(max(v),d)) if v else None
def at(o,s,key):
    L=o['life'] or o['o'][-1]['t'] or 1; i=min(range(len(o['o'])),key=lambda j:abs(o['o'][j]['t']-s*L)); return o['o'][i][key]
def emitter(pool,f,e,n=32,dt=1/30,maxs=12,par_={},cam=None,ntracks=4,pts=11,extra={}):
    rb=fx2_g.rb(e); c=int(round(rb['grid'][0])); rw=int(round(1/rb['grid'][2])); R=pool.map(one,[(f,e['i'],k,dt,maxs,par_,cam) for k in range(n)],2); bad=[x for x in R if isinstance(x,str)]; R=[x for x in R if isinstance(x,dict)]
    J=dict(texture=e['tex'][0][:-5]+'.png' if e['tex'] else None,extra_textures=[x[:-5]+'.png' for x in e['tex'][1:]],cols=c,rows=rw,max_alive=struct.unpack_from('<I',e['raw'],0x18)[0],pass_={0:'normal (sorted translucent)',5:'distortion (bends the picture, not a colour)',8:'water height field (macro)',9:'water height field (micro)',13:'interface'}.get(rb['mode'],rb['mode']))
    try: a=[cont(e,g,par_=par_) for g in(0.0,.3,1.0,2.7,5.1)]; J['rate_per_s']=r(a[2][0][1]) if len({x[0][1] for x in a})==1 else dict(at_effect_age_s=dict(zip((0,.3,1,2.7,5.1),[r(x[0][1]) for x in a])),note='comes in gusts'); J['burst']=dict(zip((0,.3,1,2.7,5.1),[x[1] for x in a])) if len({x[1] for x in a})>1 else a[0][1]
    except Exception as x: J['rate_per_s']=None; J['burst']=None
    J['rate_vs_camera_distance_m']={}
    for d in(3,12,25,50,90):
        try: x=cont(e,2.0,cam=d,par_=par_)[0][1]; J['rate_vs_camera_distance_m'][d]=r(x)
        except Exception: J['rate_vs_camera_distance_m'][d]=None
    a,b=rb['fl2'][2],rb['fl2'][3]; J['opacity_factor_by_camera_depth']=None if a==100 else 'clamp(depth_m*%g + %g)'%(r(a,3),r(b,3)); J['soft_fade_against_scene_cm']=None if rb['fl2'][1]==float('inf') else r(rb['fl2'][1]*100)
    vis=[x for x in R if any(y['op'] and y['rgb'] for y in x['o'])]; J['samples']=len(R)
    if bad: J['sample_errors']=[len(bad),bad[0]]
    if not R: J['note']='the program made no particle in the test (needs a parent or a state that was not reproduced)'; J.update(life_s=None,start_cm=None,velocity_cm_s=None,curves=None); return {**J,**extra}
    J['life_s']=mm([x['life'] for x in R]); sp=[cv(x['o'][0]['p'],f) for x in R]; ve=[cv(x['vel'],f) for x in R]
    J['start_cm']={a:{**mm([q[i] for q in sp]),'sd':r(ST.pstdev([q[i] for q in sp]))} for i,a in enumerate(('x','y','z') if f not in SOUL else('towards_enemy','side','up'))}
    J['velocity_cm_s_at_birth']={a:mm([q[i] for q in ve]) for i,a in enumerate(('x','y','z') if f not in SOUL else('towards_enemy','side','up'))}
    if not vis: J['note']='never visible in the test'; return {**J,**extra}
    ad=[y['add'] for x in vis for y in x['o'] if y['add'] is not None]; li={y['lit'] for x in vis for y in x['o'] if y['lit'] is not None}; m=ST.mean(ad)
    J['blend']='additive' if min(ad)>.99 else 'alpha' if max(ad)<.01 else 'between (additive share %s)'%json.dumps(mm(ad)); J['lit_by_scene']=None if None in li else (False if li=={4} else True); J['light_field']=sorted(li)
    C=[]
    for i in range(pts):
        s=i/(pts-1); V=[x for x in vis if at(x,s,'rgb')]
        if not V: C.append(dict(t=r(s),n=0)); continue
        z=[cv(at(x,s,'p'),f) for x in V]; w=[x['rgb'] for x in [dict(rgb=at(v,s,'rgb')) for v in V]]
        C.append(dict(t=r(s),n=len(V),width_cm=mm([100*at(x,s,'w') for x in V]),height_cm=mm([100*at(x,s,'h') for x in V]),rgb=[r(ST.mean([q[j] for q in w])) for j in range(3)],brightness=mm([max(q) for q in w]),opacity=mm([at(x,s,'op') if at(x,s,'rgb') else 0 for x in V]),pos_cm=[r(ST.mean([q[j] for q in z])) for j in range(3)],pos_sd_cm=[r(ST.pstdev([q[j] for q in z])) for j in range(3)]))
    J['curves_over_life']=C
    if c*rw>1:
        F=[];S0=[]
        for x in vis:
            y=[q for q in x['o'] if q['fi'] is not None]; S0.append(y[0]['fi'])
            for a_,b_ in zip(y,y[1:]):
                d=(b_['fi']-a_['fi']+c*rw/2)%(c*rw)-c*rw/2; F.append(d/(b_['t']-a_['t']))
        J['sheet']=dict(fps=mm(F,3),first_frame=mm(S0,3),blend_between_frames=True)
    ro=[q for x in vis for q in [[y['rot'] for y in x['o'] if y['rot'] is not None]] if len(q)>1]
    if ro: J['roll_deg_start']=mm([q[0] for q in ro],3); J['roll_deg_per_s']=mm([((b_-a_+180)%360-180)/dt for q in ro for a_,b_ in zip(q,q[1:])],3)
    tr=[]
    for x in sorted(vis,key=lambda x:-len(x['o']))[:ntracks] if ntracks<8 else vis[:ntracks]:
        O=x['o']; st=sorted({round(j*(len(O)-1)/min(len(O)-1,12)) for j in range(min(len(O)-1,12)+1)}); tr.append(dict(life=r(x['life']),**({'instance_random':r(x['u'],3)} if f in SOUL else {}),keys=[dict(t=r(O[j]['t']),pos=cv(O[j]['p'],f),w=r(100*O[j]['w']),h=r(100*O[j]['h']),rgb=O[j]['rgb'] and [r(q,3) for q in O[j]['rgb']],op=r(O[j]['op'],3),**({'frame':r(O[j]['fi'],3)} if c*rw>1 and O[j]['fi'] is not None else {}),**({'roll':r(O[j]['rot'],3)} if O[j]['rot'] is not None and f not in SOUL else {})) for j in st]))
    J['tracks']=tr; J['speed_cm_s_mean_over_life']=r(ST.mean([100*math.dist(a_['p'],b_['p'])/dt for x in vis for a_,b_ in zip(x['o'],x['o'][1:])])); J['drag']=None; J['noise']='not separated into numbers: it is inside the tracks / spread values'
    return {**J,**extra}
def load(): return json.load(open(JF,encoding='utf8')) if os.path.exists(JF) else {}
def save(J): 
    s=json.dumps(J,indent=1); s=__import__('re').sub(r'\[\s+([^\[\]{}]*?)\s+\]',lambda m:'['+' '.join(m[1].split())+']',s); open(JF,'w',encoding='utf8').write(s)
if __name__=='__main__':
    J=load()
    with M.Pool(7) as p:
        for f in sys.argv[1:]:
            J.setdefault(f,{}); J[f].setdefault('emitters',{})
            for e in emitters(f):
                S=f in SOUL; L=f in('m08_waterfog','groundfog_controls_noisy01','groundfog_controls_noisy03','dustmotes_lightshafts_with_controls','generic_dustmote_emitter') or 'ripple' in f
                o=emitter(p,f,e,n=120 if S else 32,dt=1/60 if S else 1/15 if L else 1/30,maxs=25 if L else 12 if e['name']!='Backdrop' else 4,ntracks=40 if S else 4,par_={0:3.0} if f=='loading_fog' else {},cam=40.0 if 'fire far' in e['name'] else None)
                o['user_parameters_default']=None; J[f]['emitters'][e['name']]=o; save(J); print(f,e['name'],'samples',o['samples'],o.get('sample_errors'),'life',o['life_s'],o.get('blend'),o.get('sheet',{}).get('fps'),flush=True)
