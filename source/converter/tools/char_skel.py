import struct,os
import numpy as np
D='E:/DemonsSouls/data/animations/characters/c0000_main/_cmn/c0000_main.cskl'
def qmat(q):
    x,y,z,w=np.moveaxis(np.asarray(q,float),-1,0)
    return np.stack([np.stack([1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],-1),
                     np.stack([2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],-1),
                     np.stack([2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)],-1)],-2)
def mats(s,q,t):
    q=np.asarray(q,float); m=np.zeros(q.shape[:-1]+(4,4)); m[...,:3,:3]=qmat(q)*np.asarray(s)[...,None,:]
    m[...,:3,3]=t; m[...,3,3]=1; return m
def world(loc,parent):
    w=np.empty_like(loc)
    for i,p in enumerate(parent): w[...,i,:,:]=loc[...,i,:,:] if p<0 else w[...,p,:,:]@loc[...,i,:,:]
    return w
def load(p=D):
    b=open(p,'rb').read(); n=struct.unpack_from('<H',b,16)[0]
    ol,_,oi=struct.unpack_from('<3I',b,0x20)
    L=np.frombuffer(b,'<f4',n*12,ol).reshape(n,12).astype(float)
    IB=np.frombuffer(b,'<f4',n*12,oi).reshape(n,3,4).astype(float)
    i=b.index(b'|bone_root\0')
    path=[x.decode() for x in b[i:].split(b'\0')[:n]]
    ix={x:k for k,x in enumerate(path)}
    par=[ix.get(x.rsplit('|',1)[0],-1) for x in path]
    return dict(n=n,path=path,name=[x.rsplit('|',1)[1] for x in path],parent=par,scale=L[:,:3],quat=L[:,4:8],trans=L[:,8:11],ibm=IB,raw=b)
if __name__=='__main__':
    k=load(); print(k['n'],'bones; parents before children',all(p<i for i,p in enumerate(k['parent'])))
    print('roots',[k['name'][i] for i,p in enumerate(k['parent']) if p<0],'unique leaf names',len(set(k['name'])))
    w=world(mats(k['scale'],k['quat'],k['trans']),k['parent'])
    ib=np.zeros((k['n'],4,4)); ib[:,:3]=k['ibm']; ib[:,3,3]=1
    e=abs(w@ib-np.eye(4)).max((1,2)); print('max |world*inversebind - I|',e.max(),(e>1e-3).sum())
    for x in 'master pelvis l_foot head l_hand r_weapon l_shield'.split():
        if x in k['name']: print(x,k['name'].index(x),np.round(w[k['name'].index(x),:3,3],3))
