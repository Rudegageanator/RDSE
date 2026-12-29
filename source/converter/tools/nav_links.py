import sys,os,struct,numpy as np; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd
from map_data import sections,nm
D='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'; O=os.environ.get('OUT',D).rstrip('/')+'/'
W={'Boletaria':('m02',4,0),'Latria':('m04',3,0),'Nexus':('m01',1,480),'Stonefang':('m06',3,0),'Storms':('m03',4,0),'Tutorial':('m08',2,0),'Valley':('m05',3,0)}; out=[]
for w,(m0,n,off) in W.items():
    b=open(D+'nav_%s.bin'%w,'rb').read(); nv,nt=struct.unpack_from('<ii',b,0); P=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3).astype(float); T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6); C=P[T[:,:3]].mean(1); hit=[]
    for i in range(n):
        m='%s_%02d_00_00'%(m0,i); f0='E:/DemonsSouls/data/collision/cp11demonssouls/dvdroot/map/%s/%s.nvmbnd'%(m,m)
        if not os.path.exists(f0): continue
        B=bnd(f0); b,S=sections(m); used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7]:struct.unpack_from('<6f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}
        for k,f in B.items():
            if k[:7] not in used: continue
            q=used[k[:7]]; h=struct.unpack_from('<9I',f,0); v=np.frombuffer(f,'<f4',h[1]*3,h[4]).reshape(-1,3).astype(float); t=np.frombuffer(f,'<i4',h[2]*7,h[6]).reshape(-1,7)
            if not len(v): continue
            if any(abs(x)>1e-4 for x in q): a=np.radians(q[4]); v=np.stack([v[:,0]*np.cos(a)+v[:,2]*np.sin(a),v[:,1],-v[:,0]*np.sin(a)+v[:,2]*np.cos(a)],1)+np.array(q[:3])
            p=np.stack([-v[:,0]*100,v[:,2]*100,(v[:,1]-off)*100],1)
            for x in t[(t[:,6].astype(np.int64)&0x10000000)!=0]:
                d=np.linalg.norm(C-p[x[:3]].mean(0),axis=1); j=int(np.argmin(d)); assert d[j]<2,(w,m,k,d[j]); hit.append(j)
    if hit: out.append('%s %s'%(w,' '.join(map(str,sorted(set(hit)))))); H=np.array([np.ptp(P[T[j,:3],2]) for j in hit]); print(w,len(set(hit)),'drops, height cm p10/50/90',np.percentile(H,[10,50,90]).round())
open(O+'navlink.txt','w',newline='\n').write('\n'.join(out)+'\n')
