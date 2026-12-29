import sys,os,json,struct,glob,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, head_shapes as H, char_mesh as C
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_face/heads/'; E=0.5
def rd(path):
    b=open(path,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); o=20+n; m=struct.unpack_from('<I',b,o)[0]; return j,bytearray(b[o+8:o+8+m])
def wr(path,j,bn):
    bn=bytes(bn)+b'\0'*(-len(bn)%4); j['buffers']=[{'byteLength':len(bn)}]; js=json.dumps(j,separators=(',',':')).encode(); js+=b' '*(-len(js)%4)
    open(path,'wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bn)
def acc(j,bn,ix):
    a=j['accessors'][ix]; v=j['bufferViews'][a['bufferView']]; n={'VEC3':3,'VEC4':4,'VEC2':2,'SCALAR':1}[a['type']]; dt={5126:'<f4',5125:'<u4',5123:'<u2'}[a['componentType']]
    return np.frombuffer(bytes(bn),dt,a['count']*n,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(a['count'],n)
def view(j,bn,arr):
    d=np.ascontiguousarray(arr).tobytes(); bn+=b'\0'*(-len(bn)%4); j['bufferViews'].append({'buffer':0,'byteOffset':len(bn),'byteLength':len(d)}); bn+=d; return len(j['bufferViews'])-1
DENSE='dense' in sys.argv
def sparse(j,bn,nv,idx,val):
    if DENSE:
        full=np.zeros((nv,3),'<f4'); full[idx]=val; j['accessors'].append({'bufferView':view(j,bn,full),'componentType':5126,'count':int(nv),'type':'VEC3','min':full.min(0).tolist(),'max':full.max(0).tolist()}); return len(j['accessors'])-1
    if not len(idx): idx=np.zeros(1,'<u4'); val=np.zeros((1,3),'<f4')
    lo=np.minimum(val.min(0),0); hi=np.maximum(val.max(0),0)
    j['accessors'].append({'componentType':5126,'count':int(nv),'type':'VEC3','min':lo.tolist(),'max':hi.tolist(),
        'sparse':{'count':int(len(idx)),'indices':{'bufferView':view(j,bn,idx.astype('<u4')),'componentType':5125},'values':{'bufferView':view(j,bn,val.astype('<f4'))}}})
    return len(j['accessors'])-1
def carry_vec(q,m,geo,d):
    p,n=geo[0].astype(float).copy(),geo[1].astype(float).copy(); J=-np.ones(max(int(m['bi'].max()),int(q['joint'].max()))+1,int); J[q['joint']]=np.arange(len(q['joint']))
    w=m['bw']/np.maximum(m['bw'].sum(1),1)[:,None]; hit=np.nonzero((np.isin(m['bi'],q['joint'])&(m['bw']>0)).any(1))[0]
    if not len(hit): return p,n
    X=np.zeros((len(hit),4,4))
    for k in range(4):
        jj=J[m['bi'][hit,k]]; M=np.where((jj>=0)[:,None,None],d[np.maximum(jj,0)],np.eye(4)); X+=w[hit,k][:,None,None]*M
    cnt=(np.isin(m['bi'][hit],q['joint'])&(m['bw'][hit]>0)).sum(1)
    for r in range(1,5):
        s=cnt>=r; h=hit[s]
        if not len(h): break
        p[h]=np.einsum('vij,vj->vi',X[s,:3,:3],p[h])+X[s,:3,3]; nn=np.einsum('vij,vj->vi',X[s,:3,:3],n[h]); n[h]=nn/np.linalg.norm(nn,axis=1)[:,None]
    return p,n
def used_channels():
    d=json.load(open(R+'NexusUE/Content/Ds/Data/face_anim.json',encoding='utf8')); u=set()
    for v in d['clips'].values():
        if v['s']=='c0000': u|=set(v['ch'])
    return sorted(k for k in u if k<H.NS)
def head_job(name):
    if name in('m_face','f_face'): x=name[0]; return R+'export_bol/face/%s_face.glb'%x,['parts/heads/_cmn/fc_%s_0000_head.cmsh'%x],{},x
    import nexus_people as NP
    e=name[4:]; h=NP.head_facts(e); hp='parts/heads/_cmn/fc_%s_0000_head.cmsh'%h['x']
    L=[m for m in h['meshes'] if m!=hp and not os.path.basename(m).startswith(NP.WORN) and os.path.exists(C.M+m)]
    return R+'export_void/nexus/face/%s.glb'%name,[hp]+L,{h['shape']:1.0},h['x']
def run(name,chan,SN,cache):
    src,parts,base,x=head_job(name); j,bn=rd(src); me=j['meshes'][0]; prim=me['primitives']
    import char_export as X
    hp='parts/heads/_cmn/fc_%s_0000_head.cmsh'%x
    if x not in cache: cache[x]=H.shapes(C.M+hp)
    m,S=cache[x]; ix={n:i for i,n in enumerate(SN)}; q=H.follicles(C.M+hp,m)
    PM=[C.read(C.M+p) for p in parts]
    J0={jt:k for k,jt in enumerate(q['joint'])}; jj=list(q['joint']); hang=[]
    for i in range(len(X.N)):
        k=X.PAR[i]
        while i not in J0 and k>=0 and k not in J0: k=X.PAR[k]
        if i not in J0 and k>=0: jj.append(i); hang.append(J0[k])
    q2=dict(q,joint=np.array(jj))
    def geo(W):
        g=H.bake(m,S,ix,W); d,_=H.ride(q,g); dd=np.concatenate([d,d[hang]]) if hang else d; out=[]
        for k,pm in enumerate(PM):
            if k==0: out.append(carry_vec(q2,pm,g,dd))
            else: n,t,s=H.cmsh.frame(pm['qut']); out.append(carry_vec(q2,pm,(pm['pos'],n),dd))
        return out
    g0=geo(base)
    acc_order=list(dict.fromkeys(p['attributes']['POSITION'] for p in prim))
    if len(acc_order)!=len(PM): raise ValueError('%s: %d vertex sets in the glb, %d parts'%(name,len(acc_order),len(PM)))
    err=[]
    for k,a in enumerate(acc_order):
        P=acc(j,bn,a)
        if len(P)!=len(PM[k]['pos']): raise ValueError('%s part %d: %d vertices, cmsh %d'%(name,k,len(P),len(PM[k]['pos'])))
        err.append(float(np.abs(P-g0[k][0]).max()))
    if max(err)>2e-4: raise ValueError('%s: rest shape differs from the glb by %s m'%(name,err))
    names=[]; T={a:[] for a in acc_order}
    for c in chan:
        s=SN[c]; g1=geo({**base,s:base.get(s,0)+E}); names.append(s)
        for k,a in enumerate(acc_order):
            dP=(g1[k][0]-g0[k][0])/E; dN=(g1[k][1]-g0[k][1])/E; v=np.nonzero(np.abs(dP).max(1)>1e-7)[0].astype('<u4'); nv=len(dP)
            T[a].append({'POSITION':sparse(j,bn,nv,v,dP[v]),'NORMAL':sparse(j,bn,nv,v,dN[v])})
    old=me.get('extras',{}).get('targetNames',[]); n0=len(prim[0].get('targets',[]))
    if len(old)!=n0: raise ValueError('%s: %d target names for %d targets'%(name,len(old),n0))
    for p in prim: p['targets']=p.get('targets',[])+T[p['attributes']['POSITION']]
    me['weights']=[0.]*(n0+len(names)); me.setdefault('extras',{})['targetNames']=old+names
    wr(OUT+name+'.glb',j,bn); return dict(name=name,source=src[len(R):],parts=parts,base_shape=base,creator_targets=n0,talk_targets=len(names),rest_error_m=max(err),mb=round(os.path.getsize(OUT+name+'.glb')/2**20,1))
def main(*want):
    os.makedirs(OUT,exist_ok=True); SN=H.shape_names(); chan=used_channels(); cache={}
    want=list(want) or ['m_face','f_face']+sorted(os.path.basename(f)[:-4] for f in glob.glob(R+'export_void/nexus/face/npc_*.glb'))
    J=json.load(open(OUT+'heads.json')) if os.path.exists(OUT+'heads.json') else {}
    for n in want:
        try: r=run(n,chan,SN,cache); J[n]=r; print(r,flush=True)
        except Exception as e:
            import traceback; traceback.print_exc(); J[n]={'name':n,'bad':repr(e)[:300]}
    json.dump(J,open(OUT+'heads.json','w'),indent=1)
if __name__=='__main__': main(*[a for a in sys.argv[1:] if a!='dense'])
