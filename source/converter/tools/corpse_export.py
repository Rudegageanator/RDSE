import sys,os,json,re,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_bol/corpse/'; SRC=OUT+'src/'; os.makedirs(SRC,exist_ok=True)
s=open(T+'obj_export.py',encoding='utf8').read(); a="OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in s; s=s.replace(a,'OUT=%r'%SRC); a="if o.startswith('o0500'): I['placed']"; assert a in s; s=s.replace(a,"if 0: I['placed']")
g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:s.index("if __name__=='__main__'")],'obj_export','exec'),g)
import brk_props as P, bol_convert, cmsh
from leave import thing
import leave
O=g['O']; DB=g['DB']; S=g['S']; C=g['C']; K=g['K']; A=g['A']; X=g['X']; EX=g['EX']; MR=g['R']; AN=g['AN']; SK=None
with g['thing']('all bodies that lie about'): SK=g['skel'](AN+DB+'generic_dead_body.cskl')
CL=AN+'props/dead_bodies/generic_dead_body/animation/_cmn/'; HOVER=35.0
WORLD=[('Boletaria','m02_00_00_00',0),('Tutorial','m08_00_00_00',0),('Tutorial','m08_01_00_00',0),('Nexus','m01_00_00_00',-48000),('Boletaria12','m02_01_00_00',0),('TutorialDragon','m08_02_00_00',0)]
short=lambda b:re.sub('^o0500_','',b).replace('female_thomas_','')
def rot(x,y,z):
    yaw=np.degrees(np.arctan2(x[1],x[0])); pitch=np.degrees(np.arctan2(x[2],np.hypot(x[0],x[1]))); sy=np.array([-np.sin(np.radians(yaw)),np.cos(np.radians(yaw)),0]); return [round(float(v),3)+0. for v in(pitch,yaw,np.degrees(np.arctan2(np.dot(z,sy),np.dot(y,sy))))]
V=lambda p:np.array([p[0],p[2],p[1]]); L3=lambda v,n=2:[round(float(x),n)+0. for x in v]; POSE={}
def no_shape(f): raise leave.bad(f,'names no shape')
def pose(c):
    if c not in POSE:
        if SK is None: raise leave.bad(AN+DB+'generic_dead_body.cskl','is not there or damaged')
        q=A.load(CL+c.replace('end','')+'.cani'); W=K.world(K.mats(q['scale'],q['quat'],q['trans']),SK['parent']); end=c.endswith('end'); assert end or abs(W-W[0]).max()<1e-4,(c,'moves'); POSE[c]=W[-1 if end else 0]@SK['IB']
    return POSE[c]
GJ=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['maps']; LOT={r['id']:r['lotItem_Rarity'] for r in json.load(open(R+'export_bol/data/ItemLotParam.json',encoding='utf8'))}
T12=json.load(open(R+'export_b12/game/corpses.json')); T12=T12 if isinstance(T12,list) else next(v for v in T12.values() if isinstance(v,list)); E12={c['n']:c['ent'] for c in T12}
G12=next(json.load(open(f,encoding='utf8')) for f in(R+'export_b12/game/merged/game.json',) if os.path.exists(f))['maps'].get('Boletaria12',{}) if os.path.exists(R+'export_b12/game/merged/game.json') else {}
def chests(f):
    from map_data import sections,nm; import struct
    X=lambda p:[round(-p[0]*100,1),round(p[2]*100,1),round(p[1]*100,1)]; b,S_=sections(f); Q=[]; T=[]
    for e in S_['PARTS_PARAM_ST']: Q.append((nm(b,e,struct.unpack_from('<Q',b,e)[0]),struct.unpack_from('<6f',b,e+0x20),struct.unpack_from('<i',b,e+struct.unpack_from('<Q',b,e+0x68)[0])[0]))
    for e in S_['EVENT_PARAM_ST']:
        if struct.unpack_from('<QIII',b,e)[2]!=4: continue
        a=struct.unpack_from('<16i',b,e+struct.unpack_from('<QQ',b,e+0x18)[1])
        if 0<=a[2]<len(Q): n,v,k=Q[a[2]]; T.append(dict(part=n,pos=X(v),yaw=round((v[4]-90+180)%360-180,1),lots=[x for x in a[4:14:2] if x>0],ent=k))
    return T
if not G12.get('treasure'): G12=dict(treasure=chests('m02_01_00_00'))
J={}; OT={}; need={}; far=[]
for key,w,dz in WORLD:
    with thing(w):
     E=P.tree(MR+'other/scripts/worlds/%s/_cmn/%s_legacy_instances.cgpr'%(w,w)); tr=lambda x:g['tr'](b''.join(c.b[c.o-8:c.end] for c in x.c)); TR=(GJ.get(key) or G12).get('treasure',[]); seen=set()
     for x in E:
         with thing(x.n+' '+E[x.p].n):
          if x.n!='generic_dead_body': continue
          t=tr(x); Rm=np.array(t[:9]).reshape(3,3); p0=np.array(t[9:]); raw=b''.join(c.b[c.o-8:c.end] for c in x.c); f=[z.decode().split('/')[-1] for z in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani)',raw)]
          b=next(z for z in f if z.endswith('.cmdl'))[:-5]; c=next(z for z in f if z.endswith('.cani'))[:-5]; n=E[x.p].n; M=pose(c); D={}; DR={}
          for j in x.ch:
              m=re.match(r'dmy\d+_(9[01])_',E[j].n)
              if m:
                  r=b''.join(k.b[k.o-8:k.end] for k in E[j].c); q=Rm@(np.array(tr(E[j])[9:])-p0); i=r.find(bytes.fromhex('fc2e388c')); bn=r[i+6:i+6+r[i+5]].decode('latin1'); k=SK['name'].index(bn) if bn in SK['name'] else 0; DR[m[1]]=(k,q); D[m[1]]=(bn,V(Rm.T@(M[k]@np.r_[q,1])[:3])*100)
          ax=[V(Rm[0]),V(Rm[2]),V(Rm[1])]; pos=V(p0)*100+[0,0,dz]; name='SM_%s_%s'%(short(b),c[4:]); need.setdefault(name,(b,c))
          cand=[t2 for t2 in TR if t2['part']==n and t2['ent'] not in seen]
          if cand: h=min(cand,key=lambda t2:np.linalg.norm(np.array(t2['pos'])-pos)); ent=h['ent']; d=float(np.linalg.norm(np.array(h['pos'])-pos)); seen.add(ent); far+=[(key,ent,round(d))] if d>30 else []; lots=h['lots']
          else: ent=E12.get(n,0) if key=='Boletaria12' else 0; lots=[]
          ent=max(ent or 0,0); dm=DR; q=dict(ent=ent,part=n,body=b,pose=c,mesh='/Game/Ds/corpse/'+name,pos=L3(pos),rot=rot(*ax),axis_x=L3(ax[0],5),axis_y=L3(ax[1],5),axis_z=L3(ax[2],5),glow_offset=L3(D['90'][1]+[0,0,HOVER]),dummy90_offset=L3(D['90'][1]),dummy90_bone=D['90'][0],use_offset=L3(D['91'][1]),lots=lots,rarity=[LOT.get(l) for l in lots],loot_level=max([LOT.get(l) or 0 for l in lots],default=None))
          if c=='a00_1001':
              ec='a00_1000end'; en='SM_%s_1000end'%short(b); pose(ec); need.setdefault(en,(b,ec)); pt=lambda k:V(Rm.T@(pose(ec)[dm[k][0]]@np.r_[dm[k][1],1])[:3])*100
              q['event']=dict(number=280+(ent==10241),box_object=1172+2*(ent==10241),hang_clip='a00_1001',fall_clip='a00_1000',fall_seconds=2.0,mesh_after='/Game/Ds/corpse/'+en,glow_offset_after=L3(pt('90')+[0,0,HOVER]),use_offset_after=L3(pt('91')),note='EnableObjTreasure(false) until the box is destroyed: no glow and no pick-up before. /Game/Ds/obj/o0500_daughter and o0500_wife are the skinned ones for the fall: show either those or this mesh')
          (J if ent else OT).setdefault(key,[]).append(q)
     for t2 in TR:
         if t2['ent'] not in seen and not any(q['ent']==t2['ent'] for q in J.get(key,[])) and (key!='Tutorial' or w=='m08_01_00_00'): J.setdefault(key,[]).append(dict(ent=t2['ent'],part=t2['part'],body=None,pose=None,mesh=None,pos=t2['pos'],rot=[0,t2.get('yaw',0),0],glow_offset=[0,0,HOVER],lots=t2['lots'],rarity=[LOT.get(l) for l in t2['lots']],note='no body in the original world file'))
for l in J.values(): l.sort(key=lambda q:q['ent'])
print({k:(len(v),len(OT.get(k,[]))) for k,v in J.items()},'meshes',len(need),'more than 30 cm from the old place',far,flush=True)
DIR={}
for b in sorted({v[0] for v in need.values()}):
    with thing(b):
     k='o0500_'+short(b); d=next((q for q in(R+'export_b12/game/obj/'+k+'/',R+'export_bol/obj/'+k+'/',SRC+k+'/') if os.path.exists(q+'materials.json')),None)
     if not d: O[k]=dict(m=DB+b,s=DB+'generic_dead_body',only=[]); g['run'](k); d=SRC+k+'/'
     DIR[b]=d
MS={}
for b in sorted(DIR):
    with thing(b):
     f=MR+'models/'+DB+b+'.cmdl'; gm,mt,_=S.model(f); gm=gm or no_shape(f); m=C.read(MR+'models/'+gm[2:].replace('/****/','/_cmn/')); m['subs']=[q for q in m['subs'] if not mt[q[0]].endswith('/default.cmat')]
     z=np.where(m['bw'].sum(1)==0)[0]; g0=np.where(m['bw'].sum(1)>0)[0]; m['bi']=m['bi'].copy(); m['bw']=m['bw'].copy()
     for i in z: j=g0[np.linalg.norm(m['pos'][g0]-m['pos'][i],axis=1).argmin()]; m['bi'][i]=m['bi'][j]; m['bw'][i]=m['bw'][j]
     MAT=json.load(open(DIR[b]+'materials.json')); MAT=MAT.get('materials',MAT); X.MATS.clear(); slot={k:EX.mname(v) for k,v in mt.items() if k in [q[0] for q in m['subs']]}; bad=[v for v in slot.values() if v not in MAT]; assert not bad,(b,bad,list(MAT))
     N,TA,sg=cmsh.frame(m['qut']); w=m['bw']/255.; w=w/w.sum(1,keepdims=True); p0=m['pos'].copy(); h=np.c_[p0,np.ones(len(p0))]
     for nm,(bb,c) in sorted(need.items()):
         if bb!=b: continue
         B=sum(POSE[c][m['bi'][:,k]]*w[:,k,None,None] for k in range(4)); v=np.einsum('nij,nj->ni',B,h)[:,:3]; un=lambda a:a/np.maximum(np.linalg.norm(a,axis=1,keepdims=True),1e-9)
         n2=un(np.einsum('nij,nj->ni',B[:,:3,:3],N)); t2=np.einsum('nij,nj->ni',B[:,:3,:3],TA); t2=un(t2-n2*(t2*n2).sum(1,keepdims=True)); q=dict(m); q['pos']=v.astype('f4'); o=cmsh.frame; bol_convert.cmsh.frame=lambda _:(n2.astype('f4'),t2.astype('f4'),sg)
         try: ms=bol_convert.glb(q,slot,OUT+nm+'.glb')
         finally: bol_convert.cmsh.frame=o
         used=np.unique(np.concatenate([m['idx'][a:a+k] for _,a,k,_ in m['subs']])); u=v[used]; MS[nm]=dict(body=b,pose=c,tex=DIR[b]+'tex/',materials={k:MAT[k]['use'] for k in ms},triangles=sum(q2[2] for q2 in m['subs'])//3,min_cm=L3(V(u.min(0))*100,1),max_cm=L3(V(u.max(0))*100,1))
         print(nm,MS[nm]['triangles'],MS[nm]['min_cm'],MS[nm]['max_cm'],'normals ok' if np.isfinite(n2).all() else 'NAN',flush=True)
miss=sorted({(k,u[q]) for k,u,d in((k,u,v['tex']) for v in MS.values() for k,u in v['materials'].items()) for q in('color','normal','roughness','alpha') if u.get(q) and not os.path.exists(d+u[q]+'.png')}); print('pictures missing',miss)
json.dump(MS,open(OUT+'meshes.json','w'),indent=1)
json.dump(dict(note='pos: Unreal cm. rot: [pitch,yaw,roll] as FRotator; axis_* = the same turn for make_rotation_from_axes. glow_offset, dummy90_offset, use_offset: cm in world axes, add to pos without turning. use_offset = original point where the player picks up.',**J,others=OT,),open(OUT+'corpses.json','w'),indent=1)
