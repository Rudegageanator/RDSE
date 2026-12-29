import sys,os,json,struct,numpy as np; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
from tae_data import bnd
from map_data import sections,nm
from b12_nav import join,islands,write
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; G=json.load(open(D+'game.json',encoding='utf-8'))['maps']
W={'Stonefang':('m06',3),'Latria':('m04',3),'Storms':('m03',4),'Valley':('m05',3),'Boletaria':('m02',4)}
def load(m,sign):
    f0='E:/DemonsSouls/data/collision/cp11demonssouls/dvdroot/map/%s/%s.nvmbnd'%(m,m)
    if not os.path.exists(f0): print('  no walk meshes',m); return None
    B=bnd(f0); b,S=sections(m); V=[];T=[];nv=0; mv=0
    used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7]:struct.unpack_from('<6f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}
    for k,f in B.items():
        if k[:7] not in used: continue
        q=used[k[:7]]; h=struct.unpack_from('<9I',f,0); v=np.frombuffer(f,'<f4',h[1]*3,h[4]).reshape(-1,3).astype(float); t=np.frombuffer(f,'<i4',h[2]*7,h[6]).reshape(-1,7).copy()
        if not len(v): continue
        if any(abs(x)>1e-4 for x in q): mv+=1; a=np.radians(q[4])*sign; v=np.stack([v[:,0]*np.cos(a)+v[:,2]*np.sin(a),v[:,1],-v[:,0]*np.sin(a)+v[:,2]*np.cos(a)],1)+np.array(q[:3])
        nt=len(T); t[:,:3]+=nv; t[:,3:6][t[:,3:6]>=0]+=nt; V+=v.tolist(); T+=t[:,:6].tolist(); nv+=len(v)
    V=np.array(V); print('  ',m,'meshes',len(used),'moved',mv,'tris',len(T)); return np.stack([-V[:,0]*100,V[:,2]*100,V[:,1]*100],1),np.array(T)
for w in sys.argv[1:] or ['Stonefang','Latria','Storms','Valley']:
    P=[];T=[];np_=nt=0; print(w)
    for i in range(W[w][1]):
        r=load('%s_%02d_00_00'%(W[w][0],i),1.0)
        if not r: continue
        p,t=r; t=t.copy(); t[:,:3]+=np_; t[:,3:6][t[:,3:6]>=0]+=nt; P.append(p); T.append(t); np_+=len(p); nt+=len(t)
    P=np.vstack(P); T=np.vstack(T); n=join(P,T); l=islands(T); u,c=np.unique(l,return_counts=True); X=P[T[:,:3]].mean(1)
    e=[x for x in G[w]['enemies']]; d=np.array([np.min(np.linalg.norm(X-np.array(x['pos']),axis=1)) for x in e]); bad=[(x.get('name') or x.get('m') or x.get('chr'),[round(v) for v in x['pos']],round(q)) for x,q in zip(e,d) if q>600]
    print('  ',len(P),len(T),'joined',n,'islands',sorted(c.tolist(),reverse=True)[:8],'enemies',len(e),'distance p50/p90/max',np.percentile(d,[50,90,100]).round(),'far',len(bad),bad[:6])
    if os.environ.get('LIVE')=='1': write(D+'nav_%s.bin'%w,P,T)
