import sys,os,json,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, hkphys_common as H, cloth_sim as CS, hkphys_clothmatch as CM
R='E:/DemonsSouls/data/other/'; ROOT='E:/DemonsSouls/source/nexus_ue/'
STAGE=ROOT+'NexusUE/Content/Ds/Data/'; PARTS=ROOT+'out/hkphys/mcloth_parts/'; P=H.P
if '--out' in sys.argv:
    _i=sys.argv.index('--out'); STAGE=sys.argv[_i+1].rstrip('/')+'/'; PARTS=STAGE+'mcloth_parts/'; del sys.argv[_i:_i+2]
CT={5126:'<f4',5123:'<u2',5125:'<u4',5121:'<u1'}; NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}

def conv(M):
    A=P@M[:3,:3]@P; t=100*(P@M[:3,3]); return [float(x) for x in list(A[:,0])+list(A[:,1])+list(A[:,2])+list(t)]
def tri_ue(T):
    D=np.diag([1.,1.,-100.]); A=D@T[:3,:3]@P/100.; t=D@T[:3,3]; return [float(x) for x in list(A[:,0])+list(A[:,1])+list(A[:,2])+list(t)]

def glb_full(p):
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); o=20+n+8
    def acc(i):
        a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; t=CT[a['componentType']]; c=NC[a['type']]; z=np.dtype(t).itemsize
        st=v.get('byteStride',z*c); s=o+v.get('byteOffset',0)+a.get('byteOffset',0)
        if st==z*c: x=np.frombuffer(b,t,a['count']*c,s).reshape(a['count'],c)
        else: x=np.array([np.frombuffer(b,t,c,s+k*st) for k in range(a['count'])])
        if a.get('normalized') and t!='<f4': x=x/float(np.iinfo(t).max)
        return x.astype(float)
    out=[]
    for mi,m in enumerate(j.get('meshes',[])):
        for pi,pr in enumerate(m['primitives']):
            A=pr['attributes']; mat=j['materials'][pr['material']].get('name') if 'material' in pr and j.get('materials') else None
            out.append(dict(mi=mi,pi=pi,mat=mat,acc=A,idx=pr.get('indices'),get=acc))
    return out
_G={}
def glb_cached(p):
    if p not in _G: _G[p]=glb_full(p)
    return _G[p]

def blocks(op,d,key,f,rep):
    cm=CS.control_map(d,rep,f)
    if cm is None: return None
    used={k:0 for k in CS.BLEND_NAMES}; out={}
    g=lambda a:CS.packed(a['values']) if isinstance(a,dict) else np.asarray(a[:3],float)
    for bi,c in enumerate(d['controlBytes']):
        nb=cm[c]; k=CS.BLEND_NAMES[nb-1]; e=d[k][used[k]]; used[k]+=1; blk=op[key][bi]
        for j,v in enumerate(e['vertexIndices']):
            inf=[(e['boneIndices'][j*nb+q] if 'boneIndices' in e else 0,(e['boneWeights'][j*nb+q]/255.0) if nb>1 and 'boneWeights' in e else 1.0) for q in range(nb)]
            out[v]=(inf,blk,j,nb)
    return out,g

def skin_op(t,op,name,Wb,f,rep):
    pnt='PNT' in name; key='localPNTs' if pnt else 'localPNs'; sub=list(op['transformSubset']) or list(range(len(Wb)))
    if not op.get(key): rep.append('  %s: %s without packed locals (unpacked not handled)'%(f,name)); return None
    if name.startswith('hclObjectSpace'):
        r=blocks(op,op['objectSpaceDeformer'],key,f,rep)
        if r is None: return None
        X,g=r; BfS=[H.hk_transform(x) for x in op['boneFromSkinMeshTransforms']]; out={}
        for v,(inf,blk,j,nb) in X.items():
            out[v]=([(sub[b],w,BfS[b]) for b,w in inf],g(blk['localPosition'][j]),g(blk['localNormal'][j]),g(blk['localTangent'][j]) if pnt else None)
        return out
    r=blocks(op,op['boneSpaceDeformer'],key,f,rep)
    if r is None: return None
    X,g=r; out={}; worst=0
    def l4(x):
        return np.r_[CS.packed(x['values']),1.0] if isinstance(x,dict) else np.asarray(x[:4],float)
    for v,(inf,blk,j,nb) in X.items():
        lp=blk['localPosition']; ln=blk['localNormal']; lt=blk.get('localTangent') if pnt else None
        L=[]; place=np.zeros(3); nrm=np.zeros(3); tan=np.zeros(3)
        for q,(b,w) in enumerate(inf):
            ti=sub[b]; x=l4(lp[j*nb+q]); M=Wb[ti]
            place+=M[:3,:3]@x[:3]+M[:3,3]*x[3]; nrm+=M[:3,:3]@g(ln[j*nb+q])
            if lt is not None: tan+=M[:3,:3]@g(lt[j*nb+q])
            L.append((ti,x))
        S=[]
        for ti,x in L:
            B=np.linalg.inv(Wb[ti]); w=float(x[3]); S.append((ti,w,B))
            worst=max(worst,float(np.abs((B@np.r_[place,1])[:3]*w-x[:3]).max())*100)
        out[v]=(S,place,nrm/max(np.linalg.norm(nrm),1e-12),(tan/max(np.linalg.norm(tan),1e-12)) if lt is not None else None)
    if worst>0.05: rep.append('  %s: %s bone-space locals differ from inverse(rest bone) x place by %.3f cm'%(f,name,worst))
    return out

def skinned_rest(S,Wb):
    p=np.zeros(3); n=np.zeros(3); t=np.zeros(3)
    for ti,w,B in S[0]:
        M=Wb[ti]@B; p+=w*(M@np.r_[S[1],1])[:3]; n+=w*(M[:3,:3]@S[2])
        if S[3] is not None: t+=w*(M[:3,:3]@S[3])
    return p,n,t

def mmd_frame(pose,tri):
    a,b,c=pose[tri]; cen=(a+b+c)/3; u=a-cen; v=b-cen; z=np.cross(u,v); z=z/max(np.linalg.norm(z),1e-12)
    M=np.eye(4); M[:3,0]=u; M[:3,1]=v; M[:3,2]=z; M[:3,3]=cen; return M
def mmd_op(op,name,f,rep):
    pnt='PNT' in name; key='localPNTs' if pnt else 'localPNs'
    r=blocks(op,op['objectSpaceDeformer'],key,f,rep)
    if r is None: return None
    X,g=r; T=[H.hk_transform(x) for x in op['triangleFromMeshTransforms']]; sub=list(op['inputTrianglesSubset']) or list(range(len(T)))
    out={}
    for v,(inf,blk,j,nb) in X.items():
        out[v]=([(sub[b],w,T[b]) for b,w in inf],g(blk['localPosition'][j]),g(blk['localNormal'][j]),g(blk['localTangent'][j]) if pnt else None)
    return out
def mmd_rest(D,pose,tris):
    p=np.zeros(3); n=np.zeros(3); t=np.zeros(3)
    for tri,w,T in D[0]:
        M=mmd_frame(pose,tris[tri])@T; p+=w*(M@np.r_[D[1],1])[:3]; n+=w*(M[:3,:3]@D[2])
        if D[3] is not None: t+=w*(M[:3,:3]@D[3])
    return p,n,t

def vnormals(pose,tris):
    N=np.zeros_like(pose)
    for a,b,c in tris: n=np.cross(pose[b]-pose[a],pose[c]-pose[a]); N[a]+=n; N[b]+=n; N[c]+=n
    return N/np.maximum(np.linalg.norm(N,axis=1),1e-12)[:,None]

def ue_names(glb):
    b=os.path.basename(glb)[:-4]; parts=glb.replace('\\','/').split('/')
    if b in ('mesh',) and 'enemy' in parts: return [parts[parts.index('enemy')+1]+'_moves']
    if '__' in b: b=b.split('__')[0]
    return [b]
def candidates(group,owner,f):
    if group=='characters':
        return glob.glob(ROOT+'export_*/game/enemy/%s/*.glb'%owner)+glob.glob(ROOT+'export_bol/enemy/%s/*.glb'%owner)
    if group=='parts':
        k=owner.split('/')[0]; return glob.glob(ROOT+'export_bol/armor/%s*.glb'%k)+glob.glob(ROOT+'export_bol/hair/%s*.glb'%k)+glob.glob(ROOT+'export_bol/face/%s*.glb'%k)
    if group=='props':
        stem=os.path.basename(f)[:-5]; keys={'c_hang_lady01_clothsim':['c_hang_lady01_clothsim_display'],'banner_01_allantcrest_clothsim':['banner_01_allantcrest_cloth_display'],
            'banner_01_zigzag_clothsim':['banner_01_zigzag_cloth_display'],'allant_banners_palace_short_clothsim':['allant_banners_palace_clothshort_display']}.get(stem,[stem.replace('_cloth','_display')])
        L=[]
        for k in keys: L+=glob.glob(ROOT+'export_*/mesh/%s*.glb'%k)+glob.glob(ROOT+'export_propanim/%s/*.glb'%k)
        return [p for p in L if '__LOD' not in p]
    return []

_IX=None
def glb_index():
    global _IX
    if _IX is not None: return _IX
    p=ROOT+'out/hkphys/mcloth_glbindex.json'
    if os.path.exists(p): _IX=json.load(open(p)); return _IX
    L=glob.glob(ROOT+'export_*/game/enemy/*/*.glb')+glob.glob(ROOT+'export_bol/enemy/*/*.glb')+glob.glob(ROOT+'export_bol/armor/*.glb')+glob.glob(ROOT+'export_bol/hair/*.glb')+glob.glob(ROOT+'export_bol/face/*.glb')
    _IX={}
    for g in L:
        if os.path.basename(g).startswith('wp_') or '/anim/' in g.replace('\\','/'): continue
        try:
            b=open(g,'rb').read(28+(1<<20)); n=struct.unpack_from('<I',b,12)[0]
            if 20+n>len(b): b=open(g,'rb').read(20+n)
            j=json.loads(b[20:20+n])
        except Exception: continue
        for m in j.get('meshes',[]):
            for pr in m['primitives']:
                a=pr['attributes'].get('POSITION')
                if a is not None: _IX.setdefault(str(j['accessors'][a]['count']),[]).append(os.path.relpath(g,ROOT).replace('\\','/'))
    json.dump(_IX,open(p,'w')); return _IX
def find_glb(rest,cands,rep,f):
    cands=list(cands)+[ROOT+g for g in glb_index().get(str(len(rest)),[]) if ROOT+g not in cands]
    hits=[]
    for g in cands:
        try: prims=glb_cached(g)
        except Exception as ex: continue
        for pr in prims:
            if 'POSITION' not in pr['acc']: continue
            V=pr['get'](pr['acc']['POSITION'])
            if len(V)!=len(rest): continue
            e=float(np.abs(V-rest).max())*100
            if e<0.05: hits.append((e,g,pr))
    return hits

def convert(group,owner,f,rep,J):
    t=H.K.Tag(R+f)
    sk=t.item(H.find(t,'hkaSkeleton')[0])[0]; bones=[CS.strip(b['name']) for b in sk['bones']]; par=list(sk['parentIndices'])
    Wb=[H.ortho(m) for m in H.world([H.qs(p) for p in sk['referencePose']],par)]
    cds=H.find(t,'hclClothData'); made=[]
    for cdk,cdi in enumerate(cds):
        cd=t.item(cdi)[0]; ops=[H.obj(t,o) for o in cd['operators']]; opn=[t.name(o[1]) for o in cd['operators']]
        bufs=[(t.name(b[1]),H.obj(t,b)) for b in cd['bufferDefinitions']]
        sims=[H.obj(t,s) for s in cd['simClothDatas']]
        poses=[np.array(H.obj(t,s['simClothPoses'][0])['positions'],float)[:,:3] for s in sims]
        stris=[np.array(s['triangleIndices'],int).reshape(-1,3) for s in sims]
        state=H.obj(t,cd['clothStateDatas'][0]); order=list(state['operators'])
        SK={}; SIMBUF={}; SRC={}; EXT={}; outs=[]; bad=[]
        for oi in order:
            o=ops[oi]; n=opn[oi]
            if 'SkinPN' in n:
                X=skin_op(t,o,n,Wb,f,rep)
                if X is None: bad.append('skin'); continue
                b=o['outputBufferIndex']; SK.setdefault(b,{}).update(X)
                if o['objectSpaceDeformer' if n.startswith('hclObjectSpace') else 'boneSpaceDeformer'].get('partialWrite'): rep.append('  %s: %s partialWrite'%(f,n))
            elif n=='hclMoveParticlesOperator':
                sb=[u['bufferIndex'] for u in o['usedBuffers'] if u['bufferIndex']!=o['refBufferIdx']]
                if sb: SIMBUF[sb[0]]=o['simClothIndex']
            elif n=='hclSimulateOperator':
                pass
            elif 'MeshMeshDeform' in n:
                s=SIMBUF.get(o['inputBufferIdx'])
                if s is None: bad.append('mmd from a buffer that is no sim buffer'); continue
                X=mmd_op(o,n,f,rep)
                if X is None: bad.append('mmd'); continue
                b=o['outputBufferIdx']; S=SRC.setdefault(b,{})
                for v,D in X.items(): S[v]=('M',s,D)
                E=EXT.setdefault(b,{})
                for v,D in X.items():
                    E[v]=('M',s,[[int(tri),round(float(w),6)]+[round(x,7) for x in tri_ue(T)] for tri,w,T in D[0]],[round(x,5) for x in (100*(P@D[1]))],[round(x,6) for x in (P@D[2])])
            elif n=='hclCopyVerticesOperator':
                s=SIMBUF.get(o['inputBufferIdx'])
                if s is None: bad.append('copy from a buffer that is no sim buffer'); continue
                S=SRC.setdefault(o['outputBufferIdx'],{})
                for i in range(o['numberOfVertices']): S[o['startVertexOut']+i]=('P',s,o['startVertexIn']+i,bool(o['copyNormals']))
            elif n=='hclGatherAllVerticesOperator':
                s=SIMBUF.get(o['inputBufferIdx'])
                if s is None: bad.append('gather from a buffer that is no sim buffer'); continue
                S=SRC.setdefault(o['outputBufferIdx'],{})
                for v,i in enumerate(o['vertexInputFromVertexOutput']):
                    if i>=0: S[v]=('P',s,i,bool(o['gatherNormals']))
            elif n=='hclOutputConvertOperator': outs.append(o['userBufferIndex'])
            elif n=='hclInputConvertOperator': pass
            else: bad.append('operator %s'%n)
        for b,s in SIMBUF.items():
            if bufs[b][1]['numVertices']!=len(poses[s]): bad.append('sim buffer %d has %d vertices, sim %d particles'%(b,bufs[b][1]['numVertices'],len(poses[s])))
        if bad: rep.append('  %s cloth %d: not converted: %s'%(f,cdk,sorted(set(bad)))); continue
        try: pieces,_=CS.convert(f,rep,mesh=True,ext_ref=EXT)
        except Exception as ex:
            import traceback; rep.append('FAIL sims %s %r %s'%(f,ex,traceback.format_exc().splitlines()[-3])); continue
        pieces=[p for p in pieces if p['cd']==cd['name']]
        have={p['simindex'] for p in pieces}
        need=set(SIMBUF.values())
        if need-have: rep.append('  %s cloth %d: sims %s not converted (see above)'%(f,cdk,sorted(need-have))); continue
        pieces.sort(key=lambda p:p['simindex'])
        cid=('%s_%d'%(os.path.basename(f)[:-5],cdk)).lower()
        disp=[]; blob=bytearray(); cands=candidates(group,owner,f)
        for db in outs:
            name,bd=bufs[db]; nv=bd['numVertices']
            if db not in SK: rep.append('  %s: display %s not skinned'%(f,bd['name'])); continue
            Sk=dict(SK[db]); S=SRC.get(db,{})
            if len(Sk)!=nv:
                miss=[v for v in range(nv) if v not in Sk]; ok=[v for v in miss if v in S and S[v][0]=='M']
                if len(ok)!=len(miss): rep.append('  %s: display %s: %d of %d vertices skinned, %d of the rest not written by the sim'%(f,bd['name'],len(Sk),nv,len(miss)-len(ok))); continue
                for v in miss: D=S[v][2]; Sk[v]=([],D[1],D[2],D[3])
                rep.append('  %s: display %s: %d vertices without skinning, written by the mesh-mesh deform only'%(f,bd['name'],len(miss)))
            rest=np.zeros((nv,3)); rn=np.zeros((nv,3))
            for v in range(nv):
                if Sk[v][0]: p,nn,tt=skinned_rest(Sk[v],Wb)
                else: p,nn,tt=mmd_rest(S[v][2],poses[S[v][1]],stris[S[v][1]])
                rest[v]=p; rn[v]=nn/max(np.linalg.norm(nn),1e-12)
            hits=find_glb(rest,cands,rep,f)
            if not hits: rep.append('  %s: display %s (%d vertices): no imported glTF primitive with these vertices in this order (candidates %d)'%(f,bd['name'],nv,len(cands))); continue
            hits.sort(key=lambda h:h[0]); e0,g,pr=hits[0]
            ue=sorted({u for e,gg,pp in hits for u in ue_names(gg)})
            sims_used=sorted({x[1] for x in S.values()})
            if len(sims_used)>1: rep.append('  %s: display %s from %d sims (not handled)'%(f,bd['name'],len(sims_used))); continue
            si=sims_used[0] if sims_used else pieces[0]['simindex']
            pose=poses[si]; tris=stris[si]
            mmd_err=0; nerr=0; agree=[]
            SN=vnormals(pose,tris)
            for v,x in S.items():
                if x[0]=='M':
                    p,nn,tt=mmd_rest(x[2],pose,tris); mmd_err=max(mmd_err,np.linalg.norm(p-rest[v])*100); nerr=max(nerr,np.linalg.norm(nn/max(np.linalg.norm(nn),1e-12)-rn[v]))
                else:
                    mmd_err=max(mmd_err,np.linalg.norm(pose[x[2]]-rest[v])*100)
                    if x[3]: agree.append(float(SN[x[2]]@rn[v]))
            nsign=-1 if agree and np.mean(agree)<0 else 1
            A=pr['acc']; get=pr['get']
            gt=get(A['TANGENT']) if 'TANGENT' in A else np.c_[np.zeros((nv,3)),np.ones(nv)]
            lp=np.array([Sk[v][1] for v in range(nv)]); ln=np.array([Sk[v][2] for v in range(nv)])
            lt=np.array([Sk[v][3] if Sk[v][3] is not None else gt[v,:3] for v in range(nv)])
            ln=ln/np.maximum(np.linalg.norm(ln,axis=1),1e-12)[:,None]; lt=lt/np.maximum(np.linalg.norm(lt,axis=1),1e-12)[:,None]
            pos=100*(lp@P.T); nrm=ln@P.T; tan=np.c_[lt@P.T,-gt[:,3]]
            uv0=get(A['TEXCOORD_0']) if 'TEXCOORD_0' in A else np.zeros((nv,2)); uv1=get(A['TEXCOORD_1']) if 'TEXCOORD_1' in A else None
            col=get(A['COLOR_0']) if 'COLOR_0' in A else None
            idx=get(pr['idx']).astype(np.int64).ravel() if pr['idx'] is not None else np.arange(nv)
            dbones=[]; dbix={}; binds=[]
            def bix(ti,B):
                k=(ti,tuple(np.round(B,6).ravel()))
                if k not in dbix: dbix[k]=len(dbones); dbones.append(bones[ti]); binds.append(conv(B))
                return dbix[k]
            sb=np.zeros((nv,4),np.uint8); sw=np.zeros((nv,4),np.uint8)
            for v in range(nv):
                L=sorted(Sk[v][0],key=lambda x:-x[1])[:4]
                if not L: continue
                ws=np.array([w for _,w,_ in L]); ws=ws/ws.sum()
                q=np.round(ws*255).astype(int); q[0]+=255-q.sum()
                for k,(ti,w,B) in enumerate(L): sb[v,k]=bix(ti,B); sw[v,k]=q[k]
            if len(dbones)>255: rep.append('  %s: display %s: %d skin bones (over 255)'%(f,bd['name'],len(dbones))); continue
            kind=np.zeros(nv,np.uint8); src=np.zeros(nv,np.int32); mnum=np.zeros(nv,np.uint8); mtri=[]; mw=[]; nflag=np.zeros(nv,np.uint8)
            for v,x in S.items():
                if x[0]=='P': kind[v]=1; src[v]=x[2]; nflag[v]=1 if x[3] else 0
                else:
                    kind[v]=2; src[v]=len(mtri); L=x[2][0]; mnum[v]=len(L)
                    for tri,w,T in L: mtri.append(tri); mw.append(w)
            used={}
            for v,x in S.items():
                if x[0]=='M':
                    for tri,w,T in x[2][0]: used[tri]=T
            ntri=len(tris); tm=np.zeros((ntri,12),np.float32); tm[:,0]=tm[:,4]=tm[:,8]=1
            for tri,T in used.items(): tm[tri]=tri_ue(T)
            flags=(1 if uv1 is not None else 0)|(2 if col is not None else 0)
            hdr=struct.pack('<4s9i',b'DSMC',1,nv,len(idx),len(dbones),ntri,len(mtri),flags,si,0)
            parts=[hdr,pos.astype('<f4').tobytes(),nrm.astype('<f4').tobytes(),tan.astype('<f4').tobytes(),uv0.astype('<f4').tobytes()]
            if uv1 is not None: parts.append(uv1.astype('<f4').tobytes())
            if col is not None:
                c4=col[:,:4] if col.shape[1]>=4 else np.c_[col[:,:3],np.ones(nv)]
                if c4.max()<=1.0001: c4=c4*255
                parts.append(np.clip(np.round(c4),0,255).astype(np.uint8).tobytes())
            parts.append((100*(rest@P.T)).astype('<f4').tobytes())
            parts+=[idx.astype('<u4').tobytes(),sb.tobytes(),sw.tobytes(),np.array(binds,'<f4').tobytes(),kind.tobytes(),nflag.tobytes(),mnum.tobytes(),src.astype('<i4').tobytes(),
                    np.array(mtri,'<i4').tobytes(),np.array(mw,'<f4').tobytes(),tm.astype('<f4').tobytes()]
            off=len(blob)
            for x in parts:
                blob+=x
                while len(blob)%4: blob+=b'\0'
            disp.append(dict(name=bd['name'],nv=nv,ni=len(idx),sim=si,bones=dbones,glb=os.path.relpath(g,ROOT).replace('\\','/'),prim=pr['pi'],mesh_index=pr['mi'],material=pr['mat'],ue=ue,
                             static=group=='props',off=off,size=len(blob)-off,nsign=nsign,
                             counts=dict(skinned=int((kind==0).sum()),particle=int((kind==1).sum()),mmd=int((kind==2).sum())),
                             check=dict(glb_cm=round(e0,4),rebuild_cm=round(float(mmd_err),4),mmd_normal=round(float(nerr),4),nsign_agree=round(float(np.mean(np.abs(agree))) if agree else 1,3))))
            rep.append('%-70s cloth %d display %-34s nv %5d skin %5d part %5d mmd %5d glb %.4f cm rebuild %.4f cm nsign %d -> %s prim %d (%s)'%(f,cdk,bd['name'][:34],nv,(kind==0).sum(),(kind==1).sum(),(kind==2).sum(),e0,mmd_err,nsign,'/'.join(ue),pr['pi'],pr['mat']))
        if not disp: rep.append('  %s cloth %d: no display drawn'%(f,cdk)); continue
        rest_ue=[conv(W) for W in Wb]
        O=dict(id=cid,file=f,group=group,owner=owner,bones=bones,rest=[[round(x,6) for x in M] for M in rest_ue],sims=pieces,displays=disp)
        for p in pieces:
            for k in ('cd','simbuf'): p.pop(k,None)
            p['tris']=[int(x) for x in p['tris']]
        os.makedirs(STAGE+'mcloth',exist_ok=True)
        json.dump(O,open(STAGE+'mcloth/%s.json'%cid,'w'),separators=(',',':')); open(STAGE+'mcloth/%s.bin'%cid,'wb').write(bytes(blob))
        made.append(cid)
        for d in disp:
            for u in d['ue']: J['meshes'].setdefault(u,[]).append(dict(id=cid,display=d['name'],material=d['material'],static=d['static']))
        J['cloths'][cid]=dict(file=f,group=group,owner=owner,particles=sum(p['n'] for p in pieces),vertices=sum(d['nv'] for d in disp))
    return made

if __name__=='__main__':
    C=json.load(open(ROOT+'NexusUE/Content/Ds/Data/cloth.json')); L=[]
    for grp in ('characters','parts','props'):
        for o,files in C.get(grp,{}).items():
            for k,fe in files.items():
                if any(p['ue']['kind']=='mesh' for p in fe['pieces']): L.append((grp,o,fe['file']))
    os.makedirs(STAGE+'mcloth',exist_ok=True); os.makedirs(PARTS,exist_ok=True)
    if len(sys.argv)>1 and sys.argv[1]=='index':
        J=dict(rule=''.strip(),cloths={},meshes={}); rep=[]
        for p in sorted(glob.glob(PARTS+'*.json')):
            x=json.load(open(p)); J['cloths'].update(x['cloths']); rep+=x['rep']
            for k,v in x['meshes'].items(): J['meshes'].setdefault(k,[]).extend(v)
        json.dump(J,open(STAGE+'mcloth_sim.json','w'),indent=0); open(ROOT+'out/hkphys/mcloth_report.txt','w').write('\n'.join(rep)+'\n')
        print('cloths',len(J['cloths']),'meshes',len(J['meshes']),'of files',len(L)); sys.exit()
    a,b=(int(sys.argv[1]),int(sys.argv[2])) if len(sys.argv)>2 else (0,len(L))
    J=dict(cloths={},meshes={}); rep=[]
    for grp,o,f in L[a:b]:
        try: convert(grp,o,f,rep,J)
        except Exception as ex:
            import traceback; rep.append('FAIL %s %r %s'%(f,ex,traceback.format_exc().splitlines()[-3]))
    json.dump(dict(cloths=J['cloths'],meshes=J['meshes'],rep=rep),open(PARTS+'%04d_%04d.json'%(a,b),'w'))
    print('\n'.join(rep)); print('files',a,b,'of',len(L),'cloths',len(J['cloths']))
