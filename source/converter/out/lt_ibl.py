import sys,glob,os,re,struct,numpy as np,json
sys.path[:0]=['E:/DemonsSouls/source/nexus_ue/tools']
import bc6h
D='E:/DemonsSouls/data/textures_dds/textures/ibl/'
_i=None
def find(asset):
    global _i
    if _i is None: _i={os.path.basename(p)[:-4]:p for p in glob.glob(D+'**/*.dds',recursive=True)}
    return _i.get(os.path.basename(asset)[:-5])
def dirs(n):
    c=(np.arange(n)+.5)/n*2-1; u,v=np.meshgrid(c,c); o=np.ones_like(u); s=1/(1+u*u+v*v)**1.5
    return [np.stack(a,-1)/np.sqrt(1+u*u+v*v)[...,None] for a in((o,-v,-u),(-o,-v,u),(u,o,v),(u,-o,-v),(u,-v,o),(-u,-v,-o))],s
def stats(p,target=16):
    h,w=struct.unpack_from('<2I',open(p,'rb').read(32),12); m=0
    while w>>m>target: m+=1
    F=bc6h.cube(p,m); n=F[0].shape[0]; d,s=dirs(n); X=np.concatenate([f.reshape(-1,3) for f in F]); V=np.concatenate([a.reshape(-1,3) for a in d]); W=np.tile(s.reshape(-1),6); W=W*4*np.pi/W.sum()
    ax=np.array([[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1.]]); irr=[(X*(W*np.clip(V@a,0,None))[:,None]).sum(0)/np.pi for a in ax]
    return (X*W[:,None]).sum(0)/(4*np.pi),np.array(irr),X.max(),w
if __name__=='__main__':
    for p in ['sky/_ps5/distant_24097da5_ibl.dds','sky/_ps5/distant_boletaria_24097da5_ibl.dds','worlds/m08_00_00_00/_ps5/closelake_cdcf8e93_ibl.dds']:
        a,i,m,w=stats(D+p); print(p,w,'mean',a.round(4),'max',m,'irr/pi',i.mean(1).round(4))
