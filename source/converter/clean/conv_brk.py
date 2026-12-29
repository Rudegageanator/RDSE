import os,sys,re,json,glob,struct; H_=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H_,os.path.join(H_,'..','tools')]
import numpy as np, conv_body as B
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'NexusUE/Content/Clean/'
def read(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); d=b[28+n:]
    def acc(i):
        a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; t={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]; k={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        return np.frombuffer(d,t,a['count']*k,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,k)
    return j,acc
class Sk:
    def __init__(s,j):
        J=j['skins'][0]['joints']; up={c:i for i,x in enumerate(j['nodes']) for c in x.get('children',())}; deep=lambda i: 0 if up.get(i) not in J else 1+deep(up[i]); s.J=sorted(J,key=lambda i:(deep(i),J.index(i))); at={n:i for i,n in enumerate(s.J)}
        s.N=[j['nodes'][i]['name'] for i in s.J]; s.P=[at.get(up.get(i),-1) for i in s.J]; g=lambda k,z: np.array([j['nodes'][i].get(k,z) for i in s.J],float); s.t=g('translation',[0,0,0]); s.q=g('rotation',[0,0,0,1]); s.s=g('scale',[1,1,1]); s.ix={n:i for i,n in enumerate(s.N)}; s.at=[at[i] for i in J]
    def close(s,c):
        c=set(c)
        for i in list(c):
            while s.P[i]>=0 and s.P[i] not in c: i=s.P[i]; c.add(i)
        return sorted(c)
def one(f):
    n=os.path.basename(f)[:-4]; j,acc=read(f); sk=Sk(j); P=[]; sl=[]
    for q in j['meshes'][0]['primitives']:
        A=q['attributes']; pos=acc(A['POSITION']); no=acc(A['NORMAL']); ta=acc(A['TANGENT']); uv=acc(A['TEXCOORD_0']); w=acc(A['WEIGHTS_0']); w=(w*255+.5).astype(int) if w.dtype.kind=='f' else w.astype(int); bi=np.array(sk.at)[acc(A['JOINTS_0']).astype(int)]; mt=j['materials'][q['material']]['name']; ix=acc(q['indices']).reshape(-1).astype(np.uint32)
        P.append((dict(pos=pos,idx=ix,subs=[('m',0,len(ix),None)],bi=bi,bw=np.clip(w,0,255),uv0=uv,qut=np.zeros(len(pos),'u4')),{'m':mt},None,(pos,no,ta[:,:3],-ta[:,3]))); sl.append(mt)
    B.mname=lambda c: c; B.O=OUT; return B.write('brk__'+n,sk,[('SK_'+n,list(range(len(sk.N))),sorted(set(sl)),[(None,P)],None)],[],quiet=True)
def safe(f):
    try: return one(f)['faults']
    except Exception as e: return [(os.path.basename(f),repr(e)[:140])]
if __name__=='__main__':
    L={}
    for p in('export_bol/brk/*.glb','export_tut/brk/*.glb','export_void/tut/*/brk/*.glb','export_b12/game/brk/*.glb','export_m0*/game/brk/*.glb'):
        for f in sorted(glob.glob(R+p)): L.setdefault(os.path.basename(f).lower(),f)
    os.makedirs(OUT,exist_ok=True); bad=[x for f in L.values() for x in safe(f)]; print('broken copies',len(L),'faults',len(bad),bad[:5])
