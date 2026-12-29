import sys,os,re,struct,collections
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; G='E:/DemonsSouls/data/'
WORLD={'boletaria':'Boletaria','shrineofstorms':'Storms','toweroflatria':'Latria','valleyofdefilement':'Valley','stonefang':'Stonefang','nexus':'Nexus'}; OFF={'Nexus':480.}
def files():
    return {f.split('_og_')[0]:os.path.join(d,f).replace('\\','/') for d,_,fs in os.walk(G+'other') for f in fs if f.endswith('_og_collision.cgpr') and f.split('_og_')[0] in WORLD}
def world(k,f):
    import lt_dump as L, cmsh; L.CUT=300; A=[]; Z=[]; no=collections.Counter(); n=collections.Counter(); w=WORLD[k]; had={}
    for x in L.B.tree(f):
        for c in x.c:
            v=L.comp(c)
            if v[1]!='Mesh' or not isinstance(v[2],dict): continue
            q=v[2].get('#6c75775a') or {}; p=v[2].get('Collision'); z=q.get('#d9531c06')
            if not p or z is None: continue
            if isinstance(z,str): z=int(z[1:],16); z-=(z>>31)<<32
            m=G+'models'+p[1:].replace('/****/','/_cmn/').replace('.ccol','.cmsh')
            if m not in had:
                try: M=cmsh.read(m); had[m]=(np.asarray(M['pos'],float),np.asarray(M['idx']).reshape(-1,3))
                except Exception as e: had[m]=None; no[repr(e)[:60]]+=1
            if had[m] is None: continue
            P,I=had[m]; t,s=L.B.xform(x); T=np.array(t,float); X=((P*np.array(s,float))@T[:9].reshape(3,3)+T[9:12])[:,[0,2,1]]*100; X[:,2]-=OFF.get(w,0)*100; Q=X[I]
            N=np.cross(Q[:,1]-Q[:,0],Q[:,2]-Q[:,0]); u=np.abs(N[:,2])>.3*np.maximum(np.linalg.norm(N,axis=1),1e-9); A.append(Q[u].reshape(-1,9)); Z.append(np.full(int(u.sum()),z)); n[int(z)]+=int(u.sum())
    A=np.concatenate(A).astype('<f4'); Z=np.concatenate(Z).astype('<i4'); os.makedirs(D,exist_ok=True); open(D+'region_%s.bin'%w,'wb').write(struct.pack('<i',len(A))+A.tobytes()+Z.tobytes()); return w,len(A),dict(n),dict(no)
def main():
    H=os.path.dirname(os.path.abspath(__file__))
    for q in(os.path.join(H,'..','out'),os.path.join(H,'..','tools')):
        if q not in sys.path: sys.path.append(q)
    F=files(); assert len(F)==len(WORLD),'collision files missing: %s'%sorted(set(WORLD)-set(F))
    for k,f in sorted(F.items()):
        r=world(k,f); print(*r); assert r[1]>200 and (r[0]=='Nexus' or sum(z>0 for z in r[2])>=5),'areas of %s cannot be read'%r[0]
if __name__=='__main__':
    H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H]; import ds_region; ds_region.main()
