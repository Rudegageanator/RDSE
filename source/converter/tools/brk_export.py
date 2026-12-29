import sys,os,json,collections,math; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cmsh, char_mesh as C, bol_convert as BC, bol_scene as B, brk_hkt as K
from brk_props import *
from glb_write import GLB
from leave import thing,bad
ROOT='E:/DemonsSouls/source/nexus_ue/export_bol/'; OUT=ROOT+'brk/'; os.makedirs(OUT,exist_ok=True)
SC=json.load(open(ROOT+'scene.json')); MN={v['cmat']:k for k,v in SC['mats'].items()}; NEW={}
r5=lambda a:[round(float(x),5)+0. for x in a]
def mname(c):
    if c in MN: return MN[c]
    n=BC.nm(c); NEW[n]=c; return n
def qm(q):
    x,y,z,w=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def pk3(v):
    e=np.frombuffer(np.array([(v[3]&0xffff)<<16],'<u4').tobytes(),'<f4')[0]; return np.array([float(np.int32(np.uint32((x&0xffff)<<16)))*float(e) for x in v[:3]])
def scene_names():
    I=SC['inst']; out={}; by={}; gone=[]; n_=0
    for k,q in enumerate(I): by.setdefault(q['r'],[]).append(k)
    for r in B.ROOMS+['m02_00_00_00_everywhere']:
        W=by.pop(r,[]); Er=None
        if os.path.exists(path(r)):
            with thing(r): Er=tree(path(r))
        if Er is None: gone+=W; continue
        j=0
        for i,x in enumerate(Er):
            for c in x.c:
                if c.cls!=0x8285e8fa: continue
                m=re.search(rb'\$/[ -~]*?\.cmdl',c.b[c.o:c.e]); t,_=xform(x)
                if not m or t is None or j>=len(W): continue
                q=I[W[j]]; n=BC.nm(m.group(0).decode())
                if q['n']==x.n and q['t']==[float(v) for v in t] and (q['m']==n or q['m'].startswith(n+'_')): out[r,i]=(q['m'],W[j]); j+=1
        n_+=j
        if j!=len(W): raise ValueError('scene.json only matched to %d of %d in %s'%(j,len(W),r))
    if by: raise ValueError('rooms of scene.json that nobody reads: %s'%sorted(by)[:5])
    if gone: print('things of rooms whose file is not there',len(gone))
    return out
def hull(t,ref,M=np.eye(3),p=np.zeros(3)):
    s=t.item(ref)[0]; n=t.name(ref)[4:]
    if n=='CompoundShape':
        V=[];N=[]
        for q in s['instances']['elements']:
            if not isinstance(q['shape'],tuple) or not q['shape'][1]: continue
            T=np.array(q['transform'],float).reshape(4,4); R=T[:3,:3].T; sc=np.array(q['scale'][:3]) if 'scale' in q else np.ones(3); a,b=hull(t,q['shape'][1]); V.append((a*sc)@R.T+T[3,:3]); N+=b
        return np.concatenate(V)@M.T+p,N
    if n=='CompressedMeshShape': return np.zeros((0,3)),[n]
    v=np.array([[a['x'],a['y'],a['z']] for a in s['hull']['vertices']],float); r=s['convexRadius']
    if n in('CapsuleShape','SphereShape') and r: v=np.concatenate([v+r*np.array(d) for d in np.r_[np.eye(3),-np.eye(3)]])
    return v@M.T+p,[n]
def havok(a):
    f=B.D+'other/'+a[2:].replace('/****/','/_ps5/'); t=K.Tag(f); P=t.item(next(i for i in range(1,len(t.I)) if t.name(i)=='hknpPhysicsSystemData'))[0]; out=[]
    for b in P['bodyCinfos']:
        R=qm(b['orientation']); p=np.array(b['position'][:3]); s=t.item(b['shape'][1])[0]; com=None; vol=None
        for e in (t.item(s['properties'][1])[0]['entries'] if s['properties'][1] else []):
            if t.name(e['object'][1])=='hknpShapeMassProperties': m=t.item(e['object'][1])[0]['compressedMassProperties']; com=R@pk3(m['centerOfMass']['values'])+p; vol=m['volume']
        V,N=hull(t,b['shape'][1]); mt=P['materials'][b['materialId']]; mp=P['motionProperties'][b['motionPropertiesId']]
        out.append(dict(name=b['name'],R=R,p=p,q=b['orientation'],com=com,vol=vol,mass=b['mass'],V=V,shape=N,fr=mt['dynamicFriction'],re=mt['restitution'],ld=mp['linearDamping'],ad=mp['angularDamping'],g=mp['gravityFactor']))
    return out,[c for c in P['constraintCinfos']]
def no_shape(f): raise bad(f,'names no shape')
def broken(s,a):
    n=BC.nm(s); g,sl,_=B.model(B.res(s,'models'))
    if not g: raise bad(B.res(s,'models'),'names no shape')
    m=C.read(B.res(g,'models')); H,con=havok(a); bi=m['bi'][np.arange(len(m['pos'])),m['bw'].argmax(1)]
    if ((m['bw']>0).sum(1)!=1).any(): raise ValueError('more than one bone per vertex '+n)
    used=np.unique(bi)
    if used.min()<1 or used.max()>len(H): raise ValueError('bones %s for %d bodies %s'%(used,len(H),n))
    P=[];J=[]; far=0
    for k,h in enumerate(H,1):
        v=m['pos'][bi==k]
        if not len(v): print('   piece without triangles',n,h['name']); v=h['V']@h['R'].T+h['p']
        com=h['com'] if h['com'] is not None else (v.min(0)+v.max(0))/2
        L=(v-h['p'])@h['R']; w=h['V'] if len(h['V']) else L; lo,hi=w.min(0),w.max(0); far=max(far,float(np.abs(np.r_[L.min(0)-lo,L.max(0)-hi]).max())); c=h['R']@((lo+hi)/2)+h['p']
        x=dict(j=h['name'].replace('_geo',''),c=r5(com),h=r5((hi-lo)/2),v=float('%.4g'%(h['vol'] or np.prod(hi-lo))),m=round(h['mass'],2))
        if np.abs(c-com).max()>1e-3: x['o']=r5(c-com)
        if abs(h['q'][3])<.99999: x['q']=r5(h['q'])
        if not len(h['V']): x['s']='mesh'
        elif len(h['shape'])>1: x['s']='compound%d'%len(h['shape'])
        elif h['shape'][0]!='BoxShape': x['s']=h['shape'][0][:-5].lower()
        P.append(x); J.append(com)
    G=GLB(); nodes=[{'name':'Bone_root','children':list(range(1,len(H)+1))}]+[{'name':x['j'],'translation':[float(v) for v in c]} for x,c in zip(P,J)]
    IB=np.tile(np.eye(4),(len(H)+1,1,1)); IB[1:,:3,3]=-np.array(J); nr,tn,sg=cmsh.frame(m['qut']); nv=len(bi); jt=np.zeros((nv,4),'<u2'); jt[:,0]=bi; wt=np.zeros((nv,4),'<f4'); wt[:,0]=1
    at={'POSITION':G.add(m['pos'].astype('<f4'),5126,'VEC3',34962,True),'NORMAL':G.add((nr/np.linalg.norm(nr,axis=1)[:,None]).astype('<f4'),5126,'VEC3',34962),'TANGENT':G.add(np.c_[tn/np.linalg.norm(tn,axis=1)[:,None],-sg].astype('<f4'),5126,'VEC4',34962),
        'TEXCOORD_0':G.add(m['uv0'].astype('<f4'),5126,'VEC2',34962),'JOINTS_0':G.add(jt,5123,'VEC4',34962),'WEIGHTS_0':G.add(wt,5126,'VEC4',34962)}
    by={}
    for q,i,c,_ in m['subs']:
        f=sl.get(q) or next((v for k,v in sl.items() if len(k)>12 and q.endswith(k)),None)
        if not f: raise ValueError('no material for '+n+' '+q)
        by.setdefault(mname(f),[]).append(m['idx'][i:i+c])
    mats=list(by); pr=[{'attributes':at,'indices':G.add(np.concatenate(v).astype('<u4'),5125,'SCALAR',34963),'material':k} for k,v in enumerate(by.values())]
    nodes.append({'name':n,'mesh':0,'skin':0})
    G.save({'scenes':[{'nodes':[0,len(nodes)-1]}],'nodes':nodes,'meshes':[{'name':n,'primitives':pr}],'materials':[{'name':k} for k in mats],'skins':[{'joints':list(range(len(H)+1)),'skeleton':0,'inverseBindMatrices':G.add(IB.transpose(0,2,1).astype('<f4').copy(),5126,'MAT4')}]},OUT+n+'.glb')
    h=H[0]; same=all((q['fr'],q['re'],q['g'],q['ld'],q['ad'])==(h['fr'],h['re'],h['g'],h['ld'],h['ad']) for q in H)
    print('%-44s pieces %2d tris %6d materials %d | piece outline to Havok shape %.3f m, constraints %d%s'%(n,len(H),len(m['idx'])//3,len(mats),far,len(con),'' if same else ' MIXED'))
    return dict(glb=n+'.glb',mats=mats,friction=round(h['fr'],3),bounce=round(h['re'],3),pieces=P),(m['pos'].min(0),m['pos'].max(0)),len(m['idx'])//3
WHO={H('kAll'):'all',H('kPlayerOnly'):'player',H('kObjects'):'objects',H('kEnemies'):'enemies',H('kEvent'):'event',H('kInherit'):'inherit'}
def kind(x,E):
    d=comp(x,'CP11General','DamageListener'); s=comp(x,'CP11General','Destructible'); r=comp(x,'RigidBody','Destructible'); bc=comp(x,'CP11General','BurnController'); u=next(E[j] for j in x.ch if E[j].n=='Unbroken'); sm=next(E[j] for j in x.ch if E[j].n=='Simulated'); col=comp(u,'Collision'); skin=comp(sm,'Model').sub==H('Skin')
    k=dict(type=x.n.split('_')[0].lower(),skinned=int(skin),hp=s.int('Hp',d=1),min_damage=[d.int('DamageThreshold',d=0),d.int('FireDamageThreshold',d=1),d.int('MagicDamageThreshold',d=1)],source=WHO.get(d.int(0x62f40c79,d=0)&0xffffffff,'all'),
        attack=int(d.bit('DoesAttackingTrigger',d=True)),arrow=int(d.bit('DoesArrowTrigger',d=True)),magic=int(d.bit('DoesMagicTrigger',d=True)),roll=int(d.bit('DoesRollingTrigger')),walk=int(d.bit('DoesPlayerCollideTrigger')),fall=int(d.bit(0x18aa86a2)),flag_95ab097c=int(d.bit(0x95ab097c)),
        burst=[round(s.flt(a,d=q),3) for a,q in((0x315f0930,.3),(0x509baca4,1.),(0x976a7699,5.),(0x8a66f995,1.))],explosive=int(bool((s.int('Type','Mask',d=1) or 0)&8)))
    for e in [c for c in x.c if c.is_('CP11General','DamageListener')][1:]:
        k['extra']=dict(source=WHO.get(e.int(0x62f40c79,d=0)&0xffffffff,'all'),attack=int(e.bit('DoesAttackingTrigger',d=True)),arrow=int(e.bit('DoesArrowTrigger',d=True)),magic=int(e.bit('DoesMagicTrigger',d=True)),roll=int(e.bit('DoesRollingTrigger')),walk=int(e.bit('DoesPlayerCollideTrigger')),fall=int(e.bit(0x18aa86a2)))
    if bc: k['burn']=[bc.flt('BurnTime',d=5),bc.flt('MagicBurnTime',d=1.5)]
    if col: k['blocks']=int(not(col.txt('Behavior','CollisionMaterial') or '').endswith('trigger.ccmt')); k['block_shape']=('mesh' if col.sub==H('Mesh') else next((n for n in('Box','Cylinder','Sphere','Capsule') if (col.get('Shape') or b'')[:4]==struct.pack('<I',H(n))),'?').lower()); z=col.get('Shape','Size'); k['block_size']=r5(struct.unpack('<%df'%(len(z)//4),z)) if z else None
    k['surface']=(r.txt('Behavior','CollisionMaterial') or '').split('/')[-1].split('.')[0]
    P=r.get('Primitives')
    if P and len(P)>2 and not skin:
        q=Comp.__new__(Comp); q.b=P; q.o=2; q.e=len(P); z=q.get('Shape','Size'); o=struct.unpack('<3f',q.get('Offsets','PositionOffset'))
        k['body']=dict(shape=next((n for n in('Box','Cylinder','Sphere','Capsule','Plane') if q.get('Shape')[:4]==struct.pack('<I',H(n))),'?').lower(),size=r5(struct.unpack('<%df'%(len(z)//4),z)) if z else None,offset=r5(o),mass=round(q.flt('Mass',d=1),3),gravity=q.flt('Motion','GravityMultiplier'),linear_damping=q.flt('Motion','LinearDamping'),angular_damping=q.flt('Motion','AngularDamping'))
    fx=[];snd=[]
    def walk(j,top):
        e=E[j]
        if comp(e,'RigidBody','Destructible'): return
        top=e.n if e.n.endswith('FX') else top
        for c in e.c:
            if c.is_('ParticleInstance') and 'Burn' not in top: fx.append(c.txt('CommonProperties','ParticleSystem'))
            if c.is_('SoundGeneral','SoundEventPlayer') and 'Burn' not in top: snd.append(c.txt('Common','EventName'))
        for c in e.ch: walk(c,top)
    for j in x.ch: walk(j,'')
    k['fx']=sorted(set(f.split('/')[-1][:-5] for f in fx if f)); k['sound']=sorted(set(q for q in snd if q)); return k
def main():
    N=scene_names(); print('scene.json pieces matched',len(N)); KD=[];KI={};MD={};BB={};PL=[];gid={}; miss=[]; T=[]; tr=0; cmp=[]
    for r in B.ROOMS:
        with thing(r):
         if not os.path.exists(path(r)): continue
         E=tree(path(r)); own={c.g:x.i for x in E for c in x.c}; own.update({x.g:x.i for x in E})
         for x in E:
             with thing(x.n):
              rb=comp(x,'RigidBody','Destructible')
              if not rb: continue
              u=next((E[j] for j in x.ch if E[j].n=='Unbroken'),None); s=next((E[j] for j in x.ch if E[j].n=='Simulated'),None)
              if u is None or s is None: miss.append((r,x.n,(rb.txt('PhysicsAsset') or '').split('/')[-1])); continue
              if (r,u.i) not in N or (r,s.i) not in N: miss.append((r,x.n,'not in scene.json')); continue
              (wn,wi),(bn,bi)=N[r,u.i],N[r,s.i]; mp=comp(s,'Model').txt('Instance','Model'); k=kind(x,E); q=json.dumps(k,sort_keys=True)
              if q not in KI: KI[q]=len(KD); KD.append(dict(k,count=0))
              KD[KI[q]]['count']+=1
              if bn not in MD:
                  if k['skinned']: MD[bn],BB[bn],t=broken(mp,rb.txt('PhysicsAsset')); tr+=t
                  else:
                      g,_,_2=B.model(B.res(mp,'models')); g=g or no_shape(B.res(mp,'models')); m=cmsh.read(re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',B.res(g,'models')) if not ok(B.res(g,'models')) else B.res(g,'models')); lo,hi=m['pos'].min(0),m['pos'].max(0); BB[bn]=(lo,hi); MD[bn]=dict(static=1,pieces=[dict(j='',c=r5((lo+hi)/2),h=r5((hi-lo)/2),v=float('%.4g'%np.prod(hi-lo)))])
              if wn not in BB:
                  g,_,_2=B.model(B.res(comp(u,'Model').txt('Instance','Model'),'models')); g=g or no_shape(B.res(comp(u,'Model').txt('Instance','Model'),'models')); f=B.res(g,'models'); f=f if ok(f) else re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',f); m=cmsh.read(f); BB[wn]=(m['pos'].min(0),m['pos'].max(0))
              if bn!=wn and (wn,bn) not in T: T.append((wn,bn)); cmp.append((max(float(np.abs(BB[wn][0]-BB[bn][0]).max()),float(np.abs(BB[wn][1]-BB[bn][1]).max())),wn,bn))
              t,sc=xform(u); st,_=xform(s); e=dict(k=KI[q],w=wn,b=bn,wi=wi,bi=bi,r=r,t=[float('%.7g'%v) for v in t]); gid[r,x.i]=len(PL)
              if max(abs(v-1) for v in sc)>1e-4: e['s']=r5(sc)
              if st!=t: e['bt']=[float('%.7g'%v) for v in st]
              lk=sorted({own[g] for c in x.c for a,ev,g,m,_ in c.links() if ev==H('ONBREAK') and m==H('BREAK') and g in own}); e['_l']=[(r,i) for i in lk if i!=x.i]; PL.append(e)
    for e in PL:
        l=[gid[a] for a in e.pop('_l') if a in gid]
        if l: e['l']=l
    J=dict(note='metres, Y up, as scene.json. places: k kind, w whole model, b broken model, wi/bi index in scene.json inst, r room, t 3 rows of the rotation then position, s scale, bt transform of the broken model when different, l places that break together with this one. pieces: j joint, c joint position = centre of mass, h half size of the collision box (Havok shape, often smaller than the picture), o box centre - c, q turn of the box xyzw, v volume m3, m mass in units of the game (about 50-150 for a board; use it as ratio), s shape when not a plain box. kinds.extra: a second rule of the same thing, either one breaks it.  kinds.burst: [inner radius, outer radius, inner speed, outer speed] m/s away from the hit point.',
        materials_new=NEW,kinds=KD,models=MD,places=PL)
    open(OUT+'brk.json','w').write(json.dumps(J,separators=(',',':')))
    print('places',len(PL),'kinds',len(KD),'models skinned',sum('glb' in m for m in MD.values()),'static',sum('static' in m for m in MD.values()),'pieces',sum(len(m['pieces']) for m in MD.values() if 'glb' in m),'triangles',tr,'| links',sum(len(e.get('l',[])) for e in PL),'| left out',miss,'| new materials',NEW,'| size',os.path.getsize(OUT+'brk.json'))
    print('whole / broken outline difference: median %.3f m'%np.median([c[0] for c in cmp])); [print('   %.3f %s | %s'%c) for c in sorted(cmp,reverse=True)[:14]]
def ok(f):
    try: cmsh.read(f); return True
    except Exception: return False
if __name__=='__main__': main()
