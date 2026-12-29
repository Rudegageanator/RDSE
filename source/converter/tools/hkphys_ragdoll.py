import sys,os,json,math,re; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, hkphys_common as H
R='E:/DemonsSouls/data/other/'; ROOT='E:/DemonsSouls/source/nexus_ue/'; OUT=ROOT+'NexusUE/Content/Ds/Data/ragdoll.json'
def deg(a): return round(math.degrees(a),3)
def skel(t,ref):
    s=H.obj(t,ref); L=[H.qs(p) for p in s['referencePose']]; par=list(s['parentIndices'])
    return dict(name=s['name'],bones=[b['name'] for b in s['bones']],parent=par,W=[H.ortho(m) for m in H.world(L,par)])
def mapper(t,lowref):
    for i in H.find(t,'hkaSkeletonMapper'):
        m=t.item(i)[0]['mapping']
        if m['skeletonB'][1]==lowref[1]: return m
    return None
def limits(cd,name,A,B):
    a=cd['atoms']; out=dict(havok=name)
    if name=='hkpRagdollConstraintData':
        tw,co,pl=a['twistLimit'],a['coneLimit'],a['planesLimit']; out['friction_torque']=a['angFriction']['maxFrictionTorque'] if a['angFriction']['isEnabled'] else 0
        assert tw['twistAxis']==0 and tw['refAxis']==1 and co['twistAxisInA']==0 and co['refAxisInB']==0 and pl['twistAxisInA']==0 and pl['refAxisInB']==1,(tw,co,pl)
        cone=co['maxAngle'] if co['isEnabled'] else math.pi
        lo,hi=-cone,cone
        if pl['isEnabled']: lo,hi=max(lo,math.pi/2-pl['maxAngle']),min(hi,math.pi/2-pl['minAngle'])
        if hi<lo: lo=hi=(lo+hi)/2
        e=(lo+hi)/2; tc=(tw['minAngle']+tw['maxAngle'])/2 if tw['isEnabled'] else 0
        c,s=math.cos(e),math.sin(e); Rt=np.array([[c,-s,0],[s,c,0],[0,0,1]])
        c2,s2=math.cos(tc),math.sin(tc); Rw=np.array([[1,0,0],[0,c2,-s2],[0,s2,c2]])
        Bc=B.copy(); Bc[:3,:3]=B[:3,:3]@Rt@Rw
        out.update(kind='ragdoll',twist=[deg(tw['minAngle']),deg(tw['maxAngle'])] if tw['isEnabled'] else None,cone=deg(cone),
                   planes=[deg(pl['minAngle']),deg(pl['maxAngle'])] if pl['isEnabled'] else None,
                   twist_half=deg((tw['maxAngle']-tw['minAngle'])/2) if tw['isEnabled'] else 180.0,swing1_half=deg(cone),swing2_half=deg((hi-lo)/2),
                   twist_centre=deg(tc),swing2_centre=deg(e),tau=tw['angularLimitsTauFactor'],damp=tw['angularLimitsDampFactor'])
        return out,Bc
    if name=='hkpLimitedHingeConstraintData':
        al=a['angLimit']; assert al['limitAxis']==0 and al['cosineAxis']==1 and a['2dAng']['freeRotationAxis']==0,al
        out['friction_torque']=a['angFriction']['maxFrictionTorque'] if a['angFriction']['isEnabled'] else 0
        tc=(al['minAngle']+al['maxAngle'])/2 if al['isEnabled'] else 0; c2,s2=math.cos(tc),math.sin(tc); Rw=np.array([[1,0,0],[0,c2,-s2],[0,s2,c2]])
        Bc=B.copy(); Bc[:3,:3]=B[:3,:3]@Rw
        out.update(kind='hinge',twist=[deg(al['minAngle']),deg(al['maxAngle'])] if al['isEnabled'] else None,twist_half=deg((al['maxAngle']-al['minAngle'])/2) if al['isEnabled'] else 180.0,
                   swing1_half=0.0,swing2_half=0.0,twist_centre=deg(tc),tau=al['angularLimitsTauFactor'],damp=al['angularLimitsDampFactor'])
        return out,Bc
    return dict(havok=name,kind='unsupported'),B
def convert(f,rep):
    t=H.K.Tag(R+f); rd=H.find(t,'hknpRagdollData')[0]; d=t.item(rd)[0]
    low=skel(t,d['skeleton']); m=mapper(t,d['skeleton'])
    high=skel(t,m['skeletonA']) if m else None
    b2b=list(d['boneToBodyMap']); body_low={bd:i for i,bd in enumerate(b2b) if bd>=0}
    hb=high['bones'] if high else []
    def bone_of(bi):
        li=body_low.get(bi); how=None
        if m and li is not None:
            for s in m['simpleMappings']:
                if s['boneB']==li: return hb[s['boneA']],'simple',[]
            for c in m['chainMappings']:
                if c['startBoneB']==li or c['endBoneB']==li:
                    a0,a1=c['startBoneA'],c['endBoneA']; k=a1; mid=[]
                    while k>=0 and k!=a0: mid.append(hb[k]); k=high['parent'][k]
                    return (hb[a0],'chain_start',mid[::-1][:-1]) if c['startBoneB']==li else (hb[a1],'chain_end',[])
        n=d['bodyCinfos'][bi]['name']; g=re.sub(r'\d+$','',re.sub('(?i)^ragdoll_','',n)).lower()
        return (g if g in hb else None),'name',[]
    bodies=[]; Wb=[]
    for bi,b in enumerate(d['bodyCinfos']):
        Wbody=H.m4(H.qmat(np.asarray(b['orientation'],float)/np.linalg.norm(b['orientation'])),np.asarray(b['position'][:3],float)); Wb.append(Wbody)
        bone,how,mid=bone_of(bi); Wbone=high['W'][hb.index(bone)] if bone and high else np.eye(4)
        Bl=np.linalg.inv(Wbone)@Wbody
        prims=H.shape(t,b['shape']); mat=d['materials'][b['materialId']] if b['materialId']<len(d['materials']) else {}
        mp=d['motionProperties'][b['motionPropertiesId']] if b['motionPropertiesId']<len(d['motionProperties']) else {}
        anc=[]; 
        if bone and high:
            k=high['parent'][hb.index(bone)]
            while k>=0: anc.append(hb[k]); k=high['parent'][k]
        bodies.append(dict(name=b['name'],bone=bone,map=how,chain_middle=mid,ancestors=anc,mass=round(b['mass'],4),
            friction=round(mat.get('dynamicFriction',0.5),4),static_friction=round(mat.get('staticFriction',0.5),4),restitution=round(mat.get('restitution',0),4),
            friction_combine=mat.get('frictionCombinePolicy'),restitution_combine=mat.get('restitutionCombinePolicy'),
            lin_damp=mp.get('linearDamping',0),ang_damp=mp.get('angularDamping',0),gravity=mp.get('gravityFactor',1),
            max_lin_speed_cm=round(100*mp.get('maxLinearSpeed',200),1),max_ang_speed=mp.get('maxAngularSpeed',100),motion_type=b['motionType'],
            bone_cs=H.ue_point(Wbone[:3,3]) if bone and high else None,body_frame=H.ue_frame(Bl),shapes=[H.ue_shape(p,Bl) for p in prims]))
        if not bone: rep.append('  %s: body %s has no animation bone'%(f,b['name']))
        for p in prims:
            if p['t']=='unsupported': rep.append('  %s: body %s shape %s not converted'%(f,b['name'],p['havok']))
    joints=[]
    for c in d['constraintCinfos']:
        ia,ib=c['bodyA']['serialAndIndex']&0xffffff,c['bodyB']['serialAndIndex']&0xffffff
        cd=H.obj(t,c['constraintData']); nm=t.name(c['constraintData'][1]); tr=cd['atoms']['transforms']
        A,B=H.hk_transform(tr['transformA']),H.hk_transform(tr['transformB'])
        lim,Bc=limits(cd,nm,A,B)
        ca,cb=bodies[ia],bodies[ib]
        def tobone(bi,F):
            bn=bodies[bi]['bone']; Wbone=high['W'][hb.index(bn)] if bn and high else np.eye(4); return H.ue_frame(np.linalg.inv(Wbone)@Wb[bi]@F)
        ok=cb['bone'] in ca['ancestors'] if ca['bone'] and cb['bone'] else None
        if ok is False: rep.append('  %s: joint %s parent body %s is on a side branch of %s (fine: Unreal joins any two bodies)'%(f,c['name'],cb['name'],ca['name']))
        joints.append(dict(name=c['name'],child=ca['name'],parent=cb['name'],child_bone=ca['bone'],parent_bone=cb['bone'],child_frame=tobone(ia,A),parent_frame=tobone(ib,Bc),parent_raw=tobone(ib,B),**lim))
    return dict(file=f,skeleton=dict(ragdoll=low['name'],anim=high['name'] if high else None,anim_bones=len(hb)),bodies=bodies,joints=joints)
def owner(f):
    p=f.split('/'); return p[1][:5] if p[0]=='characters' else p[-3] if p[-2]=='_ps5' else p[-2]
if __name__=='__main__':
    scan=json.load(open(ROOT+'out/hkphys/scan.json')); rep=[]; J=dict(rule=''.strip(),characters={},props={})
    for x in scan:
        if x['kind']!='ragdoll': continue
        f=x['file']; o=owner(f); key=os.path.basename(f)[:-5]
        try: v=convert(f,rep)
        except Exception as e: rep.append('FAIL %s %r'%(f,e)); continue
        grp=J['characters'] if f.startswith('characters') else J['props']
        g=grp.setdefault('knight' if o=='c0000' else o,dict(default=None,files={}))
        g['files'][key]=v
        if g['default'] is None or key.endswith('_ragdoll') and not re.search(r'sheath',key): g['default']=key
        rep.append('%-60s bodies %2d joints %2d mapped %d/%d shapes %s'%(f,len(v['bodies']),len(v['joints']),sum(1 for b in v['bodies'] if b['bone']),len(v['bodies']),
            ','.join(sorted(set(s['t'] for b in v['bodies'] for s in b['shapes'])))))
    os.makedirs(ROOT+'out/hkphys',exist_ok=True)
    json.dump(J,open(OUT,'w'),separators=(',',':')); open(ROOT+'out/hkphys/ragdoll_report.txt','w').write('\n'.join(rep)+'\n')
    print('\n'.join(rep[-12:])); print('written',OUT,os.path.getsize(OUT)>>10,'KB; characters',len(J['characters']),'props',len(J['props']))
