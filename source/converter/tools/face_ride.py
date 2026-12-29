import sys,os,json,glob,struct
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import numpy as np, head_shapes as H, char_mesh as C, char_export as X
R='E:/DemonsSouls/source/nexus_ue/'; E=0.5; OUT=sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/face_ride.txt'
def glbj(p):
    b=open(p,'rb').read(); l=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+l]); return j,b[28+l:]
def joints(p):
    j,bn=glbj(p); s=j['skins'][0]; a=j['accessors'][s['inverseBindMatrices']]; v=j['bufferViews'][a['bufferView']]
    M=np.frombuffer(bn,'<f4',a['count']*16,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,4,4).transpose(0,2,1)
    return {j['nodes'][k]['name']:np.linalg.inv(M[i].astype(float)) for i,k in enumerate(s['joints'])}
def rv(M):
    c=np.clip((np.trace(M)-1)/2,-1,1); a=np.arccos(c); v=np.array([M[2,1]-M[1,2],M[0,2]-M[2,0],M[1,0]-M[0,1]]); n=np.linalg.norm(v); return np.zeros(3) if n<1e-9 else np.degrees(a)*v/n
SN=H.shape_names(); ix={n:i for i,n in enumerate(SN)}; L=['# made by tools/face_ride.py']
W=sorted(glob.glob(R+'export_bol/teeth/*.glb'))+[f for f in sorted(glob.glob(R+'export_bol/hair/*.glb')) if os.path.basename(f).startswith(('chin_','mustache_','side_'))]
W+=[f for f in sorted(glob.glob(R+'export_bol/hair/*.glb')) if 'hairstyle' in os.path.basename(f)]
bind={}; 
for f in W:
    for n,M in joints(f).items(): bind.setdefault(n,M)
want=set()
for x in 'mf':
    for n in ('m_face','f_face'):
        pass
names=set(json.load(open(R+'export_face/heads/heads.json')))
j,_=glbj(R+'export_face/heads/m_face.glb'); used=j['meshes'][0]['extras']['targetNames']
for x in 'mf':
    hp='parts/heads/_cmn/fc_%s_0000_head.cmsh'%x; m,S=H.shapes(C.M+hp); q=H.follicles(C.M+hp,m); J=[X.N[k] for k in q['joint']]; K=[k for k,n in enumerate(J) if n in bind and n not in('left_eye','right_eye')]
    P=np.array([bind[J[k]][:3,3] for k in K]); D0=H.ride(q,H.bake(m,S,ix,{}))[0]
    def push(Ws):
        D=H.ride(q,H.bake(m,S,ix,Ws))[0]; O=[]
        for p,k in zip(P,K):
            M=D[k]@np.linalg.inv(D0[k]); O.append(np.r_[M[:3,:3]@p+M[:3,3]-p,rv(M[:3,:3])])
        return np.array(O)
    T={s:push({s:E})/E for s in used if s in ix}; miss=[s for s in used if s not in ix]
    for a,k in enumerate(K):
        L.append('J %s %s %.6f %.6f %.6f'%(x,J[k],*P[a]))
        for s in used:
            if s not in T: continue
            t=np.r_[T[s][a][:3]*1e5,T[s][a][3:]*100].round().astype(int)
            if np.abs(t).max()>=5: L.append('S %s %d %d %d %d %d %d'%(s,*t))
    import base64,zlib
    d=json.load(open(R+'NexusUE/Content/Ds/Data/face_anim.json',encoding='utf8')); c=d['clips']['c0000/emotes/bp00_teeth_01_face']; fl=d['skel'][c['s']]['floats']; N=c['n']; w=zlib.decompress(base64.b64decode(c['w']))
    V=np.array([c['lo'][i]+(c['hi'][i]-c['lo'][i])*np.cumsum(np.frombuffer(w[i*N:(i+1)*N],'u1'),dtype=np.uint8)/255. for i in range(len(c['ch']))]); er=[]
    for f in range(0,N,12):
        Ws={fl[ch]:V[i,f] for i,ch in enumerate(c['ch'])}; ex=push(Ws); li=sum(T[s]*v for s,v in Ws.items() if s in T); er.append(np.abs(ex-li)[:, :3].max(1)*1000)
    er=np.array(er); print(x,'joints',len(K),'shapes',len(T),'not a shape of the head',miss[:5],'teeth clip: worst error mm %.2f, mean %.2f; palates %.2f'%(er.max(),er.mean(),er[:,[i for i,k in enumerate(K) if 'pallete' in J[k]]].max()))
open(OUT,'w',newline='\n').write('\n'.join(L)+'\n'); print(OUT,len(L),'lines',os.path.getsize(OUT)//1024,'KB')
