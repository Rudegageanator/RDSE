import sys,struct,json,numpy as np
sys.path[:0]=['E:/DemonsSouls/source/nexus_ue/tools']
import bc6h
def tex(n,m=4):
    b=open('E:/DemonsSouls/data/textures_dds/sky/boletaria/textures/_ps5/%s.dds'%n,'rb').read(); off=148
    for i in range(m): off+=(8192>>i)**2
    return bc6h.face(b,off,8192>>m)
def mesh(p='../export_bol/sky/sky_base.glb'):
    d=open(p,'rb').read(); n=struct.unpack_from('<I',d,12)[0]; j=json.loads(d[20:20+n]); B=d[28+n:]; o=[]
    for a in j['accessors']:
        v=j['bufferViews'][a['bufferView']]; k={'VEC3':3,'VEC2':2,'VEC4':4,'SCALAR':1}[a['type']]; o.append(np.frombuffer(B,'<f4' if a['componentType']==5126 else '<u4',a['count']*k,v.get('byteOffset',0)).reshape(-1,k))
    return o[0],o[3],o[4].reshape(-1,3)
def ray(P,U,I,d):
    a,b,c=P[I[:,0]],P[I[:,1]],P[I[:,2]]; e1,e2=b-a,c-a; h=np.cross(d,e2); det=(e1*h).sum(1); det=np.where(abs(det)<1e-12,1e-12,det); s=-a; u=(s*h).sum(1)/det; q=np.cross(s,e1); v=(q@d)/det; t=(e2*q).sum(1)/det
    k=np.where((u>=-1e-5)&(v>=-1e-5)&(u+v<=1+1e-5)&(t>0))[0]
    if not len(k): return None
    k=k[np.argmin(t[k])]; return U[I[k,0]]*(1-u[k]-v[k])+U[I[k,1]]*u[k]+U[I[k,2]]*v[k]
