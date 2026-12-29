import sys,os,json,math,struct,base64; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, hkphys_common as H
R='E:/DemonsSouls/data/other/'; ROOT='E:/DemonsSouls/source/nexus_ue/'; OUT=ROOT+'NexusUE/Content/Ds/Data/cloth_sim.json'
P=H.P
def strip(n): return n.split(':')[-1]
def asf(u): return struct.unpack('<f',struct.pack('<I',u&0xffffffff))[0]
def packed(v):
    e=asf((v[3]&0xffff)<<16); return np.array([float(x*65536)*e for x in v[:3]])
def r(x,n=4): return [round(float(v),n) for v in x]
def uep(x): return r(100*(P@np.asarray(x[:3],float)),4)
def ued(x): return r(P@np.asarray(x[:3],float),6)
def frame_ue(M):
    Rm=P@M[:3,:3]@P; t=100*(P@M[:3,3]); return [r(Rm[:,0],6),r(Rm[:,1],6),r(Rm[:,2],6),r(t,4)]

BLEND_NAMES=['oneBlendEntries','twoBlendEntries','threeBlendEntries','fourBlendEntries','fiveBlendEntries','sixBlendEntries','sevenBlendEntries','eightBlendEntries']
def control_map(d,rep,f):
    from collections import Counter
    cb=Counter(d['controlBytes']); have={n+1:len(d[k]) for n,k in enumerate(BLEND_NAMES) if k in d and len(d[k])}
    m={c:(4-c if 0<=c<=3 and max(have,default=1)<=4 else None) for c in cb}
    ok=all(m[c] is not None and have.get(m[c],0)==cb[c] for c in cb)
    if not ok:
        m={}
        for c in cb:
            cands=[n for n,k in have.items() if k==cb[c]]
            m[c]=cands[0] if len(cands)==1 else None
        ok=all(v is not None for v in m.values()) and len(set(m.values()))==len(m)
    if not ok: rep.append('  %s: control bytes %s do not match blend lists %s'%(f,dict(cb),have))
    return m if ok else None
def skin(t,op,kind,Wb,rep,f):
    out={}; sub=list(op['transformSubset']) or list(range(4096))
    if kind=='bone':
        d=op['boneSpaceDeformer']; pn=op.get('localPNs') or op.get('localPNTs') or []; unp=op.get('localUnpackedPNs') or op.get('localUnpackedPNTs') or []
    else:
        d=op['objectSpaceDeformer']; pn=op.get('localPNs') or op.get('localPNTs') or []; unp=op.get('localUnpackedPNs') or op.get('localUnpackedPNTs') or []
        BfS=[H.hk_transform(x) for x in op['boneFromSkinMeshTransforms']]
    if unp and not pn: rep.append('  %s: unpacked local PNs not handled'%f); return None
    cm=control_map(d,rep,f)
    if cm is None: return None
    used={k:0 for k in BLEND_NAMES}
    for bi,c in enumerate(d['controlBytes']):
        nb=cm[c]; key=BLEND_NAMES[nb-1]; e=d[key][used[key]]; used[key]+=1
        blk=pn[bi]; V=e['vertexIndices']; Bix=e.get('boneIndices',[0]*len(V))
        for j,v in enumerate(V):
            infl=[]
            for k in range(nb):
                b=Bix[j*nb+k] if nb>1 else Bix[j]; ti=sub[b]
                if kind=='bone':
                    q=j*nb+k; lp=blk['localPosition'][q]; lp=np.asarray(lp['values'] if isinstance(lp,dict) else lp,float)
                    if isinstance(blk['localPosition'][q],dict): lp=np.r_[packed(blk['localPosition'][q]['values']),1.0]
                    ln=blk['localNormal'][q]; ln=packed(ln['values']) if isinstance(ln,dict) else np.asarray(ln[:3],float)
                    infl.append((ti,lp[:4],ln))
                else:
                    w=(e['boneWeights'][j*nb+k]/255.0) if nb>1 else 1.0
                    ps=blk['localPosition'][j]; ps=packed(ps['values']) if isinstance(ps,dict) else np.asarray(ps[:3],float)
                    ns=blk['localNormal'][j]; ns=packed(ns['values']) if isinstance(ns,dict) else np.asarray(ns[:3],float)
                    M=BfS[b]; lp=(M@np.r_[ps,1.0])[:3]*w; ln=(M[:3,:3]@ns)*w
                    infl.append((ti,np.r_[lp,w],ln))
            out[v]=infl
    return out
def skinned(infl,Wb):
    p=np.zeros(3); n=np.zeros(3)
    for ti,l4,ln in infl:
        M=Wb[ti]; p+=M[:3,:3]@l4[:3]+M[:3,3]*l4[3]; n+=M[:3,:3]@ln
    return p,n

def tri_frames(a,b,c):
    cen=(a+b+c)/3; C={}
    for nm,(x,y,o) in {'ca,cb,x@c':(a-cen,b-cen,cen),'ab,ac,x@a':(b-a,c-a,a),'ab,ac,x@c':(b-a,c-a,cen)}.items():
        M=np.eye(4); M[:3,0]=x; M[:3,1]=y; M[:3,2]=np.cross(x,y); M[:3,3]=o; C[nm]=M
    return C
def fit_frame(pairs,X,Wb):
    best=None
    for nm in tri_frames(np.zeros(3),np.eye(3)[0],np.eye(3)[1]):
        err=0
        for ti,tri,L in pairs:
            F=tri_frames(*[X[i] for i in tri])[nm]; G=F@L; err=max(err,np.abs(G[:3,3]-Wb[ti][:3,3]).max()*100,np.abs(G[:3,:3]-Wb[ti][:3,:3]).max())
        if best is None or err<best[1]: best=(nm,err)
    return best
def local_ue(L):
    D=np.diag([0.01,0.01,-0.0001]); A=L[:3,:3]; l=L[:3,3]
    return D@A@P, 100*(D@l)

def bend_rows(c):
    L=[]
    for b in c['batches']:
        for i in range(4): L.append([b['particles'+k][i] for k in 'ABCD']+[b['weights'+k][i] for k in 'ABCD']+[b['invMasses'+k][i] for k in 'ABCD']+[b['bendStiffnesses'][i],b['restCurvatures'][i]])
    for x in c['singles']: L.append([x['particle'+k] for k in 'ABCD']+[x['weight'+k] for k in 'ABCD']+[x['invMass'+k] for k in 'ABCD']+[x['bendStiffness'],x['restCurvature']])
    return [x[:4]+[round(w,6) for w in x[4:8]]+[round(w*m*x[12],7) for w,m in zip(x[4:8],x[8:12])]+[float('%.7g'%(-x[13]/100))] for x in L if any(x[8:12])]
def volume_rows(c):
    F=[[p,round(w,7)]+uep(v) for b in c['frameBatchDatas'] for p,w,v in zip(b['particleIndex'],b['weight'],b['frameVector']) if w]
    A=[[p,round(k,7)]+uep(v) for b in c['applyBatchDatas'] for p,k,v in zip(b['particleIndex'],b['stiffness'],b['frameVector']) if k]
    return F,A
def blink_rows(c):
    L=[]
    for b in c['batches']:
        for i in range(4): L.append([b['particlesA'][i],b['particlesB'][i],b['bendMinLengths'][i],b['stretchMaxLengths'][i],b['bendStiffnesses'][i],b['stretchStiffnesses'][i],b['invMassesA'][i],b['invMassesB'][i]])
    for x in c['singles']: L.append([x['particleA'],x['particleB'],x['bendMinLength'],x['stretchMaxLength'],x['bendStiffness'],x['stretchStiffness'],x['invMassA'],x['invMassB']])
    return [x[:2]+[round(100*x[2],4),round(100*x[3],4)]+[round(v,6) for v in x[4:]] for x in L]

def shape(t,ref,off,rep,f,name):
    n=t.name(ref[1]); s=H.obj(t,ref); tp=lambda x:uep((off@np.r_[np.asarray(x[:3],float),1])[:3])
    if n=='hclCapsuleShape': return dict(t='capsule',a=tp(s['start']),b=tp(s['end']),ra=round(100*s['radius'],4),rb=round(100*s['radius'],4))
    if n=='hclTaperedCapsuleShape': return dict(t='capsule',a=tp(s['small']),b=tp(s['big']),ra=round(100*s['smallRadius'],4),rb=round(100*s['bigRadius'],4))
    if n=='hclSphereShape': p=s['sphere']['pos']; return dict(t='sphere',c=tp(p),r=round(100*p[3],4))
    if n=='hclConvexGeometryShape':
        W=H.hk_transform(s['worldFromLocal']); M=off@W; tets=[]; cen=np.array(s['geomCentroid'][:3],float); box=[np.array(s['objAabb'][k][:3],float) for k in ('min','max')]
        for e in np.asarray(s['tetrahedraEquations'],float).reshape(-1,4,4):
            N=e[:3].T; d=e[3]; assert np.abs(N[1:]@cen+d[1:]).max()<1e-4 and N[0]@cen+d[0]<1e-4,(f,name)
            pl=[]
            for k in range(4):
                nk=M[:3,:3]@N[k]; dk=d[k]-nk@M[:3,3]; pl.append(r(list(P@nk)+[100*dk],5))
            tets.append(pl)
        return dict(t='convex',tets=tets,c=tp((W@np.r_[cen,1])[:3]),r=round(100*float(np.linalg.norm(np.maximum(box[1]-cen,cen-box[0]))),4))
    if n=='hclConvexHeightFieldShape':
        h=bytes(bytearray(int(x)&255 for x in s['heights'])); rim=s['resIncBorder']; w=float(s['localToMapScale'][3])
        assert rim==s['res']+2 and len(h)==6*rim*rim and list(s['faces'])==[i*rim*rim for i in range(6)],(f,name)
        L=H.hk_transform(s['localToMapTransform'])@np.linalg.inv(off); A=L[:3,:3]@P*0.01; o=L[:3,3]
        assert np.abs(A@A.T*1e4-np.eye(3)).max()<5e-3,(f,name,A@A.T*1e4)
        return dict(t='field',res=s['res'],w=round(w,6),c=r(-(A.T*1e4)@o,4),r=round(100*255/w,4),m=[[round(float(v),9) for v in A[i]]+[round(float(o[i]),7)] for i in range(3)],h=base64.b64encode(h).decode('ascii'))
    rep.append('  %s: collidable %s shape %s not converted (ASSUMED: left out)'%(f,name,n)); return None

def convert(f,rep,mesh=False,ext_ref=None):
    t=H.K.Tag(R+f); out=[]
    sk=t.item(H.find(t,'hkaSkeleton')[0])[0]; bones=[strip(b['name']) for b in sk['bones']]; par=list(sk['parentIndices'])
    Wb=[H.ortho(m) for m in H.world([H.qs(p) for p in sk['referencePose']],par)]
    for cdi in H.find(t,'hclClothData'):
        cd=t.item(cdi)[0]; ops=[H.obj(t,o) for o in cd['operators']]; opn=[t.name(o[1]) for o in cd['operators']]
        bufs=[H.obj(t,b) for b in cd['bufferDefinitions']]
        for si_ref in cd['simClothDatas']:
            s=H.obj(t,si_ref); si=cd['simClothDatas'].index(si_ref); n=len(s['particleDatas'])
            mv=[o for o,nm in zip(ops,opn) if nm=='hclMoveParticlesOperator' and o['simClothIndex']==si]
            if not mv: rep.append('  %s: no move-particles operator for sim %d'%(f,si)); continue
            mv=mv[0]; refbuf=mv['refBufferIdx']; simbuf=[u['bufferIndex'] for u in mv['usedBuffers'] if u['bufferIndex']!=refbuf]
            simbuf=simbuf[0] if simbuf else None
            pairs=[(o,nm) for o,nm in zip(ops,opn) if nm in ('hclSimpleMeshBoneDeformOperator','hclMeshBoneDeformOperator') and o['inputBufferIdx']==simbuf]
            if mesh and pairs: continue
            if not pairs and not mesh: continue
            SKB={}
            def skin_of(buf):
                if buf in SKB: return SKB[buf]
                sko=[(o,'bone' if nm.startswith('hclBoneSpace') else 'object') for o,nm in zip(ops,opn) if nm in ('hclBoneSpaceSkinPNOperator','hclObjectSpaceSkinPNOperator','hclBoneSpaceSkinPNTOperator','hclObjectSpaceSkinPNTOperator') and o['outputBufferIndex']==buf]
                if not sko and ext_ref and buf in ext_ref: SKB[buf]=ext_ref[buf]; return SKB[buf]
                if not sko: rep.append('  %s: no PN skin operator writing buffer %d (ops %s)'%(f,buf,opn)); SKB[buf]=None; return None
                X={}
                for o,k in sko:
                    x=skin(t,o,k,Wb,rep,f)
                    if x is None: SKB[buf]=None; return None
                    X.update(x)
                SKB[buf]=X; return X
            SK=skin_of(refbuf)
            if SK is None: continue
            pose=np.array(H.obj(t,s['simClothPoses'][0])['positions'],float)[:,:3]
            fixed=sorted(set(s['fixedParticles']))
            move=[(p['vertexIndex'],p['particleIndex']) for p in mv['vertexParticlePairs']]
            REF=[]; REFI={}
            def refv(buf,v):
                k=(buf,v)
                if k not in REFI:
                    X=skin_of(buf)
                    if X is None or v not in X: return None
                    REFI[k]=len(REF); REF.append(X[v])
                return REFI[k]
            serr=max([np.linalg.norm(skinned(SK[v],Wb)[0]-pose[pi])*100 for v,pi in move if v in SK and not isinstance(SK[v],tuple)] or [0])
            miss=[v for v,pi in move if v not in SK]
            cons={}; lr=None
            for ref in s['staticConstraintSets']:
                nm=t.name(ref[1]); c=H.obj(t,ref); cid=c['constraintId']['value']; B=c.get('batches',[]); S=c.get('singles',[])
                if nm=='hclStandardLinkConstraintSetMx':
                    L=[[a,b,round(100*l,4),round(sa,5),round(sb,5)] for bt in B for a,b,l,sa,sb in zip(bt['particlesA'],bt['particlesB'],bt['restLengths'],bt['stiffnessesA'],bt['stiffnessesB'])]
                    L+=[[x['particleA'],x['particleB'],round(100*x['restLength'],4),round(x['stiffnessA'],5),round(x['stiffnessB'],5)] for x in S]
                    cons[cid]=dict(t='link',l=L)
                elif nm=='hclCompressibleLinkConstraintSetMx':
                    L=[[a,b,round(100*l,4),round(100*cl,4),round(sa,5),round(sb,5)] for bt in B for a,b,l,cl,sa,sb in zip(bt['particlesA'],bt['particlesB'],bt['restLengths'],bt['compressionLengths'],bt['stiffnessesA'],bt['stiffnessesB'])]
                    L+=[[x['particleA'],x['particleB'],round(100*x['restLength'],4),round(100*x['compressionLength'],4),round(x['stiffnessA'],5),round(x['stiffnessB'],5)] for x in S]
                    cons[cid]=dict(t='clink',l=L)
                elif nm=='hclStretchLinkConstraintSetMx':
                    L=[[a,b,round(100*l,4),round(st,5)] for bt in B for a,b,l,st in zip(bt['particlesA'],bt['particlesB'],bt['restLengths'],bt['stiffnesses'])]
                    L+=[[x['particleA'],x['particleB'],round(100*x['restLength'],4),round(x['stiffness'],5)] for x in S]
                    cons[cid]=dict(t='stretch',l=L)
                elif nm=='hclLocalRangeConstraintSet':
                    big=lambda v:None if abs(v)>1e30 else round(100*v,4)
                    L=[[x['particleIndex'],refv(c['referenceMeshBufferIdx'],x['referenceVertex']),round(100*x['maximumDistance'],4),big(x['minNormalDistance']),big(x['maxNormalDistance'])] for x in c['localConstraints']]
                    cons[cid]=dict(t='range',l=L,stiff=c['stiffness'],shape=c['shapeType'],normal=bool(c['applyNormalComponent']))
                    if c['localStiffnessConstraints']: rep.append('  %s: local range per-particle stiffness present (ASSUMED: set stiffness used)'%f)
                elif nm=='hclBonePlanesConstraintSet':
                    L=[[x['particleIndex'],bones[x['transformIndex']] if x['transformIndex']<len(bones) else None]+ued(x['planeEquationBone'][:3])+[round(100*x['planeEquationBone'][3],4),round(x['stiffness'],5)] for x in c['bonePlanes']]
                    bad=0
                    for x in c['bonePlanes']:
                        ti=x['transformIndex']; pl=np.asarray(x['planeEquationBone'],float)
                        if ti<len(Wb): q=np.linalg.inv(Wb[ti])@np.r_[pose[x['particleIndex']],1]; bad+=(pl[:3]@q[:3]+pl[3])< -1e-3
                    cons[cid]=dict(t='planes',l=L); rep.append('  %s: bone planes %d, at rest on the negative side %d'%(f,len(L),bad))
                elif nm=='hclBendStiffnessConstraintSetMx':
                    cons[cid]=dict(t='bend',l=bend_rows(c),h2=float('%.7g'%(c['maxRestPoseHeightSq']*1e4)),clamp=bool(c['clampBendStiffness']),rest=bool(c['useRestPoseConfig']))
                elif nm=='hclVolumeConstraintMx':
                    F,A=volume_rows(c); cons[cid]=dict(t='volume',f=F,l=A)
                    ws=sum(x[1] for x in F); fc=sum(x[1]*np.array(x[2:]) for x in F); q=[100*(P@pose[x[0]]) for x in F]; qc=sum(x[1]*y for x,y in zip(F,q))
                    d0=[np.linalg.norm(x[2:]) for x in F]; d1=[np.linalg.norm(y-qc) for y in q]
                    if abs(ws-1)>1e-3 or np.linalg.norm(fc)>0.05 or max(abs(a-b) for a,b in zip(d0,d1))>0.1: rep.append('  %s: volume set: weights %.4f, centre %.3f cm off, frame vectors %.3f cm off the rest pose'%(f,ws,np.linalg.norm(fc),max(abs(a-b) for a,b in zip(d0,d1))))
                elif nm=='hclBendLinkConstraintSetMx': cons[cid]=dict(t='blink',l=blink_rows(c))
                else:
                    cons[cid]=dict(t='skip',havok=nm)
            for c in cons.values():
                if c['t']=='range': miss+=[x[0] for x in c['l'] if x[1] is None]
            mvr=[[refv(refbuf,v),pi] for v,pi in move]
            miss+=[pi for rv,pi in mvr if rv is None]
            if miss: rep.append('  %s: %d reference vertices without skinning'%(f,len(set(miss)))); continue
            tm=s['collidableTransformMap']; col=[]
            for k,cref in enumerate(s['perInstanceCollidables']):
                cc=H.obj(t,cref); bi=tm['transformIndices'][k] if k<len(tm['transformIndices']) else -1
                off=H.hk_transform(tm['offsets'][k]) if k<len(tm['offsets']) else np.eye(4)
                sh=shape(t,cc['shape'],off,rep,f,cc['name']) if cc['enabled'] else None
                col.append(dict(bone=bones[bi] if 0<=bi<len(bones) else None,s=sh))
            dp=[]; dpr=[]
            tris=list(s['triangleIndices'])
            WT=[]
            for o,on in pairs:
                if on=='hclMeshBoneDeformOperator':
                    st=o['triangleBoneStartForBone']
                    for ti in range(len(st)-1):
                        for x in o['triangleBonePairs'][st[ti]:st[ti+1]]:
                            tri=tris[3*x['triangleIndex']:3*x['triangleIndex']+3]; L=H.hk_transform(x['localBoneTransform']); dpr.append((ti,tri,L)); dp.append((ti,tri,L)); WT.append(x['weight'])
                    continue
                for pr_,Lm in zip(o['triangleBonePairs'],o['localBoneTransforms']):
                    ti=pr_['boneOffset']//64; to=pr_['triangleOffset']
                    if pr_['boneOffset']%64 or to%6: rep.append('  %s: odd offsets %s'%(f,pr_)); continue
                    tri=tris[to//2:to//2+3]; L=H.hk_transform(Lm); dpr.append((ti,tri,L)); dp.append((ti,tri,L)); WT.append(None)
            fr=fit_frame(dpr,pose,Wb) if dpr else (None,0); nm=fr[0]
            if nm!='ca,cb,x@c' and not mesh: rep.append('  %s: deform frame fits %s better (%.4f) - written with ca,cb,x@c anyway'%(f,nm,fr[1]))
            D=[]
            for (ti,tri,L),wt in zip(dp,WT):
                A,l=local_ue(L); D.append(dict(bone=bones[ti],tri=tri,A=[r(A[i],8) for i in range(3)],l=r(l,6)))
                if wt is not None: D[-1]['w']=round(wt,6)
            ue_err=0
            for ti,tri,L in dp:
                A,l=local_ue(L); q=[100*(P@pose[i]) for i in tri]; cen=sum(q)/3; u=q[0]-cen; v=q[1]-cen; F=np.c_[u,v,np.cross(u,v)]
                Rb=F@A; ob=F@l+cen; Wu=P@Wb[ti][:3,:3]@P; tu=100*(P@Wb[ti][:3,3])
                ue_err=max(ue_err,np.abs(ob-tu).max(),np.abs(Rb-Wu).max())
            g=np.asarray(s['simulationInfo']['gravity'][:3],float)
            cfg=next((o['simulateOpConfigs'][0] for o,nm in zip(ops,opn) if nm=='hclSimulateOperator' and o['simClothIndex']==si),{})
            pd=s['particleDatas']
            e=dict(file=f,sim=s['name'],n=n,pos=[uep(x) for x in pose],fixed=fixed,mass=[round(x['mass'],5) for x in pd],radius=[round(100*x['radius'],4) for x in pd],
                   friction=[round(x['friction'],4) for x in pd],gravity=uep(g),damping=s['simulationInfo']['globalDampingPerSecond'],
                   substeps=cfg.get('subSteps',1),iterations=cfg.get('numberOfSolveIterations',1),order=cfg.get('constraintExecution',[]),adapt=bool(cfg.get('adaptConstraintStiffness',False)),
                   ref=[[] if isinstance(X,tuple) else [[bones[ti]]+uep(l4[:3])+[round(float(l4[3]),6)]+ued(ln) for ti,l4,ln in X] for X in REF],
                   move=mvr,cons={str(k):v for k,v in cons.items()},
                   col=col,masks=list(s['staticCollisionMasks']),deform=D,
                   check=dict(skin_cm=round(serr,4),deform=round(fr[1],5),deform_ue=round(float(ue_err),5)))
            if mesh:
                e.update(simindex=si,simbuf=simbuf,cd=cd['name'],tris=tris,refm={str(k):list(X[1:]) for k,X in enumerate(REF) if isinstance(X,tuple)})
            out.append(e)
            rep.append('%-80s %-28s n %4d pinned %3d moves %3d skin check %.3f cm, deform check %s %.5f (Unreal %.5f), cons %s'%(f,s['name'][:28],n,len(fixed),len(D),serr,nm,fr[1],ue_err,sorted((k,v['t']) for k,v in cons.items())))
    return out,bones

def glb_nodes(p):
    b=open(p,'rb').read(); k=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+k]); return set(x.get('name') for x in j['nodes'])
if __name__=='__main__':
    import glob, cloth_locks as CL
    if '--out' in sys.argv: OUT=sys.argv[sys.argv.index('--out')+1]
    LOCK=CL.table()
    C=json.load(open(ROOT+'NexusUE/Content/Ds/Data/cloth.json')); rep=[]; J=dict(rule=''.strip(),chars={},meshes={},pieces=[])
    body=glb_nodes(ROOT+'export_bol/char/char_moves.glb')
    armour={os.path.basename(p)[:-4]:glb_nodes(p) for p in glob.glob(ROOT+'export_bol/armor/*.glb')+glob.glob(ROOT+'export_bol/hair/*.glb')+glob.glob(ROOT+'export_bol/face/*.glb')}
    for grp in ('characters','parts'):
        for o,files in C[grp].items():
            for k,fe in files.items():
                if not any(p['ue']['kind']=='bones' for p in fe['pieces']): continue
                try: v,bones=convert(fe['file'],rep)
                except Exception as ex:
                    import traceback; rep.append('FAIL %s %r %s'%(fe['file'],ex,traceback.format_exc().splitlines()[-3])); continue
                lk=LOCK.get(fe['file'].split('/')[-1],{})
                for e in v:
                    for kk in ('lt','lr'):
                        if lk.get(kk): e[kk]=[x for x in lk[kk]]
                    e['d0']=100*lk.get('d0',CL.D0); e['d1']=100*lk.get('d1',CL.D1)
                    if lk.get('fade'): e['fade']=lk['fade']
                    idx=len(J['pieces']); J['pieces'].append(e); moved=sorted({d['bone'] for d in e['deform']})
                    if grp=='characters':
                        J['chars'].setdefault(o,[]).append(idx)
                    else:
                        pre=o.split('/')[-1]; hits=[m for m,b in armour.items() if all(x in b for x in moved)]
                        own=[m for m in hits if m.startswith(pre) or m.startswith(('m_','f_')) and m[2:].startswith(pre[2:]) ]
                        use=own if own else ([m for m in hits] if not all(x in body for x in moved) else [])
                        if not use: rep.append('  %s: no imported mesh carries bones %s (not used)'%(fe['file'],moved[:4]))
                        for m in use: J['meshes'].setdefault(m,[]).append(idx)
    json.dump(J,open(OUT,'w'),separators=(',',':')); open(ROOT+'out/hkphys/cloth_sim_report.txt','w').write('\n'.join(rep)+'\n')
    bad=[x for x in rep if x.startswith(('FAIL','  '))]
    print('\n'.join(bad[:60])); print('pieces',len(J['pieces']),'chars',len(J['chars']),'meshes',len(J['meshes']),'->',OUT,os.path.getsize(OUT)>>10,'KB')
    sk=[p['check']['skin_cm'] for p in J['pieces']]; de=[p['check']['deform'] for p in J['pieces']]
    print('skin check max %.3f cm (pieces over 0.5 cm: %d); deform check max %.4f (over 0.01: %d); frames %s'%(max(sk),sum(x>0.5 for x in sk),max(de),sum(x>0.01 for x in de),''))
