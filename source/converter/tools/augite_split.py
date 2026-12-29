import json,struct,numpy as np
E='E:/DemonsSouls/source/nexus_ue/export_bol/augite/'
f=open(E+'augite.glb','rb').read(); n=struct.unpack('<I',f[12:16])[0]; J=json.loads(f[20:20+n]); B=f[20+n+8:]
T={5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}; W={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
def acc(i):
    a=J['accessors'][i]; v=J['bufferViews'][a['bufferView']]; c=W[a['type']]; return np.frombuffer(B,T[a['componentType']],a['count']*c,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,c)
p=J['meshes'][0]['primitives'][0]; A={k:acc(v) for k,v in p['attributes'].items()}; I=acc(p['indices']).reshape(-1,3).astype('i8')
JN=A['JOINTS_0'][np.arange(len(A['JOINTS_0'])),A['WEIGHTS_0'].argmax(1)]
names=[J['nodes'][q]['name'] for q in J['skins'][0]['joints']]; bone=np.array([names[q] for q in JN]); print({k:int((bone==k).sum()) for k in set(bone)})
W['MAT4']=16; ib=acc(J['skins'][0]['inverseBindMatrices']); R={n:[float(x) for x in np.linalg.inv(ib[i].reshape(4,4).T.astype('f8'))[:3,3]] for i,n in enumerate(names)}
def write(out,v,nm,tg,uv,ix):
    bufs=[]; views=[]; accs=[]; off=0
    def add(d,ct,ty,tgt,mm=False):
        nonlocal off
        b=d.tobytes(); b+=b'\0'*(-len(b)%4); views.append(dict(buffer=0,byteOffset=off,byteLength=len(b),target=tgt)); a=dict(bufferView=len(views)-1,componentType=ct,count=len(d) if ty!='SCALAR' else d.size,type=ty)
        if mm: a['min']=[float(x) for x in d.min(0)]; a['max']=[float(x) for x in d.max(0)]
        accs.append(a); bufs.append(b); off+=len(b); return len(accs)-1
    at=dict(POSITION=add(v.astype('<f4'),5126,'VEC3',34962,True),NORMAL=add(nm.astype('<f4'),5126,'VEC3',34962),TANGENT=add(tg.astype('<f4'),5126,'VEC4',34962),TEXCOORD_0=add(uv.astype('<f4'),5126,'VEC2',34962)); ii=add(ix.astype('<u4').reshape(-1),5125,'SCALAR',34963)
    name=out.split('/')[-1][:-4]; j=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0])],nodes=[dict(mesh=0,name=name)],meshes=[dict(name=name,primitives=[dict(attributes=at,indices=ii,material=0)])],materials=[dict(name='augite')],accessors=accs,bufferViews=views,buffers=[dict(byteLength=off)])
    js=json.dumps(j,separators=(',',':')).encode(); js+=b' '*(-len(js)%4); bb=b''.join(bufs); open(out,'wb').write(struct.pack('<III',0x46546c67,2,12+8+len(js)+8+len(bb))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(bb),0x004e4942)+bb)
tb=np.where((bone[I]=='augite_04').sum(1)>=2,2,np.where((bone[I]=='augite_03').sum(1)>=2,1,0)); tot=0
for k,(nm,o) in enumerate((('hook',[0,0,0]),('link',R['augite_03']),('stone',R['augite_04']))):
    t=I[tb==k]; u,inv=np.unique(t,return_inverse=True); v=A['POSITION'][u]-np.array(o,'f4'); write(E+'SM_augite_%s.glb'%nm,v,A['NORMAL'][u],A['TANGENT'][u],A['TEXCOORD_0'][u],inv.reshape(-1,3)); tot+=len(t)
    print(nm,'pivot',o,len(u),'corners',len(t),'triangles, box m',v.min(0).round(3),v.max(0).round(3),'middle',v.mean(0).round(4))
print('triangles',tot,'of',len(I))
