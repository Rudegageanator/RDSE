import json,struct,os,sys,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
from look_tours import EX,bounds
C={}
def glb(ex,m):
    if (ex,m) in C: return C[ex,m]
    p=next((q for q in [R+e+'/mesh/'+m+'.glb' for e in [ex]+[x for v in EX.values() for x in v]] if os.path.exists(q)),None)
    if not p: C[ex,m]=[]; return []
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); B=28+n; ac=j['accessors']; bv=j['bufferViews']
    def g(a,dt,c): v=bv[ac[a]['bufferView']]; return np.frombuffer(b,dt,ac[a]['count']*c,B+v.get('byteOffset',0)+ac[a].get('byteOffset',0)).reshape(-1,c)
    L=[]
    for me in j['meshes']:
        for p in me['primitives']: t={5125:'<u4',5123:'<u2'}[ac[p['indices']]['componentType']]; L.append((j['materials'][p['material']]['name'] if 'material' in p else '-',g(p['attributes']['POSITION'],'<f4',3).astype(float),g(p['indices'],t,1).reshape(-1,3).astype(int)))
    C[ex,m]=L; return L
def scene(w):
    r=[]
    for ex in EX[w]:
        for i in json.load(open(R+ex+'/scene.json',encoding='utf8'))['inst']:
            if 'x' in i: continue
            b=bounds(ex,i['m']);
            if b is None: continue
            t=np.array(i['t'],float); M=t[:9].reshape(3,3); s=np.array(i.get('s',[1,1,1]),float)*np.ones(3); lo,hi=b[0]*s,b[1]*s; c=((lo+hi)/2)@M+t[9:12]; q=np.linalg.norm((hi-lo)/2); r.append((ex,i['m'],M,t[9:12],s,c,q))
    return r
def ray(S,o,d,top=8):
    d=d/np.linalg.norm(d); H=[]
    for ex,m,M,t,s,c,q in S:
        v=c-o; k=v@d
        if k<-q or v@v-k*k>q*q: continue
        for name,P,T in glb(ex,m):
            W=(P*s)@M+t; a,b,e=W[T[:,0]],W[T[:,1]],W[T[:,2]]; e1=b-a; e2=e-a; h=np.cross(d,e2); dt=(e1*h).sum(1); ok=abs(dt)>1e-14; f=np.where(ok,1/np.where(ok,dt,1),0); z=o-a; u=f*(z*h).sum(1); Q=np.cross(z,e1); w=f*(Q@d); L=f*(e2*Q).sum(1); y=ok&(u>=0)&(w>=0)&(u+w<=1)&(L>0.01)
            for i in np.where(y)[0]: H.append((round(float(L[i])*100),m,name,'front' if dt[i]<0 else 'back',t.round(2).tolist(),ex))
    H.sort(key=lambda a:a[0]); return H[:top]
if __name__=='__main__':
    A=sys.argv[1:]; w=A.pop(0); U=lambda a:np.array([a[0],a[2],a[1]])/100
    if A[0]=='pos':
        x,y,z,yaw=map(float,A[1:5]); A=A[5:]; r=np.radians(yaw); D=np.array([np.cos(r),np.sin(r),0.]); E=np.array([x,y,z+65.])+np.array([-np.sin(r),np.cos(r),0.])*35-D*448.4; T=E+D*400
    else: E=np.array(list(map(float,A[:3]))); T=np.array(list(map(float,A[3:6]))); A=A[6:]
    f=(T-E)/np.linalg.norm(T-E); r=np.cross([0,0,1.],f); r/=np.linalg.norm(r); u=np.cross(f,r); k=np.tan(np.radians(35)); S=scene(w)
    for i in range(0,len(A),2):
        a,b=float(A[i]),float(A[i+1]); d=f+r*((a-.5)*2*k)+u*((.5-b)*2*k*9/16); print('at',a,b)
        for h in ray(S,U(E),U(d)): print('   ',*h)
