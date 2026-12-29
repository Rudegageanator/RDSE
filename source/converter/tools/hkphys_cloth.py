import sys,os,json,math,itertools; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, hkphys_common as H
R='E:/DemonsSouls/data/other/'; ROOT='E:/DemonsSouls/source/nexus_ue/'; OUT=ROOT+'NexusUE/Content/Ds/Data/cloth.json'
FREE=1000.0
def strip(n): return n.split(':')[-1]
def mean(x): return round(float(np.mean(x)),4) if len(x) else None
def tetra_points(eq):
    pts=[]
    for e in eq:
        a=np.asarray(e,float).reshape(4,4); N=a[:3].T; d=a[3]
        for i,j,k in itertools.combinations(range(4),3):
            M=N[[i,j,k]]
            if abs(np.linalg.det(M))<1e-9: continue
            pts.append(np.linalg.solve(M,-d[[i,j,k]]))
    if not pts: return np.zeros((0,3))
    p=np.unique(np.round(np.array(pts),4),axis=0); return p
def cshape(t,ref,off):
    n=t.name(ref[1]); s=H.obj(t,ref); tp=lambda x:H.ue_point((off@np.r_[np.asarray(x[:3],float),1])[:3])
    if n=='hclCapsuleShape': return dict(t='capsule',a=tp(s['start']),b=tp(s['end']),r=round(100*s['radius'],3))
    if n=='hclTaperedCapsuleShape': return dict(t='tapered',a=tp(s['small']),b=tp(s['big']),ra=round(100*s['smallRadius'],3),rb=round(100*s['bigRadius'],3))
    if n=='hclSphereShape': p=s['sphere']['pos']; return dict(t='sphere',c=tp(p),r=round(100*p[3],3))
    if n=='hclConvexGeometryShape':
        v=tetra_points(s['tetrahedraEquations']); lo,hi=np.asarray(s['objAabb']['min'][:3]),np.asarray(s['objAabb']['max'][:3])
        v=v[np.all((v>=lo-0.02)&(v<=hi+0.02),1)]
        W=H.hk_transform(s['worldFromLocal']) if 'worldFromLocal' in s else np.eye(4)
        return dict(t='convex',v=[tp((W@np.r_[x,1])[:3]) for x in v])
    return dict(t='unsupported',havok=n)
def sets(t,refs,npart):
    out=dict(standard=[],stretch=[],compressible=[],bend=[],bendlink=[],volume=0,boneplanes=0,transition=0,other=[])
    maxd=[None]*npart; nmin=[None]*npart; nmax=[None]*npart; tether=[]
    for ref in refs:
        n=t.name(ref[1]); s=H.obj(t,ref)
        B=s.get('batches',[]); S=s.get('singles',[])
        if n=='hclStandardLinkConstraintSetMx':
            out['standard']+=[x for b in B for x in b['stiffnessesA']]+[x['stiffnessA'] for x in S]
        elif n=='hclStretchLinkConstraintSetMx':
            out['stretch']+=[x for b in B for x in b['stiffnesses']]+[x['stiffness'] for x in S]
            for b in B: tether+=[(a,c,l) for a,c,l in zip(b['particlesA'],b['particlesB'],b['restLengths'])]
            tether+=[(x['particleA'],x['particleB'],x['restLength']) for x in S]
        elif n=='hclCompressibleLinkConstraintSetMx':
            out['compressible']+=[x for b in B for x in b['stiffnessesA']]+[x['stiffnessA'] for x in S]
        elif n=='hclBendStiffnessConstraintSetMx':
            out['bend']+=[x for b in B for x in b['bendStiffnesses']]+[x['bendStiffness'] for x in S]
        elif n=='hclBendLinkConstraintSetMx':
            out['bendlink']+=[x for b in B for x in b['bendStiffnesses']]+[x['bendStiffness'] for x in S]
        elif n=='hclLocalRangeConstraintSet':
            for c in s['localConstraints']:
                i=c['particleIndex']; maxd[i]=c['maximumDistance']; nmin[i]=c['minNormalDistance']; nmax[i]=c['maxNormalDistance']
            out['local_range_stiffness']=s['stiffness']; out['local_range_normal']=bool(s['applyNormalComponent'])
        elif n=='hclVolumeConstraintMx': out['volume']+=1
        elif n=='hclBonePlanesConstraintSet': out['boneplanes']+=len(s['bonePlanes'])
        elif n=='hclTransitionConstraintSet': out['transition']+=len(s['perParticleData'])
        else: out['other'].append(n)
    return out,maxd,nmin,nmax,tether
def convert(f,rep):
    t=H.K.Tag(R+f); out=[]
    sk=t.item(H.find(t,'hkaSkeleton')[0])[0] if H.find(t,'hkaSkeleton') else None
    bones=[strip(b['name']) for b in sk['bones']] if sk else []
    Wb=H.world([H.qs(p) for p in sk['referencePose']],list(sk['parentIndices'])) if sk else []
    ops=[t.name(i) for i in range(1,len(t.I)) if t.name(i).endswith('Operator') and t.I[i][1]&0x10]
    bix=lambda p:p['boneIndex'] if 'boneIndex' in p else p['boneOffset']//64
    bone_deform={bones[bix(p)] for i in H.find(t,'hclSimpleMeshBoneDeformOperator') for p in t.item(i)[0]['triangleBonePairs'] if bix(p)<len(bones)}
    for i in H.find(t,'hclMeshBoneDeformOperator'):
        v=t.item(i)[0]; st=list(v['triangleBoneStartForBone'])+[len(v['triangleBonePairs'])]
        bone_deform|={bones[k] for k in range(min(len(st)-1,len(bones))) if st[k+1]>st[k]}
    bone_deform=sorted(bone_deform)
    cd=[t.item(i)[0]['name'] for i in H.find(t,'hclClothData')]
    for si in H.find(t,'hclSimClothData'):
        s=t.item(si)[0]; pd=s['particleDatas']; n=len(pd)
        pose=np.array(H.obj(t,s['simClothPoses'][0])['positions'],float)[:,:3]
        cs,maxd,nmin,nmax,teth=sets(t,s['staticConstraintSets'],n)
        fixed=sorted(set(s['fixedParticles']))
        mass=[p['mass'] for p in pd]; rad=[p['radius'] for p in pd]; fr=[p['friction'] for p in pd]
        tm=s['collidableTransformMap']; col=[]
        for k,cref in enumerate(s['perInstanceCollidables']):
            c=H.obj(t,cref); bi=tm['transformIndices'][k] if k<len(tm['transformIndices']) else -1
            off=H.hk_transform(tm['offsets'][k]) if k<len(tm['offsets']) else np.eye(4)
            sh=cshape(t,c['shape'],off); 
            if sh['t']=='unsupported': rep.append('  %s: collidable %s shape %s not converted'%(f,c['name'],sh['havok']))
            col.append(dict(name=c['name'],bone=bones[bi] if 0<=bi<len(bones) else None,enabled=bool(c['enabled']),shape=sh))
        masks=list(s['staticCollisionMasks'])
        cfg=H.obj(t,next(o for o in (('ref',i) for i in H.find(t,'hclSimulateOperator')) ))['simulateOpConfigs'][0] if H.find(t,'hclSimulateOperator') else {}
        g=np.asarray(s['simulationInfo']['gravity'][:3],float)
        md=[0.0 if i in fixed else (round(100*maxd[i],3) if maxd[i] is not None else None) for i in range(n)]
        bs=[(round(100*a,3) if a is not None and a<1e30 else None, round(100*b,3) if b is not None and b<1e30 else None) for a,b in zip(nmin,nmax)]
        uni=lambda L:round(L[0],5) if len(set(L))==1 else [round(x,5) for x in L]
        e=dict(cloth=cd,sim=s['name'],particles=n,pos=[H.ue_point(p) for p in pose],tris=list(s['triangleIndices']),fixed=fixed,
            mass=uni(mass),radius_cm=uni([100*x for x in rad]),friction=uni(fr),max_dist_cm=md,
            normal_limits_cm=bs if any(a is not None or b is not None for a,b in bs) else None,
            tethers=[[a,b,round(100*l,3)] for a,b,l in teth],
            links={k:(dict(count=len(v),mean=mean(v),min=round(min(v),4),max=round(max(v),4)) if isinstance(v,list) and v and isinstance(v[0],(int,float)) else v) for k,v in cs.items() if v not in([],0)},
            gravity=H.ue_dir(g),gravity_mps2=round(float(np.linalg.norm(g)),4),damping_per_s=s['simulationInfo']['globalDampingPerSecond'],
            substeps=cfg.get('subSteps'),iterations=cfg.get('numberOfSolveIterations'),constraint_order=cfg.get('constraintExecution'),
            collidables=col,collision_masks=masks if any(masks) else None,operators=ops,moves_bones=bone_deform,
            transfer_motion=bool(s['transferMotionEnabled']),
            ue=dict(mass_mode='UniformMass',uniform_mass_kg=mean([x for x in mass if x>0]),collision_thickness_cm=round(100*float(np.mean(rad)),3),friction=mean(fr),
                    edge_stiffness=mean(cs['standard']+cs['compressible']) ,bend_stiffness=min(1.0,mean([abs(x) for x in cs['bend']+cs['bendlink']]) or 0),bend_raw_mean=mean(cs['bend']+cs['bendlink']),
                    tether_stiffness=mean(cs['stretch']),tether_scale=1.0,damping=s['simulationInfo']['globalDampingPerSecond'],
                    gravity_scale=round(float(np.linalg.norm(g))/9.81,4),free_max_dist_cm=FREE,iterations=cfg.get('numberOfSolveIterations'),substeps=cfg.get('subSteps'),
                    kind='bones' if bone_deform else 'mesh'))
        out.append(e)
        rep.append('%-75s %-40s particles %4d pinned %4d reach %4d tethers %4d coll %d %s'%(f,s['name'][:40],n,len(fixed),sum(1 for x in maxd if x is not None),len(teth),len(col),'BONES '+','.join(bone_deform[:6]) if bone_deform else ''))
    return out
def owner(f):
    p=f.split('/')
    if p[0]=='characters': return 'characters',p[1][:5]
    if p[0]=='parts': return 'parts','/'.join(p[1:-2])
    return p[0],'/'.join(p[1:-2])
if __name__=='__main__':
    scan=json.load(open(ROOT+'out/hkphys/scan.json')); rep=[]; J=dict(rule=''.strip(),characters={},parts={},props={},test={})
    for x in scan:
        if x['kind']!='cloth': continue
        f=x['file']; grp,o=owner(f)
        try: v=convert(f,rep)
        except Exception as e:
            import traceback; rep.append('FAIL %s %r %s'%(f,e,traceback.format_exc().splitlines()[-3])); continue
        J.setdefault(grp,{}).setdefault(o,{})[os.path.basename(f)[:-5]]=dict(file=f,pieces=v)
    json.dump(J,open(OUT,'w'),separators=(',',':')); open(ROOT+'out/hkphys/cloth_report.txt','w').write('\n'.join(rep)+'\n')
    print('\n'.join(r for r in rep if r.startswith(('FAIL','  ')))[:3000]); print('written',OUT,os.path.getsize(OUT)>>10,'KB;',{k:len(v) for k,v in J.items() if isinstance(v,dict)})
