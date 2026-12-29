import sys,os,re,json,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cgpr, bol_convert, bol_scene as S, char_skel as K, char_anim as A, char_mesh as C, char_export as X, char_tex as TX, enemy_export as EX
from PIL import Image
import leave
from leave import thing
R='E:/DemonsSouls/data/'; OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'; AN=R+'animations/'; SCR=R+'other/scripts/'
T=bytes.fromhex('bbab82ad30'); CS=AN+'cinematics/scn020001_phalanxdooropen/animation/_cmn/'
D='props/arch/doors/'; AD='props/architecture/doors/'; DB='props/dead_bodies/generic_dead_body/_cmn/'
def p(d,n=None): return d+'/_cmn/'+(n or d.split('/')[-1])
O={
 'o2221':dict(m=p(D+'o2221_gate_giant'),cs=['a0030_o2221_0000','a0040_o2221_0000']),
 'o2211':dict(m=p('props/lever/o2211_lever_gate'),cs=['a0010_o2211_00','a0020_o2211_00']),
 'o2241':dict(m=p(D+'o2241_gate_2wood')),'o2251':dict(m=p(D+'o2251_gate_2wood02')),
 'o2160':dict(m=p('props/lever/o2160_wheel_mechanism_01'),cs=['a0010_o2160_0000','a0020_o2160_0000']),
 'o2180':dict(m=p(D+'o2180_door_bars')),'o2190':dict(m=p(D+'o2190_door_crate')),'o2191':dict(m=p(D+'o2191_door_classy')),'o2170':dict(m=p(D+'o2170_door_wood')),
 'o2121':dict(m=p('props/siege/o2121_balls')),'o2122':dict(m=p('props/siege/o2122_ball')),
 'o5995':dict(m=p('characters/bp_crow')),'o2010':dict(m=p('props/ironworks/o2010_fancy_spear_01'),cs=['a0040_o2010_0000']),
 'o2040':dict(m=p('weapons/wp_a_0254_demonbrandt')),
 'o2110':dict(m=p('props/ironworks/o2110_chains')),'o2110_base':dict(m=p('props/ironworks/o2110_chains','o2110_chains_base'),rigid=True),
 'o2120':dict(m=p(AD+'o2120_gate_wood')),'o2120_broken':dict(m=p(AD+'o2120_gate_wood','o2120_gate_wood_havok_98e35ada'),s=p(AD+'o2120_gate_wood','o2120_gate_wood_havok')),
 'o2290':dict(m=p('props/architecture/scaffolding/o2290_walkway','o2290_walkway_55a7179d')),'o2290_broken':dict(m=p('props/architecture/scaffolding/o2290_walkway','o2290_walkway_havok_8986a2d3'),s=p('props/architecture/scaffolding/o2290_walkway','o2290_walkway_havok')),
 'o2291':dict(m=p(AD+'o2291_blocker')),'o2291_broken':dict(m=p(AD+'o2291_blocker','o2291_blocker_01_havok_3f62e670'),s=p(AD+'o2291_blocker','o2291_blocker_01_havok')),
 'o0140':dict(m=p('props/containers/o0140_barrel_explode_a')),'o0140_broken':dict(m=p('props/containers/o0140_barrel_explode_a','o0140_barrel_explode_a_havok_531f5549'),s=p('props/containers/o0140_barrel_explode_a','o0140_barrel_explode_a_havok')),
 'o2700':dict(m=p('props/architecture/stairs/o2700_ladder')),'o0300':dict(m=p('props/deco/o0300_archstone')),
 'o0301_neutral':dict(m=p('props/deco/o0301_archstone','o0301_archstone_neutral')),'o0301_pb':dict(m=p('props/deco/o0301_archstone','o0301_archstone_pb')),'o0301_pw':dict(m=p('props/deco/o0301_archstone','o0301_archstone_pw')),
 'o0400':dict(m=p('props/deco/o0400_archsword')),
 'o0500_daughter':dict(m=DB+'female_thomas_daughter',s=DB+'generic_dead_body',only=['a00_1000','a00_1001']),
 'o0500_wife':dict(m=DB+'female_thomas_wife',s=DB+'generic_dead_body',only=['a00_1000','a00_1001']),
}
FOG={'o2511':'phalanx_entry','o2513':'phalanx_exit','o2551':'barracks_entry','o2552':'sec06_interior','o2553':'sec07_balls'}
def skel(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<H',b,16)[0]; ol,_,oi=struct.unpack_from('<3I',b,0x20)
    L=np.frombuffer(b,'<f4',n*12,ol).reshape(n,12).astype(float); IB=np.frombuffer(b,'<f4',n*12,oi).reshape(n,3,4).astype(float)
    i=re.search(rb'\|[A-Za-z0-9_:]+\0\|',b).start(); path=[x.decode() for x in b[i:].split(b'\0')[:n]]; assert all(x[0]=='|' for x in path),path
    ix={x:k for k,x in enumerate(path)}; par=[ix.get(x.rsplit('|',1)[0],-1) for x in path]; assert all(q<k for k,q in enumerate(par))
    k=dict(n=n,path=path,name=[x.rsplit('|',1)[1] for x in path],parent=par,scale=L[:,:3],quat=L[:,4:8],trans=L[:,8:11],ibm=IB)
    k['IB']=np.tile(np.eye(4),(n,1,1)); k['IB'][:,:3]=IB; k['W']=K.world(K.mats(k['scale'],k['quat'],k['trans']),par)
    k['err']=float(abs(k['W']@k['IB']-np.eye(4)).max()); assert abs(k['scale']-1).max()<1e-3,'bind scale'; return k
def tr(q):
    i=q.find(T); return [round(v,5) for v in struct.unpack_from('<12f',q,i+5)] if i>=0 else None
def place(t):
    V=lambda a:[a[0],a[2],a[1]]
    return dict(pos=t[9:12],axis_x=t[0:3],axis_y=t[3:6],axis_z=t[6:9],ue_pos_cm=[round(v*100,2) for v in V(t[9:12])],ue_axis_x=V(t[0:3]),ue_axis_y=V(t[6:9]),ue_axis_z=V(t[3:6]))
@leave.parser
def ents(f):
    b=open(f,'rb').read(); c,E,_=cgpr.entities(b); return [(n,par,b''.join(b[c[i][1]:c[i][1]+c[i][2]] for i in ix)) for n,fl,ix,par in E]
def script(o):
    f=glob.glob(SCR+'cp11/objects/_cmn/'+o[:5]+'_*.cgpr'); mk=[];ch=[]
    if not f or '_' in o: return None,mk,ch
    for n,par,q in ents(f[0]):
        t=tr(q); m=re.fullmatch(r'dmy(\d+)_(\d+)_',n)
        if m and t: mk.append(dict(name=n,id=int(m[2]),**place(t)))
        elif par>=0 and t:
            g=sorted({x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cprt|cesm)',q) if b'debug' not in x})
            if g: ch.append(dict(name=n,assets=g,**place(t)))
    return f[0],mk,ch
WP=None
def placements():
    global WP
    if WP is not None: return WP
    import collections; WP=collections.defaultdict(list); W=SCR+'worlds/m02_00_00_00/'; E=[]
    with thing('where the objects stand'): E=ents(W+'_cmn/m02_00_00_00_legacy_instances.cgpr')
    for i,(n,par,q) in enumerate(E):
        m=re.match(r'(o\d{4})_?',n); t=tr(q)
        if par<0 and m and t:
            d=dict(name=n,**place(t)); b=next((x for x in E if x[1]==i and x[0]=='generic_dead_body'),None)
            if b:
                for k,e in(('model','cmdl'),('clip','cani')):
                    g=re.search(rb'\$/[ -~]+?\.'+e.encode(),b[2]); d[k]=g.group(0).decode().split('/')[-1] if g else None
            WP.setdefault(m[1],[]).append(d)
    for f in glob.glob(W+'m02_00_sec*/_cmn/*.cgpr')+glob.glob(W+'_cmn/m02_00_sec*.cgpr'):
        try: E=ents(f)
        except Exception as e: print('  world file not read',f,e); continue
        for n,par,q in E:
            m=re.search(rb'/(o2120|o2290|o2291|o0140)_[a-z0-9_]+_havok\.chkt',q); t=tr(q)
            if m and t and par>=0: WP.setdefault(m[1].decode(),[]).append(dict(name=E[par][0],room=os.path.basename(f)[:-5],**place(t)))
    return WP
def look(cm,tx):
    r=[TX.role(re.sub(r'\.ctxr$','',t.split('/')[-1])) for t in tx]; n=[t.split('/')[-1][:-5] for t in tx]; u={}
    if '_hair' in cm.split('/')[-1]: return dict(mode='hair',tile=1,color=next((a for a in n if a.endswith('_rgb')),None),alpha=next((a for a in n if a.endswith('_alpha')),None))
    b=open(cm,'rb').read() if os.path.exists(cm) else b''; i=b.rfind(b'.ctxr'); c=[]
    if i>0: k=struct.unpack_from('<I',b,i+5)[0]; c=list(struct.unpack_from('<%df'%(min(k,len(b)-i-9)//4),b,i+9))
    if 'color' not in r: return dict(mode='none',tile=1)
    ci=r.index('color')
    if n[0].startswith('gears_'):
        q=next((a for a,d in zip(c[:14],c[1:15]) if a==d and 1<a<=64),1); ci=next(i for i,x in enumerate(n) if x.endswith('_col')); u=dict(mode='trim',tile=q,mask=n[0],shape=n[1])
    else:
        al=[i for i,x in enumerate(r) if x=='alpha']; cut=bool(al) and sum(x=='color' and 'colorvar' not in y for x,y in zip(r[:al[0]],n))==1 and 'emissive' not in r[:al[0]]
        t=1
        if len(c)>=12 and c[4:6]==[0,1] and c[8]>0 and c[9]<0: t=c[8]
        elif len(c)>=8 and c[4]>0 and c[5:8]==[0,0,0] and (len(c)==8 or c[8]==.5): t=c[4]
        u=dict(mode='cut' if cut else 'plain',tile=round(t,4))
        if cut: u['alpha']=n[al[0]]
    u['color']=n[ci]
    for k in('normal','roughness'):
        j=next((i for i in range(ci,len(r)) if r[i] in(k,'shared_'+k)),None)
        if j is not None: u[k]=n[j]
    u['emissive']=[a for a,x in zip(n,r) if x=='emissive']; u['layers_not_used']=[a for a in n if a not in u.values() and a not in u['emissive']]
    return u
def textures(MT,L,out):
    sz={}
    for t in sorted(L):
        n=t.split('/')[-1][:-5]; me=out+'tex/'+n+'.png'
        if not os.path.exists(me):
            o=next(iter(glob.glob(OUT+'*/tex/'+n+'.png')),None)
            if o: os.link(o,me)
        q=EX.tex((t,out)); sz[t]=(q[2],q[3])
        if q[3]: print('   texture not read',n,q[3])
    for k,v in MT.items():
        tx=v['tex']; u=look(R+'materials/'+v['cmat'][2:].replace('/****/','/_cmn/'),tx)
        if u.get('roughness'):
            im=Image.open(out+'tex/'+u['roughness']+'.png'); u['metal_from_picture']=im.mode=='RGBA'
            if im.mode=='RGBA': im.thumbnail((256,256)); u['metal_mean']=round(float(np.asarray(im)[...,3].mean()/255),3)
        v['use']=u; v['tex']=[dict(ctxr=t,png='tex/'+t.split('/')[-1][:-5]+'.png' if sz[t][0] else None,role=TX.role(t.split('/')[-1][:-5]),size=sz[t][0]) for t in tx]
def box(v): return dict(min=v.min(0).round(4).tolist(),max=v.max(0).round(4).tolist())
def ang(R0): return float(np.degrees(np.arccos(np.clip((np.trace(R0)-1)/2,-1,1))))
def skinv(m,M): h=np.c_[m['pos'],np.ones(len(m['pos']))]; w=m['bw']/255.; return sum(np.einsum('nij,nj->ni',M[m['bi'][:,k]],h)*w[:,k:k+1] for k in range(4))[:,:3]
def run(o):
    c=O[o]; out=OUT+o+'/'; os.makedirs(out+'anim',exist_ok=True); os.makedirs(out+'tex',exist_ok=True); f=R+'models/'+c['m']+'.cmdl'; g,mt,_=S.model(f)
    if not g: raise leave.bad(f,'names no shape')
    mf=R+'models/'+g[2:].replace('/****/','/_cmn/'); m=C.read(mf); miss=[n for n,*_ in m['subs'] if n not in mt]; assert not miss,miss
    helper=[n for n in mt if mt[n].endswith('/default.cmat')]; drop=[x for x in m['subs'] if x[0] in helper]; m['subs']=[x for x in m['subs'] if x[0] not in helper]
    sf=AN+(c.get('s') or c['m'])+'.cskl'; sk='bi' in m and os.path.exists(sf) and not c.get('rigid'); X.MATS.clear(); X.SCALED.clear(); X.mname=EX.mname
    s,mk,ch=script(o); I=dict(name=o,skinned=sk,asset=('SK_' if sk else 'SM_')+o,model=c['m'].split('/_cmn/')[-1],mesh_file=os.path.basename(mf),script=s and os.path.basename(s),vertices=len(m['pos']),triangles=sum(x[2] for x in m['subs'])//3,bounds=box(m['pos']))
    if drop: I['left_out']=['%s: %d helper triangles, default material'%(x[0],x[2]//3) for x in drop]
    I['clips']=[]; I['markers']=mk; I['children']=ch; I['placed']=placements().get(o[:5],[]) if '_' not in o else []
    if o.startswith('o0500'): I['placed']=[x for x in placements()['o0500'] if (x.get('model') or '')[:-5]==I['model']]
    if not sk:
        bol_convert.glb(m,{k:X.mname(v) for k,v in mt.items() if k in [x[0] for x in m['subs']]},out+'mesh.glb'); I['bones']=[]; I['collision']=[dict(bone=None,object=box(m['pos']))]
        for x in glob.glob(out+'anim/*.glb'): os.remove(x)
    else:
        z=np.where(m['bw'].sum(1)==0)[0]
        if len(z):
            g0=np.where(m['bw'].sum(1)>0)[0]; m['bi']=m['bi'].copy(); m['bw']=m['bw'].copy()
            for i in z: j=g0[np.linalg.norm(m['pos'][g0]-m['pos'][i],axis=1).argmin()]; m['bi'][i]=m['bi'][j]; m['bw'][i]=m['bw'][j]
            I['vertices_without_weight_fixed']=len(z)
        SK=skel(sf); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; X.IB=SK['IB']; keep=list(range(SK['n'])); assert m['bi'][m['bw']>0].max()<SK['n']; I['skeleton']=os.path.basename(sf); I['bind_error']=round(SK['err'],6)
        X.build(out+'mesh.glb',[(o,m,mt,np.zeros(len(m['pos']),bool))],keep); I['bones']=[dict(name=n,parent=SK['name'][q] if q>=0 else None,bind_pos=SK['W'][i,:3,3].round(4).tolist()) for i,(n,q) in enumerate(zip(SK['name'],SK['parent']))]
        used=np.unique(np.concatenate([m['idx'][a:a+n] for _,a,n,_ in m['subs']])); top=m['bi'][np.arange(len(m['pos'])),m['bw'].argmax(1)]; I['collision']=[]; h=np.c_[m['pos'],np.ones(len(m['pos']))]; geo=[]
        for b in np.unique(top[used]):
            v=used[top[used]==b]; geo.append((int(b),v)); I['collision'].append(dict(bone=SK['name'][b],vertices=len(v),bone_local=box((h[v]@SK['IB'][b].T)[:,:3]),object=box(m['pos'][v])))
        one=((m['bw']>0).sum(1)[used]==1).mean(); I['vertices_on_one_bone']=round(float(one),4)
        own=os.path.dirname(os.path.dirname(sf))+'/animation/_cmn/'; L=[(os.path.basename(x)[:-5],x,'remake') for x in sorted(glob.glob(own+'*.cani')) if not c.get('only') or os.path.basename(x)[:-5] in c['only']]
        old=[x for x in sorted(glob.glob(AN+'cp11demonssouls/model/obj/%s/hkx/_cmn/a*.cani'%o[:5]))]; L+=[(os.path.basename(x)[:-5],x,'cp11') for x in old if os.path.basename(x)[:-5] not in [y[0] for y in L] and o[:5]!='o0500']
        L+=[('cs_'+x,CS+x+'.cani','cutscene scn020001') for x in c.get('cs',[])]
        for x in glob.glob(out+'anim/*.glb'): os.remove(x)
        for n,x,src in L:
            try:
                a=A.load(x)
                if a['quat'].shape[1]!=SK['n']: raise A.Unknown('tracks %d bones %d'%(a['quat'].shape[1],SK['n']))
            except Exception as e: I.setdefault('clips_failed',[]).append('%s: %r'%(n,e)); continue
            key=o+'_'+n; EX.build_anim(out+'anim/'+n+'.glb',keep,key,a); W=K.world(K.mats(a['scale'],a['quat'],a['trans']),SK['parent']); V0=skinv(m,W[0]@SK['IB']); mv=[]
            for b,v in geo:
                q=h[v].mean(0); P=np.einsum('fij,j->fi',W[:,b]@SK['IB'][b],q)[:,:3]; Rl=np.array([ang(w[:3,:3]@W[0,b,:3,:3].T) for w in W[:,b]]); d=P-P[0]; r=W[-1,b,:3,:3]@W[0,b,:3,:3].T; s2=2*np.sin(np.radians(Rl[-1])); ax=(np.array([r[2,1]-r[1,2],r[0,2]-r[2,0],r[1,0]-r[0,1]])/s2).round(3).tolist() if Rl[-1]>.5 and Rl[-1]<179 else None
                mv.append(dict(bone=SK['name'][b],end_turn_deg=round(Rl[-1],2),end_turn_axis=ax,largest_turn_deg=round(float(Rl.max()),2),end_move=d[-1].round(4).tolist(),largest_move_m=round(float(np.linalg.norm(d,axis=1).max()),4),hinge_move_m=round(float(np.linalg.norm(W[-1,b,:3,3]-W[0,b,:3,3])),4)))
            still=[i for i in range(1,a['n']) if abs(W[i]-W[i-1]).max()>1e-4]
            I['clips'].append(dict(name=n,asset=key,source=src,file=x,frames=a['n'],fps=round(a['fps'],3),seconds=round((a['n']-1)/a['fps'],4),moves_from_s=round((still[0]-1)/a['fps'],3) if still else None,moves_until_s=round(still[-1]/a['fps'],3) if still else None,first_frame_off_bind_m=round(float(np.linalg.norm(V0-m['pos'],axis=1).max()),4),bones=mv))
        if X.SCALED: I['clips_with_scaled_bones']={k:len(v) for k,v in X.SCALED.items()}
    MT,TL=EX.mat_files(X.MATS,out); textures(MT,TL,out); json.dump(MT,open(out+'materials.json','w'),indent=1); I['materials']=list(MT); I['materials_not_found']=[k for k,v in MT.items() if not v['found']]
    print('%s %s verts %d tris %d bones %d mats %s%s'%(o,'skinned' if sk else 'rigid',I['vertices'],I['triangles'],len(I['bones']),len(MT),' NOT FOUND '+str(I['materials_not_found']) if I['materials_not_found'] else ''),'bind err %.1e'%I.get('bind_error',0),I.get('left_out',''),I.get('clips_failed',''),'scaled',I.get('clips_with_scaled_bones',''),flush=True)
    for x in I['clips']: print('   ',x['name'],x['source'],x['seconds'],'s, first frame off bind',x['first_frame_off_bind_m'],[(b['bone'],b['end_turn_deg'],b['end_move']) for b in x['bones']][:4])
    return I
_run=run
def run(o):
    try: return _run(o)
    except Exception as e: leave.note(e,o); raise
def fog():
    P=placements(); F=[]
    for o,n in FOG.items():
        with thing(o):
         E=ents(R+'other/particles/fogdoors/_cmn/fd_m02_00_%s.cgpr'%n); L=next(x for x in E if x[0].startswith('Point_fog')); g=lambda h:bol_convert.val(L[2],h); _,mk,_=script(o)
         b=open(R+'effects/particles/fogdoors/_cmn/fd_m02_00_%s.cprt'%n,'rb').read(); tx=sorted({x.decode() for x in re.findall(rb'\$/[ -~]+?\.ctxr',b)}); v=glob.glob(R+'models/cp11demonssouls/model/obj/%s/hkx/_cmn/*_collision.cmsh'%o)
         F.append(dict(name=o,effect='$/particles/fogdoors/****/fd_m02_00_%s.cprt'%n,mesh=None,placed=P.get(o,[]),markers=mk,light=dict(pos=tr(L[2])[9:12],colour=g('f83cb4e5'),intensity=g('4a3284f8'),range=g('d311813a'),radius=g('d6ab3c0b')),layers=sorted({x.decode() for x in re.findall(rb'fd_m02_00_[a-z0-9_]+:([0-9a-z_]+)',b)}),textures=tx,old_collision=[os.path.basename(x) for x in v]))
    return F
if __name__=='__main__':
    J=json.load(open(OUT+'objects.json')) if os.path.exists(OUT+'objects.json') else {'objects':{}}
    os.makedirs(OUT,exist_ok=True); bad=[]
    for o in sys.argv[1:] or list(O):
        try: J['objects'][o]=run(o)
        except Exception: import traceback; bad.append(o); print(o,'FAILED',traceback.format_exc()[-900:],flush=True)
    J['note']='metres, Y up, as in the original files and in the .glb; Unreal place = (x,z,y)*100 (ue_* fields). bone_local boxes are in the bind-pose space of the bone, original axes. Markers: 191 = where the player stands, 192 = top of the ladder, 200 and others = effect points.'
    J['fog']=fog(); import fogsize
    for f in J['fog']: f['card_width_height_m']=list(fogsize.size(f['effect'].split('/')[-1][:-5]))
    J['corpses']=[x for k in('o0500','o0502','o0503') for x in placements().get(k,[]) if x.get('model')]
    json.dump(J,open(OUT+'objects.json','w'),indent=1); print('objects',len(J['objects']),'failed',bad)
