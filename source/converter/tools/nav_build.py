import sys,os,struct,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd
from map_data import sections,nm
import json
O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'; G=json.load(open(O+'game.json',encoding='utf-8'))
for m,key,off in(('m02_00_00_00','Boletaria',0),('m01_00_00_00','Nexus',480)):
    B=bnd('E:/DemonsSouls/data/collision/cp11demonssouls/dvdroot/map/%s/%s.nvmbnd'%(m,m)); V=[];T=[]; nv=0
    b,S=sections(m); used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7] for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}
    for k,f in B.items():
        if k[:7] not in used: continue
        h=struct.unpack_from('<9I',f,0); v=np.frombuffer(f,'<f4',h[1]*3,h[4]).reshape(-1,3); t=np.frombuffer(f,'<i4',h[2]*7,h[6]).reshape(-1,7).copy()
        nt=len(T); t[:,:3]+=nv; t[:,3:6][t[:,3:6]>=0]+=nt; V+=v.tolist(); T+=t[:,:6].tolist(); nv+=len(v)
    V=np.array(V); P=np.stack([-V[:,0]*100,V[:,2]*100,(V[:,1]-off)*100],1); T=np.array(T)
    E=[(i,j) for i in range(len(T)) for j in range(3) if T[i,3+j]<0]; A=np.array([P[T[i,j]] for i,j in E]); C=np.array([P[T[i,(j+1)%3]] for i,j in E]); M=(A+C)/2; n=0
    for a,(i,j) in enumerate(E):
        if T[i,3+j]>=0: continue
        d=np.minimum(np.linalg.norm(A-C[a],axis=1)+np.linalg.norm(C-A[a],axis=1),np.linalg.norm(M-M[a],axis=1)*2); d[a]=1e9
        for c in np.argsort(d)[:4]:
            if d[c]<120 and E[c][0]!=i: T[i,3+j]=E[c][0]; n+=1; break
    open(O+'nav_%s.bin'%key,'wb').write(struct.pack('<ii',len(P),len(T))+P.astype('<f4').tobytes()+T.astype('<i4').tobytes())
    X=P[T[:,:3]].mean(1); e=np.array([x['pos'] for x in G['maps'][key]['enemies']]); d=[np.min(np.linalg.norm((X-p)*[1,1,1],axis=1)) for p in e]
    lab=np.arange(len(T))
    for _ in range(400):
        q=lab.copy()
        for j in range(3): k=T[:,3+j]; ok=k>=0; q[ok]=np.minimum(q[ok],lab[k[ok]]); np.minimum.at(q,k[ok],lab[ok])
        if (q==lab).all(): break
        lab=q
    u,c=np.unique(lab,return_counts=True); print(key,len(P),len(T),'joined',n,'enemy distance to mesh p50/p90/max',np.percentile(d,[50,90,100]).round(),'islands',sorted(c.tolist(),reverse=True)[:8])
