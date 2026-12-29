import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, brk_hkt as K
P=np.array([[1,0,0],[0,0,1],[0,1,0]],float)
def r(x,n=4): return [round(float(v),n) for v in x]
def qmat(q):
    x,y,z,w=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def m4(R=None,t=None):
    M=np.eye(4)
    if R is not None: M[:3,:3]=R
    if t is not None: M[:3,3]=t[:3]
    return M
def hk_transform(f):
    a=np.asarray(f,float).reshape(4,4); return m4(a[:3,:3].T,a[3,:3])
def qs(tr):
    q=np.asarray(tr['rotation'],float); q=q/np.linalg.norm(q); return m4(qmat(q),np.asarray(tr['translation'][:3],float))
def world(local,parent):
    W=[None]*len(local)
    for i,p in enumerate(parent): W[i]=local[i] if p<0 else W[p]@local[i]
    return W
def ortho(M):
    u,_,vt=np.linalg.svd(M[:3,:3]); R=u@vt
    if np.linalg.det(R)<0: R=-R
    N=M.copy(); N[:3,:3]=R; return N
def ue_point(p): return r(100*(P@np.asarray(p[:3],float)),3)
def ue_dir(d): return r(P@np.asarray(d[:3],float),5)
def ue_frame(M):
    R=P@M[:3,:3]@P; return dict(o=ue_point(M[:3,3]),x=r(R[:,0],5),y=r(R[:,1],5),z=r(R[:,2],5))
def find(t,name): return [i for i in range(1,len(t.I)) if t.name(i)==name]
def obj(t,ref): return t.item(ref[1] if isinstance(ref,tuple) else ref)[0]
def vtx(h): return np.array([[v['x'],v['y'],v['z']] for v in h['vertices']],float)
def shape(t,ref,M=np.eye(4)):
    n=t.name(ref[1]); s=obj(t,ref); out=[]
    if n=='hknpCapsuleShape':
        v=vtx(s['hull']); a,b=(M@np.r_[v[0],1])[:3],(M@np.r_[v[1],1])[:3]; out.append(dict(t='capsule',a=a,b=b,r=s['convexRadius']))
    elif n=='hknpSphereShape':
        v=vtx(s['hull']); out.append(dict(t='sphere',c=(M@np.r_[v[0],1])[:3],r=s['convexRadius']))
    elif n=='hknpBoxShape':
        o=np.asarray(s['obb'],float).reshape(4,4); R=o[:3,:3].T; h=o[:3,3]+s['convexRadius']; c=o[3,:3]
        B=M@m4(R,c); out.append(dict(t='box',M=B,h=h,inner=o[:3,3],cr=s['convexRadius']))
    elif n=='hknpConvexShape' or n=='hknpConvexPolytopeShape':
        v=vtx(s['hull']); v=(M@np.c_[v,np.ones(len(v))].T).T[:,:3]; out.append(dict(t='convex',v=v,cr=s['convexRadius']))
    elif n=='hknpCylinderShape':
        v=vtx(s['hull']); v=(M@np.c_[v,np.ones(len(v))].T).T[:,:3]; out.append(dict(t='convex',v=v,cr=s['convexRadius'],was='cylinder'))
    elif n=='hknpCompoundShape':
        for e in s['instances']['elements']:
            if e.get('isEmpty'): continue
            out+=shape(t,e['shape'],M@hk_transform(e['transform']))
    else: out.append(dict(t='unsupported',havok=n))
    return out
def ue_shape(p,Bl):
    k=p['t']; tp=lambda x:ue_point((Bl@np.r_[x,1])[:3])
    if k=='capsule': return dict(t='capsule',a=tp(p['a']),b=tp(p['b']),r=round(100*p['r'],3))
    if k=='sphere': return dict(t='sphere',c=tp(p['c']),r=round(100*p['r'],3))
    if k=='box': f=ue_frame(Bl@p['M']); h=P@p['h']; return dict(t='box',frame=f,half=r(100*h,3))
    if k=='convex': return dict(t='convex',v=[tp(x) for x in p['v']],cr=round(100*p['cr'],3),**({'was':p['was']} if 'was' in p else {}))
    return dict(p)
