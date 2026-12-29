import sys,os,json,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import leave, b12_scene as B, numpy as np, char_mesh as CM, char_skel as K, char_anim as A, obj_export as OE, brk_props as P
S=B.S; C=B.C; AN=B.D+'animations/'; OUT='E:/DemonsSouls/source/nexus_ue/export_bol/body/'; os.makedirs(OUT,exist_ok=True)
def no_shape(f): raise leave.bad(f,'names no shape')
find=lambda p:AN+p[2:].replace('/****/','/_cmn/'); RES={}; MESH={}; bad=[]
for lv,E,G in(('Boletaria','export_bol/','/Game/Boletaria'),('Tutorial','export_tut/','/Game/Tutorial')):
    sc=json.load(open('E:/DemonsSouls/source/nexus_ue/'+E+'scene.json')); names={q:d['cmat'] for q,d in sc['mats'].items()}; made={}; rows=[]; hide=[]
    for r in sorted({i['r'] for i in sc['inst']}):
        try: import glob; T=P.tree(glob.glob(B.D+'other/scripts/worlds/'+r[:6]+'_00_00/'+r+'/_cmn/'+r+'.cgpr')[0])
        except Exception as e: leave.note(e,r); print('no room',r,repr(e)[:100]); continue
        for x in T:
            if x.n!='generic_dead_body': continue
            raw=lambda c:c.b[c.o-9:c.e]; g=lambda e:[y.decode() for c in x.c for y in re.findall(rb'\$/[ -~]+?\.'+e+rb'(?=[^a-z0-9]|$)',raw(c)+b'\0')]
            cm=list(dict.fromkeys(g(b'cmdl'))); sk=g(b'cskl'); an=g(b'cani'); t,s=P.xform(x)
            for m in cm:
                if not(sk and an): print(lv,r,C.nm(m),'rigid, stays'); continue
                key=(m,sk[0],an[0])
                if key not in made:
                    try:
                        f=S.res(m,'models'); gm,mt,_=B.model(f); gm=gm or no_shape(f); M=CM.read(S.res(gm,'models')); n='body_'+C.nm(m)+'_'+C.nm(an[0])
                        q=OE.skel(find(sk[0])); a=A.load(find(an[0])); assert a['quat'].shape[1]==q['n']; W=K.world(K.mats(a['scale'],a['quat'],a['trans']),q['parent'])[-1]
                        T2=W@q['IB']; w=M['bw']/255.; w=w/np.maximum(w.sum(1,keepdims=True),1e-9); X=np.einsum('vk,vkab->vab',w,T2[M['bi']]); X[M['bw'].sum(1)==0]=np.eye(4)
                        pos=np.einsum('vab,vb->va',X[:,:3,:3],M['pos'])+X[:,:3,3]; nn,tt,sg=C.cmsh.frame(M['qut']); nn=np.einsum('vab,vb->va',X[:,:3,:3],nn); tt=np.einsum('vab,vb->va',X[:,:3,:3],tt); nn/=np.linalg.norm(nn,axis=1,keepdims=True)+1e-9; tt/=np.linalg.norm(tt,axis=1,keepdims=True)+1e-9
                        fr=C.cmsh.frame; C.cmsh.frame=lambda _q:(nn,tt,sg); M['pos']=pos.astype('f4'); sl={a_:C.uniq(b,names) for a_,b in mt.items()}; C.glb(M,sl,OUT+n+'.glb'); C.cmsh.frame=fr
                        used={sl[z[0]] for z in M['subs']}; miss=[z for z in used if z not in names]
                        made[key]=n; MESH.setdefault(n,dict(slots=sorted(used),mi=G+'/MI/',new=miss)); p=M['pos']; print(lv,n,'size',(p.max(0)-p.min(0)).round(2),'lowest',p[:,1].min().round(2),'new mats',miss)
                    except Exception as e: leave.note(e,m); made[key]=None; bad.append((lv,m,repr(e)[:200]))
                if made[key]:
                    t=[float(v) for v in t]; V=lambda a:[a[0],a[2],a[1]]; rows.append(dict(mesh='/Game/Ds/corpse/'+made[key],pos=[round(v*100,2) for v in V(t[9:12])],ax=V(t[0:3]),ay=V(t[6:9]),az=V(t[3:6]),s=[float(s[0]),float(s[2]),float(s[1])])); hide.append(dict(mesh=C.nm(m),pos=rows[-1]['pos']))
    RES[lv]=dict(place=rows,hide=hide); print(lv,'bodies',len(rows))
json.dump(dict(levels=RES,meshes=MESH),open(OUT+'bodies.json','w')); print('bad',bad)
