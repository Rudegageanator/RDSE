import struct, re
import numpy as np
COMP={2:12,16:4,6:4,4:4,7:8}
def read(path):
    b=open(path,'rb').read(); i=b.find(b'0SOP')
    if i<0: raise ValueError('no POS0')
    base=i-8; blob=struct.unpack_from('<I',b,base-4)[0]; n=struct.unpack_from('<H',b,base)[0]
    st={}
    for k in range(n):
        o=i+24*k; tag=b[o:o+4][::-1].decode(); fmt,kind=struct.unpack_from('<HH',b,o+4); off,size=struct.unpack_from('<QQ',b,o+8)
        st[tag]=(fmt,off,size)
    nv=st['POS0'][2]//12
    for t,(f,o,s) in st.items():
        if t not in('SAT_','BONI','BONW') and s!=nv*COMP.get(f,-1): raise ValueError('stream %s fmt %d size %d nv %d'%(t,f,s,nv))
    subs=[]; o=9+0
    cnt=struct.unpack_from('<I',b,9)[0]; o=13
    for k in range(cnt):
        bb=struct.unpack_from('<6f',b,o); o+=24; ln=0; sh=0
        while True:
            ln|=(b[o]&127)<<sh; sh+=7; o+=1
            if b[o-1]<128: break
        name=b[o:o+ln].decode(); o+=ln
        s,c=struct.unpack_from('<II',b,o); o+=8; subs.append((name,s,c,bb))
    io=base+blob; one,ni=struct.unpack_from('<II',b,io); io+=8
    if ni!=max(s+c for _,s,c,_ in subs): raise ValueError('index count %d'%ni)
    w=4 if nv>65536 else 2
    if len(b)-io<ni*w: raise ValueError('index size')
    idx=np.frombuffer(b,'<u%d'%w,ni,io).astype(np.uint32)
    if idx.max()!=nv-1 and idx.max()>=nv: raise ValueError('index range %d %d w%d'%(idx.max(),nv,w))
    def raw(t,dt,c): f,off,s=st[t]; return np.frombuffer(b,dt,nv*c,base+off).reshape(nv,c)
    r={'pos':raw('POS0','<f4',3),'qut':raw('QUT0','<u4',1)[:,0],'uv0':raw('TEX0','<f2',2).astype(np.float32) if 'TEX0' in st else np.zeros((nv,2),np.float32),'idx':idx,'subs':subs,'head':o,'base':base}
    r['no_uv']='TEX0' not in st
    if 'TEX1' in st: r['uv1']=raw('TEX1','<f2',2).astype(np.float32)
    return r
def frame(q):
    g=np.stack([((q>>(10*k))&1023)/1023.0*2-1 for k in range(3)],1); r=np.clip((g*g).sum(1),0,1); v=g*np.sqrt(2-r)[:,None]; w=1-r
    x,y,z=v.T
    n=np.stack([2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y)],1); t=np.stack([1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y)],1)
    return n,t,np.where((q>>30)==0,1.0,-1.0)
