import sys,os,json,struct,re,csv; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cmsh, char_skel as K, char_anim as A, char_mesh as C
from char_view import KNIGHT,BODY,SWORD,SHIELD,SK,IB
OUT='E:/DemonsSouls/source/nexus_ue/export_bol/char/'
N=SK['name']; PAR=SK['parent']
EXTRA='r_weapon l_weapon r_shield l_shield r_weapon_to_left sheathed_shield sheathed_bow b_wepon_case0_r b_wepon_case0_l l_wepon_case r_wepon_case l_foot_tgt r_foot_tgt throw_defender vfx head l_hand r_hand'.split()
from glb_write import GLB
MATS={}; SCALED={}
def mname(c):
    n=c.split('/')[-1].split('.')[0].lower(); MATS[n]=c; return n
def parts(paths):
    P=[]
    for p in paths:
        m=C.read(C.M+p); sl=C.slots(C.M+p[:-5]+'.cmdl'); S=N.index('skin_root'); bad=((m['bi']==S)&(m['bw']>0)).any(1); P.append((p,m,sl,bad))
        if bad.any(): print('   ',os.path.basename(p),int(bad.sum()),'vertices on skin_root, bbox',m['pos'][bad].min(0).round(3),m['pos'][bad].max(0).round(3),'in',[n for n,a,c,_ in m['subs'] if bad[m['idx'][a:a+c]].any()])
    return P
def keepset(lists):
    u=set(N.index(x) for x in EXTRA if x in N)
    for P in lists:
        for _,m,_,bad in P: g=~bad; u|=set(np.unique(m['bi'][g][m['bw'][g]>0]).tolist())
    for i in list(u):
        while PAR[i]>=0: i=PAR[i]; u.add(i)
    return sorted(u)
def skel_nodes(keep):
    ix={b:i for i,b in enumerate(keep)}; nodes=[]
    for b in keep:
        x={'name':N[b],'translation':SK['trans'][b].tolist(),'rotation':(SK['quat'][b]/np.linalg.norm(SK['quat'][b])).tolist()}
        ch=[ix[c] for c in keep if PAR[c]==b]
        if ch: x['children']=ch
        nodes.append(x)
    return nodes,ix
def mesh(g,P,ix):
    prims={}; extra=[]
    for p,m,sl,bad in P:
        nv=len(m['pos']); n,t,s=cmsh.frame(m['qut']); j=np.vectorize(lambda b:ix.get(b,0))(np.where(m['bw']>0,m['bi'],0)).astype('<u2'); j[m['bw']==0]=0
        at={'POSITION':g.add(m['pos'].astype('<f4'),5126,'VEC3',34962,True),'NORMAL':g.add((n/np.linalg.norm(n,axis=1)[:,None]).astype('<f4'),5126,'VEC3',34962),
            'TANGENT':g.add(np.c_[t/np.linalg.norm(t,axis=1)[:,None],-s].astype('<f4'),5126,'VEC4',34962),'TEXCOORD_0':g.add(m['uv0'].astype('<f4'),5126,'VEC2',34962)}
        at['JOINTS_0']=g.add(j,5123,'VEC4',34962); at['WEIGHTS_0']=g.add((m['bw']/255.).astype('<f4'),5126,'VEC4',34962)
        by={}
        for name,a,c,_ in m['subs']:
            tri=m['idx'][a:a+c].reshape(-1,3); tri=tri[~bad[tri].any(1)]
            if len(tri): by.setdefault(mname(sl[name]),[]).append(tri.reshape(-1))
        for k,v in by.items(): extra.append((k,{'attributes':at,'indices':g.add(np.concatenate(v).astype('<u4'),5125,'SCALAR',34963)}))
    mats=sorted(set(k for k,_ in extra)); pr=[{**p,'material':mats.index(k)} for k,p in extra]
    return pr,[{'name':k} for k in mats]
def skin(g,keep): return {'joints':list(range(len(keep))),'skeleton':0,'inverseBindMatrices':g.add(IB[keep].transpose(0,2,1).astype('<f4').copy(),5126,'MAT4')}
def steady(a):
    q=a['quat'].copy(); t=a['trans'].copy()
    for r in('lower_root','upper_root'):
        i=N.index(r); q0=np.broadcast_to(SK['quat'][i],q[:,i].shape); inv=q0*[-1,-1,-1,1]; d=A.qmul(inv,q[:,i])
        for c in range(len(N)):
            if PAR[c]==i: t[:,c]=np.einsum('fij,fj->fi',K.qmat(d),t[:,c]); q[:,c]=A.qmul(d,q[:,c])
        q[:,i]=q0
    return q,t
def anim(g,a,keep,ix,name):
    q,t=steady(a); n=a['n']; T=(np.arange(n)/a['fps']).astype('<f4'); tm=g.add(T,5126,'SCALAR',mm=True); te=g.add(T[[0,-1]],5126,'SCALAR',mm=True); S=[];H=[]
    for b in keep:
        Q=q[:,b]/np.linalg.norm(q[:,b],axis=1)[:,None]
        for f in range(1,n):
            if Q[f]@Q[f-1]<0: Q[f]=-Q[f]
        W=[('rotation',Q,'VEC4'),('translation',t[:,b],'VEC3')]
        if abs(a['scale'][:,b]-1).max()>1e-3: W.append(('scale',a['scale'][:,b],'VEC3')); SCALED.setdefault(name,[]).append(N[b])
        for path,v,ty in W:
            c=np.abs(v-v[0]).max()<1e-6; v=(v[[0,-1]] if c else v).astype('<f4')
            S.append({'input':te if c else tm,'output':g.add(v,5126,ty),'interpolation':'LINEAR'}); H.append({'sampler':len(S)-1,'target':{'node':ix[b],'path':path}})
    return {'name':name,'samplers':S,'channels':H}
def build(path,P,keep,clips=()):
    g=GLB(); nodes,ix=skel_nodes(keep); pr,mats=mesh(g,P,ix); sk=skin(g,keep); base=os.path.basename(path)[:-4]
    nodes.append({'name':base,'mesh':0,'skin':0}); j={'scenes':[{'nodes':[0,len(nodes)-1]}],'nodes':nodes,'meshes':[{'name':base,'primitives':pr}],'materials':mats,'skins':[sk]}
    if clips: j['animations']=[anim(g,a,keep,ix,n) for n,a in clips]
    g.save(j,path)
def build_anim(path,keep,name,a):
    g=GLB(); nodes,ix=skel_nodes(keep); p=K.world(K.mats(SK['scale'],SK['quat'],SK['trans']),PAR)[N.index('pelvis'),:3,3]
    pos=(p+np.array([[0,0,0],[.001,0,0],[0,.001,0]])).astype('<f4'); jt=np.zeros((3,4),'<u2'); jt[:,0]=ix[N.index('pelvis')]
    at={'POSITION':g.add(pos,5126,'VEC3',34962,True),'JOINTS_0':g.add(jt,5123,'VEC4',34962),'WEIGHTS_0':g.add(np.tile([1.,0,0,0],(3,1)).astype('<f4'),5126,'VEC4',34962)}
    sk=skin(g,keep); nodes.append({'name':'anim_marker','mesh':0,'skin':0})
    g.save({'scenes':[{'nodes':[0,len(nodes)-1]}],'nodes':nodes,'meshes':[{'name':'anim_marker','primitives':[{'attributes':at,'indices':g.add(np.arange(3,dtype='<u4'),5125,'SCALAR',34963)}]}],'skins':[sk],'animations':[anim(g,a,keep,ix,name)]},path)
CORE=[0,1,100,101,200,201,202,203,210,500,501,502,503,510,520,610,620,640,680,690,700,701,702,703]
def cliplist():
    d={}
    for x in csv.DictReader(open('E:/DemonsSouls/data/other/misc/animationnamemappings/animationimportdefinitions_c0000_anims.csv',encoding='utf-8-sig')): d.setdefault(int(x['ID']),(x['Name'],x['Loop']=='TRUE'))
    L=[]
    for c in('a00','a23','a48'):
        for f in sorted(os.listdir(A.A+c+'/_cmn')):
            m=re.fullmatch(c+r'_(\d{4})\.cani',f)
            if m:
                i=int(m[1]); nm,lp=d.get(i,('Unnamed',False))
                if nm.startswith('_UNUSED') or (c=='a00' and (7600<=i<8000 or 8380<=i<8900 or i in(9600,9610))) or (c=='a48' and i not in(5100,)): continue
                L.append((c,i,nm,lp,c+'/_cmn/'+f))
    for s,n,b in(('l','L',702),('r','R',703)):
        for g in('45','135'): L+=[('a00',b,'Roll%s%s'%(n,g),False,'a00/_cmn/bp00_roll_%s_%s.cani'%(s,g)),('a00',b+20,'Roll%s%sHeavy'%(n,g),False,'a00/_cmn/bp00_roll_ovrb_%s_%s.cani'%(s,g))]
    return L
if __name__=='__main__':
    os.makedirs(OUT+'anim',exist_ok=True); kn=parts(KNIGHT); bd=parts(BODY); keep=keepset([kn,bd]); print('bones kept',len(keep),'of',len(N))
    clips={}; info=[]; fail=[]; root=N.index('bone_root')
    for c,i,nm,lp,f in cliplist():
        try: a=A.load(f)
        except Exception as e: fail.append((f,repr(e))); continue
        key='%s_%04d_%s'%(c,i,nm); clips[key]=a
        try: build_anim(OUT+'anim/'+key+'.glb',keep,key,a)
        except A.Unknown as e: fail.append((f,str(e))); continue
        t=a['trans'][:,root]; d=t[-1]-t[0]; st=np.linalg.norm(np.diff(t[:,[0,2]],axis=0),axis=1).sum(); R=K.qmat(a['quat'][[0,-1],root]); r=R[1]@R[0].T; yaw=np.degrees(np.arctan2(r[0,2],r[2,2]))
        info.append(dict(name=key,source=f,loop=lp,frames=a['n'],fps=a['fps'],seconds=round((a['n']-1)/a['fps'],4),root_start=t[0].round(4).tolist(),root_move=d.round(4).tolist(),root_distance=round(float(np.hypot(d[0],d[2])),4),root_path=round(float(st),4),root_turn_deg=round(float(yaw),1)))
    json.dump(dict(note='metres, Y up, faces -Z; forward = -Z, right = +X. Root motion is in bone_root.',clips=info),open(OUT+'clips.json','w'),indent=1)
    core=[(x['name'],clips[x['name']]) for x in info if x['name'][:3]=='a00' and int(x['name'][4:8]) in CORE and not re.search(r'(45|135)',x['name'][8:])]
    build(OUT+'char_knight.glb',kn,keep); build(OUT+'char_knight_core_anims.glb',kn,keep,core); build(OUT+'char_body.glb',bd,keep)
    import bol_convert
    for p,b in(SWORD,SHIELD):
        m=cmsh.read(C.M+p); sl=C.slots(re.sub(r'_instalod0\.cmsh','.cmdl',C.M+p)); bol_convert.glb(m,{k:mname(v) for k,v in sl.items()},OUT+os.path.basename(p).replace('_instalod0.cmsh','.glb'))
    mt={}
    for n,c in MATS.items():
        b=open('E:/DemonsSouls/data/materials/'+c[2:].replace('/****/','/_cmn/'),'rb').read() if os.path.exists('E:/DemonsSouls/data/materials/'+c[2:].replace('/****/','/_cmn/')) else b''
        sh=re.search(rb'/([a-z]+)/([0-9a-f]{8})/\*\*\*\*/bundled',b); mt[n]={'cmat':c,'found':bool(b),'shader':sh.group(0).decode()[:14] if sh else '','tex':[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]}
    json.dump(mt,open(OUT+'materials.json','w'),indent=1); print('clips',len(info),'failed',len(fail)); [print('  ',x) for x in fail]; print('clips with scaled bones',SCALED); print('materials',{k:(v['found'],len(v['tex'])) for k,v in mt.items()})
