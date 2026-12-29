import struct,os,sys
import numpy as np
A='E:/DemonsSouls/data/animations/characters/c0000_main/animation/'
PERM=[(3,1,2,0),(0,3,2,1),(0,1,3,2),(0,1,2,3)]
S2=np.sqrt(.5)
def qmul(a,b):
    ax,ay,az,aw=np.moveaxis(np.asarray(a,float),-1,0); bx,by,bz,bw=np.moveaxis(np.asarray(b,float),-1,0)
    return np.stack([aw*bx+ax*bw+ay*bz-az*by,aw*by-ax*bz+ay*bw+az*bx,aw*bz+ax*by-ay*bx+az*bw,aw*bw-ax*bx-ay*by-az*bz],-1)
def qexp(v):
    s=(v*v).sum(-1); 
    k=1+s*(-.1666666716+s*(.0083230548-s*.00018759677)); c=1+s*(-.5+s*(.0415747985-s*.0012921074))
    return np.concatenate([v*k[...,None],c[...,None]],-1)
f32=lambda u:struct.unpack('<f',struct.pack('<I',u&0xffffffff))[0]
def ranges(b):
    L,H=struct.unpack('<2Q',b)
    e=[f32((L>>33)&0x7ffffe00),f32((L>>11)&0x7ffffc00),f32((L<<10)&0x7ffffc00)]
    m=[f32((H>>32)&0xfffffc00),f32((H>>10)&0xfffff800),f32((H<<11)&0xffffffff)]
    return e,m
def quat48(b):
    v=int.from_bytes(b,'little'); x,y,z=(v>>32)*(2*S2/65535)-S2,((v>>17)&32767)*(2*S2/32767)-S2,((v>>2)&32767)*(2*S2/32767)-S2
    q=(x,y,z,max(0,1-x*x-y*y-z*z)**.5); return [q[k] for k in PERM[v&3]]
class Unknown(Exception): pass
def load(path):
    s=open(path if os.path.isabs(path) else A+path,'rb').read()
    if s[:4]!=b'\x04\x01CA': raise Unknown('magic '+s[:4].hex())
    nf=struct.unpack_from('<H',s,0x0e)[0]; fps=struct.unpack_from('<f',s,0x1c)[0]
    segs=[]; e=0x30; first=struct.unpack_from('<I',s,0x30)[0]
    T=[];Fl=[]; seen=set()
    while e+16<=first:
        o,z,nt,nfl,fd,st=struct.unpack_from('<IHBBII',s,e)
        if z or not(nt or nfl) or not 0<o<len(s) : break
        if nt>128 or nfl>128: break
        segs.append((o,nt,nfl,fd,st)); e+=16
    for o,nt,nfl,fd,st in segs:
        pose=np.full((nf,nt,12),np.nan); fl=np.full((nf,nfl),np.nan); cov=np.zeros((nt,3),int)
        w=lambda p:struct.unpack_from('<H',s,p)[0]
        ptr=lambda p:o+(w(p)&~3)
        def idx(p,n): return np.frombuffer(s,'<u2',n,p)
        p=o; items=None
        def put(sl,val,width):
            if sl==nt*48: return
            if sl%48+4*width>48 or sl//48>=nt: raise Unknown('slot %d'%sl)
            pose[:,sl//48,sl%48//4:sl%48//4+width]=val; cov[sl//48,sl%48//16]+=1
        for lst in (0,):
            while s[p]:
                op=s[p]; nx=p+2+2*s[p+1]; c=w(p+2); n=c&0x7ff; seen.add(op)
                if 0x15<=op<=0x19:
                    q=ptr(p+6); ii=idx(q,n); d=q+2*((n+7)&~7)
                    for k,sl in enumerate(ii):
                        sl=int(sl)
                        if op==0x15: put(sl,struct.unpack_from('<3f',s,d+12*k),3)
                        elif op==0x16: put(sl,struct.unpack_from('<3e',s,d+6*k),3)
                        elif op==0x17: put(sl,struct.unpack_from('<4f',s,d+16*k),4)
                        elif op==0x18: put(sl,quat48(s[d+6*k:d+6*k+6]),4)
                        else: fl[:,sl//4]=struct.unpack_from('<f',s,d+4*k)[0]
                elif op==0x0b:
                    q=ptr(p+6); bits=[s[q+(k if c>>15 else 0)] for k in range(n)]
                    if w(p+8): raise Unknown('0x0b dest %d'%w(p+8))
                    stride=w(p+12)
                    if stride!=st: raise Unknown('stride')
                    raw=[]; base=fd+w(p+10)
                    for f in range(nf):
                        a=base+f*stride; v=int.from_bytes(s[a:a+stride],'big')<<64; tot=stride*8+64; pos=0; r=[]
                        for bt in bits: r.append((v>>(tot-pos-64))&0xffffffffffffffff); pos+=bt
                        raw.append(r)
                    if sum(bits)>stride*8: raise Unknown('bits %d > %d'%(sum(bits),stride*8))
                    items=np.full((nf,n,4),np.nan); at=0
                    for k,bt in enumerate(bits):
                        if bt in(96,128):
                            for f in range(nf): v=int.from_bytes(s[base+f*stride:base+f*stride+stride],'big')>>(stride*8-at-bt)&((1<<bt)-1); items[f,k,:bt//32]=struct.unpack('<%df'%(bt//32),v.to_bytes(bt//8,'little'))
                        at+=bt
                elif op==0x0c:
                    q=ptr(p+6); bits=[s[q+(k if c>>15 else 0)] for k in range(n)]; stride=w(p+12); base=fd+w(p+10); fdst=w(p+8)
                    if stride!=st or any(b not in(0,32) for b in bits): raise Unknown('0x0c widths')
                    fit=np.zeros((nf,n))
                    for f in range(nf):
                        a=base+f*stride; pos=0
                        for k,bt in enumerate(bits):
                            if bt: fit[f,k]=struct.unpack_from('>f',s,a+pos//8)[0]
                            pos+=bt
                elif op==0x11:
                    if w(p+8)!=fdst: raise Unknown('0x11 source')
                    for k,sl in enumerate(idx(ptr(p+6),n)):
                        if sl<nfl*4: fl[:,sl//4]=fit[:,k]
                elif op==0x1a:
                    i0=w(p+8)//32
                    if items is None: raise Unknown('no packed items')
                    for k in range(n):
                        items[:,i0+k,:3]=[[struct.unpack('<e',struct.pack('<H',(raw[f][i0+k]>>x)&0xffff))[0] for x in(16,32,48)] for f in range(nf)]; items[:,i0+k,3]=0
                elif op==0x1b:
                    q=ptr(p+6); i0=w(p+8)//32; wt=q+16*n; prev=np.zeros((nf,3))
                    if items is None: raw=[[0]*(i0+n)]*nf; items=np.full((nf,i0+n,4),np.nan); nobits=True
                    else: nobits=False
                    for k in range(n):
                        E,M=ranges(s[q+16*k:q+16*k+16]); b0,b1,cum,b3=s[wt+(4*k if c>>15 else 0):][:4]
                        a,b,d=b0&63,b1&63,b3&63
                        if cum&63!=a+b or (nobits and a+b+d): raise Unknown('widths')
                        out=np.zeros((nf,3))
                        for f in range(nf):
                            v=raw[f][i0+k]; t=((v>>(64-a)) if a else 0,((v>>(64-a-b))&((1<<b)-1)),((v>>(64-a-b-d))&((1<<d)-1)))
                            for j in range(3): out[f,j]=t[j]*E[j]+M[j]
                        for j,fg in enumerate((b0>>6,b1>>6,b3>>6)):
                            if fg: out[:,j]+=prev[:,fg-1]
                        items[:,i0+k,:3]=out; items[:,i0+k,3]=0; prev=out
                elif op==0x1c:
                    q=ptr(p+6); i0=w(p+8)//32
                    for k in range(n):
                        a,b,cum,d=s[q+(4*k if c>>15 else 0):][:4]
                        for f in range(nf):
                            v=raw[f][i0+k]; x=(v>>(64-a))*2*S2/2**a-S2; y=((v>>(64-a-b))&((1<<b)-1))*2*S2/2**b-S2; z=((v>>(64-cum-d))&((1<<d)-1))*2*S2/2**d-S2
                            h=(x,y,z,max(0,1-x*x-y*y-z*z)**.5); pm=PERM[(v>>(62-cum-d))&3]; items[f,i0+k]=[h[j] for j in pm]
                elif op in(0x1d,0x1e):
                    q=ptr(p+6); i0=w(p+8)//32
                    for k in range(n):
                        E=qexp(items[:,i0+k,:3])
                        if op==0x1d:
                            r=np.frombuffer(s,'<i2',8,q+16*(k//2)).reshape(4,2)[:,k%2]/32768.; E=qmul(r,E)
                        else:
                            r=np.frombuffer(s,'<i2',8,q+16*k).reshape(4,2)/32768.; E=qmul(qmul(r[:,0],E),r[:,1])
                        items[:,i0+k]=E
                elif op in(0x0f,0x10):
                    i0=w(p+8)//32
                    if items is None: raise Unknown('no packed items')
                    for k,sl in enumerate(idx(ptr(p+6),n)): put(int(sl),items[:,i0+k,:3] if op==0x0f else items[:,i0+k],3 if op==0x0f else 4)
                else: raise Unknown('op 0x%02x'%op)
                p=nx
        if nt and (cov!=1).any(): raise Unknown('track channels not each written once: %d'%(cov!=1).sum())
        T.append(pose); Fl.append(fl)
    T=np.concatenate(T,1); Fl=np.concatenate([x for x in Fl],1)
    if not np.isfinite(T[:,:,[0,1,2,4,5,6,7,8,9,10]]).all() or not np.isfinite(Fl).all(): raise Unknown('values left unset')
    return dict(n=nf,fps=fps,scale=T[:,:,:3],quat=T[:,:,4:8],trans=T[:,:,8:11],floats=Fl,ops=seen,
                hdr=struct.unpack_from('<2H f f f',s,0x20),tail=s[-16:].hex())
if __name__=='__main__':
    sys.path.insert(0,os.path.dirname(__file__)); import char_skel as K
    k=K.load()
    for f in sys.argv[1:]:
        a=load(f); q=a['quat']; nrm=np.linalg.norm(q,axis=2)
        print(f,a['n'],'frames',a['fps'],'fps tracks',q.shape[1],a['floats'].shape[1],a['hdr'],[hex(x) for x in sorted(a['ops'])])
        print('  quat norm',nrm.min(),nrm.max(),'nan',np.isnan(q).sum(),np.isnan(a['trans']).sum())
        d=np.diff(q*np.sign((q*q[:1]).sum(2,keepdims=True)),axis=0); st=np.minimum(np.linalg.norm(np.diff(q,axis=0),axis=2),np.linalg.norm(q[1:]+q[:-1],axis=2)); print('  largest frame-to-frame quat step',st.max(),k['name'][st.max(0).argmax()])
        w=K.world(K.mats(a['scale'],q,a['trans']),k['parent'])
        for b in 'bone_root master pelvis head l_foot r_foot'.split():
            i=k['name'].index(b); print('  ',b,np.round(w[[0,a['n']//4,a['n']//2,-1],i,:3,3],2).tolist())
