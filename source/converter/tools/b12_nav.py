import sys,os,struct,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import b12_scene
from tae_data import bnd
from map_data import sections,nm
OUT='E:/DemonsSouls/source/nexus_ue/export_b12/'
def load(m):
    B=bnd('E:/DemonsSouls/data/collision/cp11demonssouls/dvdroot/map/%s/%s.nvmbnd'%(m,m)); b,S=sections(m); V=[];T=[];nv=0; L=[]
    used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7]:struct.unpack_from('<6f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}
    for k,f in B.items():
        if k[:7] not in used: L.append('not used: '+k); continue
        assert not any(abs(x)>1e-4 for x in used[k[:7]]),('moved walk mesh',k,used[k[:7]])
        h=struct.unpack_from('<9I',f,0); v=np.frombuffer(f,'<f4',h[1]*3,h[4]).reshape(-1,3); t=np.frombuffer(f,'<i4',h[2]*7,h[6]).reshape(-1,7).copy(); nt=len(T); t[:,:3]+=nv; t[:,3:6][t[:,3:6]>=0]+=nt; V+=v.tolist(); T+=t[:,:6].tolist(); nv+=len(v); L.append('%s %d tris'%(k,len(t)))
    V=np.array(V); return np.stack([-V[:,0]*100,V[:,2]*100,V[:,1]*100],1),np.array(T),L
def join(P,T,lim=120):
    E=[(i,j) for i in range(len(T)) for j in range(3) if T[i,3+j]<0]; A=np.array([P[T[i,j]] for i,j in E]); C=np.array([P[T[i,(j+1)%3]] for i,j in E]); M=(A+C)/2; n=0
    for a,(i,j) in enumerate(E):
        if T[i,3+j]>=0: continue
        d=np.minimum(np.linalg.norm(A-C[a],axis=1)+np.linalg.norm(C-A[a],axis=1),np.linalg.norm(M-M[a],axis=1)*2); d[a]=1e9
        for c in np.argsort(d)[:4]:
            if d[c]<lim and E[c][0]!=i: T[i,3+j]=E[c][0]; n+=1; break
    return n
def islands(T):
    lab=np.arange(len(T))
    for _ in range(4000):
        q=lab.copy()
        for j in range(3): k=T[:,3+j]; ok=k>=0; q[ok]=np.minimum(q[ok],lab[k[ok]]); np.minimum.at(q,k[ok],lab[ok])
        if (q==lab).all(): break
        lab=q
    return lab
def write(f,P,T): open(f,'wb').write(struct.pack('<ii',len(P),len(T))+P.astype('<f4').tobytes()+T.astype('<i4').tobytes())
if __name__=='__main__':
    P2,T2,L2=load('m02_01_00_00'); P1,T1,L1=load('m02_00_00_00'); [print('1-2',x) for x in L2]; print('1-1',len(L1),'meshes',len(T1),'tris')
    a=T2.copy(); n=join(P2,a); write(OUT+'nav_Boletaria12.bin',P2,a); l=islands(a); u,c=np.unique(l,return_counts=True); print('1-2 alone',len(P2),len(a),'joined',n,'islands',sorted(c.tolist(),reverse=True)[:10])
    for k in u[np.argsort(-c)][:8]: X=P2[a[l==k][:,:3]].reshape(-1,3); print('   island',(l==k).sum(),X.min(0).round(),X.max(0).round())
    P=np.vstack([P1,P2]); s=T2.copy(); s[:,:3]+=len(P1); s[:,3:6][s[:,3:6]>=0]+=len(T1); T=np.vstack([T1,s]); n=join(P,T); write(OUT+'nav_Boletaria_joined.bin',P,T); l=islands(T); w=np.arange(len(T))>=len(T1); x=[(i,j) for i in range(len(T)) for j in range(3) if T[i,3+j]>=0 and (T[i,3+j]>=len(T1))!=(i>=len(T1))]
    print('both',len(P),len(T),'joined',n,'edges that cross from one map to the other',len(x)); [print('   ',P[T[i,:3]].mean(0).round(),'->',P[T[T[i,3+j],:3]].mean(0).round()) for i,j in x[:20]]
    u,c=np.unique(l,return_counts=True); print('islands with both maps',[(int((l==k).sum()),int((w&(l==k)).sum())) for k in u if (w&(l==k)).any() and (~w&(l==k)).any()])
    q=P1[T1[:,:3]].mean(1); r=P2[T2[:,:3]].mean(1); z=(q[:,1]>600)&(abs(q[:,0]+1800)<1500)&(abs(q[:,2]-3000)<900); print('1-1 near the archstone: up to y',q[z][:,1].max() if z.any() else None); z=(abs(r[:,0]+1800)<1500); print('1-2 starts at y',r[z][:,1].min())
