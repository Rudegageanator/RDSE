import struct,sys,os,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cmsh
M='E:/DemonsSouls/data/models/'
def read(path):
    r=cmsh.read(path); b=open(path,'rb').read(); i=b.find(b'0SOP'); base=r['base']; nv=len(r['pos'])
    for k in range(struct.unpack_from('<H',b,base)[0]):
        o=i+24*k; tag=b[o:o+4][::-1]; fmt=struct.unpack_from('<H',b,o+4)[0]; off,size=struct.unpack_from('<QQ',b,o+8)
        if tag==b'BONI':
            dt={5:'u1',11:'<u2'}[fmt]
            if size!=nv*4*np.dtype(dt).itemsize: raise ValueError('BONI size')
            r['bi']=np.frombuffer(b,dt,nv*4,base+off).reshape(nv,4).astype(int)
        if tag==b'BONW':
            if fmt!=4 or size!=nv*4: raise ValueError('BONW format')
            r['bw']=np.frombuffer(b,'u1',nv*4,base+off).reshape(nv,4).astype(int)
    return r
def slots(cmdl):
    s=[x.decode() for x in re.findall(rb'[ -~]{4,}',open(cmdl,'rb').read())]; out={}; cur=None
    for x in s:
        m=re.search(r'\$/[ -~]*?\.cmat',x)
        if m and cur: out[cur]=m.group(0); cur=None
        elif x.endswith(';'): cur=x[:-1].lstrip('! ').strip()
    return out
if __name__=='__main__':
    import char_skel as K
    k=K.load()
    for p in sys.argv[1:]:
        m=read(M+p); u=np.unique(m['bi'][m['bw']>0]); s=m['bw'].sum(1)
        print(os.path.basename(p),len(m['pos']),'verts',len(m['idx'])//3,'tris weight sums',np.unique(s),'bones',len(u),[k['name'][i] for i in u][:70])
        print('   subs',[(x[0],x[2]//3) for x in m['subs']],'bbox',m['pos'].min(0).round(2),m['pos'].max(0).round(2))
        w=K.world(K.mats(k['scale'],k['quat'],k['trans']),k['parent'])[:,:3,3]
        d=np.linalg.norm(m['pos']-w[m['bi'][np.arange(len(s)),m['bw'].argmax(1)]],axis=1); print('   vertex to main bone: median %.3f max %.3f m'%(np.median(d),d.max()))
