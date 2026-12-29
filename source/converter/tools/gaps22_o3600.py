import struct,json,math,numpy as np
b=open('E:/DemonsSouls/data/other/cp11demonssouls/dvdroot/obj/o3600.objbnd','rb').read(); s=b.index(b'FLVER\0'); b=b[s:]
v,do,dl,nd,nm,nb,ns=struct.unpack_from('<7I',b,8); print('flver version %x dummies %d materials %d bones %d'%(v,nd,nm,nb))
D=[]
for i in range(nd):
    o=0x80+64*i; p=struct.unpack_from('<3f',b,o); f=struct.unpack_from('<3f',b,o+16); ref,par=struct.unpack_from('<hh',b,o+28); u=struct.unpack_from('<3f',b,o+32); at=struct.unpack_from('<h',b,o+44)[0]; D.append((ref,par,at,np.array(p),np.array(f),np.array(u)))
o=0x80+64*nd+48*nm; W=[]; B=[]
for i in range(nb):
    q=o+128*i; t=struct.unpack_from('<3f',b,q); no=struct.unpack_from('<I',b,q+80)[0]; r=struct.unpack_from('<3f',b,q+16); pa=struct.unpack_from('<h',b,q+28)[0]
    n=b[no:no+64].decode('utf-16-le','replace').split('\0')[0]
    cx,sx,cy,sy,cz,sz=np.cos(r[0]),np.sin(r[0]),np.cos(r[1]),np.sin(r[1]),np.cos(r[2]),np.sin(r[2])
    X=np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]]); Y=np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]]); Z=np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]])
    L=np.eye(4); L[:3,:3]=Y@Z@X; L[:3,3]=t; W.append(L if pa<0 else W[pa]@L); B.append(n)
print('bones',B)
out={}
for ref,par,at,p,f,u in D:
    Wp=W[par] if 0<=par<len(W) else np.eye(4); w=(Wp@np.array([*p,1]))[:3]; fw=Wp[:3,:3]@f; fw=fw/max(np.linalg.norm(fw),1e-9)
    ue=[round(-float(w[0])*100,2),round(float(w[2])*100,2),round(float(w[1])*100,2)]; uf=[-fw[0],fw[2],fw[1]]
    yaw=round(math.degrees(math.atan2(uf[1],uf[0])),2); print('dummy',ref,'parent',par,'follow',at,'ue cm',ue,'forward ue',[round(x,3) for x in uf],'yaw',yaw)
    if str(ref) not in out: out[str(ref)]=ue+[yaw]
json.dump({'o3600':{'marks':out}},open('E:/DemonsSouls/source/nexus_ue/out/gaps22_o3600_marks.json','w'),indent=1)
