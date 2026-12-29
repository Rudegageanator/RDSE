import struct,sys
import numpy as np
class Unknown(Exception): pass
S2=np.sqrt(.5); PERM=np.array([(3,1,2,0),(0,3,2,1),(0,1,3,2),(0,1,2,3)]); U=np.uint64
def qmul(a,b):
    ax,ay,az,aw=np.moveaxis(a,-1,0); bx,by,bz,bw=np.moveaxis(b,-1,0)
    return np.stack([aw*bx+ax*bw+ay*bz-az*by,aw*by-ax*bz+ay*bw+az*bx,aw*bz+ax*by-ay*bx+az*bw,aw*bw-ax*bx-ay*by-az*bz],-1)
def qexp(v):
    s=(v*v).sum(-1); k=1+s*(-.1666666716+s*(.0083230548-s*.00018759677)); c=1+s*(-.5+s*(.0415747985-s*.0012921074))
    return np.concatenate([v*k[...,None],c[...,None]],-1)
def small3(x,y,z,p):
    h=np.stack([x,y,z,np.sqrt(np.maximum(0,1-x*x-y*y-z*z))],-1); return np.take_along_axis(h,np.broadcast_to(PERM[p],h.shape),-1)
def f32(u): return (u&U(0xffffffff)).astype('<u4').view('<f4').astype(float)
def field(raw,at,n):
    n=np.asarray(n); at=np.asarray(at); sh=np.clip(64-at-n,0,63).astype(U); return np.where(n>0,(raw>>sh)&((U(1)<<n.astype(U))-U(1)),U(0))
def load(path):
    s=open(path,'rb').read()
    if s[:4]!=b'\x04\x01CA': raise Unknown('magic '+s[:4].hex())
    nf=struct.unpack_from('<H',s,0x0e)[0]; fps=struct.unpack_from('<f',s,0x1c)[0]; e=0x30; first=struct.unpack_from('<I',s,0x30)[0]; T=[]; Fl=[]; segs=[]
    while e+16<=first:
        o,z,nt,nfl,fd,st=struct.unpack_from('<IHBBII',s,e)
        if z or not(nt or nfl) or not 0<o<len(s) or nt>128 or nfl>128: break
        segs.append((o,nt,nfl,fd,st)); e+=16
    w=lambda p:struct.unpack_from('<H',s,p)[0]
    for o,nt,nfl,fd,st in segs:
        P=np.full((nf,nt*12+12),np.nan); fl=np.full((nf,nfl),np.nan); cov=np.zeros((nt+1,3),int); ptr=lambda p:o+(w(p)&~3); idx=lambda p,n:np.frombuffer(s,'<u2',n,p).astype(int); p=o; items=None; raw=None
        def put(sl,val,width):
            if (sl%48+4*width>48).any() or (sl//48>nt).any() or ((sl//48==nt)&(sl!=nt*48)).any(): raise Unknown('slot')
            for k in range(width): P[:,sl//4+k]=val[:,:,k]
            np.add.at(cov,(sl//48,sl%48//16),1)
        while s[p]:
            op=s[p]; nx=p+2+2*s[p+1]; c=w(p+2); n=c&0x7ff; wide=c>>15
            if 0x15<=op<=0x19:
                q=ptr(p+6); sl=idx(q,n); d=q+2*((n+7)&~7)
                if op==0x15: put(sl,np.frombuffer(s,'<f4',n*3,d).reshape(1,n,3),3)
                elif op==0x16: put(sl,np.frombuffer(s,'<f2',n*3,d).reshape(1,n,3),3)
                elif op==0x17: put(sl,np.frombuffer(s,'<f4',n*4,d).reshape(1,n,4),4)
                elif op==0x18:
                    v=np.frombuffer(s,'<u2',n*3,d).reshape(n,3).astype(np.int64); v=v[:,0]|v[:,1]<<16|v[:,2]<<32
                    put(sl,small3((v>>32)*(2*S2/65535)-S2,((v>>17)&32767)*(2*S2/32767)-S2,((v>>2)&32767)*(2*S2/32767)-S2,v&3)[None],4)
                else: fl[:,sl//4]=np.frombuffer(s,'<f4',n,d)
            elif op in(0x0b,0x0c):
                q=ptr(p+6); bits=np.frombuffer(s,'u1',n,q).astype(int) if wide else np.full(n,s[q]); stride=w(p+12); base=fd+w(p+10); at=np.concatenate([[0],np.cumsum(bits)[:-1]]) if n else np.zeros(0,int)
                if stride!=st or bits.sum()>stride*8: raise Unknown('stride')
                b=np.zeros((nf,stride+24),'u1'); L=[s[base+f*stride:base+(f+1)*stride] for f in range(nf)]; b[:,:stride]=np.frombuffer(b''.join(x.ljust(stride,b'\0') for x in L),'u1').reshape(nf,stride)
                def words(bit):
                    y=bit>>3; r=(bit&7).astype(U); h=np.zeros((nf,len(bit)),U)
                    for k in range(8): h=h<<U(8)|b[:,y+k].astype(U)
                    return h<<r|(b[:,y+8].astype(U)>>(U(8)-r))
                if op==0x0b:
                    if w(p+8): raise Unknown('0x0b dest')
                    raw=words(at); items=np.full((nf,n,4),np.nan)
                    for k in np.where((bits==96)|(bits==128))[0]:
                        m=bits[k]//32; W=words(at[k]+32*np.arange(m))>>U(32); items[:,k,:m]=f32(W)[:,::-1]
                else:
                    if ((bits!=0)&(bits!=32)).any(): raise Unknown('0x0c widths')
                    fdst=w(p+8); fit=np.where(bits>0,f32(words(at)>>U(32)),0)
            elif op==0x11:
                if w(p+8)!=fdst: raise Unknown('0x11 source')
                sl=idx(ptr(p+6),n); g=sl<nfl*4; fl[:,sl[g]//4]=fit[:,:n][:,g]
            elif op==0x1a:
                i0=w(p+8)//32; r=raw[:,i0:i0+n]
                for k,x in enumerate((16,32,48)): items[:,i0:i0+n,k]=((r>>U(x))&U(0xffff)).astype('<u2').view('<f2')
                items[:,i0:i0+n,3]=0
            elif op==0x1b:
                q=ptr(p+6); i0=w(p+8)//32; none=items is None
                if none: raw=np.zeros((nf,i0+n),U); items=np.full((nf,i0+n,4),np.nan)
                R=np.frombuffer(s,'<u8',n*2,q).reshape(n,2); L_,H=R[:,0],R[:,1]
                E=np.stack([f32((L_>>U(33))&U(0x7ffffe00)),f32((L_>>U(11))&U(0x7ffffc00)),f32((L_<<U(10))&U(0x7ffffc00))],-1); M=np.stack([f32((H>>U(32))&U(0xfffffc00)),f32((H>>U(10))&U(0xfffff800)),f32(H<<U(11))],-1)
                B=np.frombuffer(s,'u1',4*n if wide else 4,q+16*n).reshape(-1,4).astype(int); B=np.broadcast_to(B,(n,4)); a,bb,d=B[:,0]&63,B[:,1]&63,B[:,3]&63
                if ((B[:,2]&63)!=a+bb).any() or (none and (a+bb+d).any()): raise Unknown('widths')
                r=raw[:,i0:i0+n]; t=np.stack([field(r,0,a),field(r,a,bb),field(r,a+bb,d)],-1).astype(float)*E+M; F=np.stack([B[:,0]>>6,B[:,1]>>6,B[:,3]>>6],-1)
                for k in np.where(F.any(1))[0]:
                    for j in range(3):
                        if F[k,j] and k: t[:,k,j]+=t[:,k-1,F[k,j]-1]
                items[:,i0:i0+n,:3]=t; items[:,i0:i0+n,3]=0
            elif op==0x1c:
                q=ptr(p+6); i0=w(p+8)//32; B=np.broadcast_to(np.frombuffer(s,'u1',4*n if wide else 4,q).reshape(-1,4).astype(int),(n,4)); a,bb,cum,d=B.T; r=raw[:,i0:i0+n]
                x,y,z=[field(r,g,h).astype(float)*2*S2/2.**h-S2 for g,h in((0*a,a),(a,bb),(cum,d))]; items[:,i0:i0+n]=small3(x,y,z,field(r,cum+d,0*a+2).astype(int))
            elif op in(0x1d,0x1e):
                q=ptr(p+6); i0=w(p+8)//32; E=qexp(items[:,i0:i0+n,:3])
                if op==0x1d: r=np.frombuffer(s,'<i2',8*((n+1)//2),q).reshape(-1,4,2).transpose(0,2,1).reshape(-1,4)[:n]/32768.; E=qmul(r[None],E)
                else: r=np.frombuffer(s,'<i2',8*n,q).reshape(n,4,2)/32768.; E=qmul(qmul(r[None,:,:,0],E),r[None,:,:,1])
                items[:,i0:i0+n]=E
            elif op in(0x0f,0x10):
                i0=w(p+8)//32; k=3 if op==0x0f else 4
                if items is None: raise Unknown('no packed items')
                put(idx(ptr(p+6),n),items[:,i0:i0+n,:k],k)
            else: raise Unknown('op 0x%02x'%op)
            p=nx
        if nt and (cov[:nt]!=1).any(): raise Unknown('track channels not each written once')
        T.append(P[:,:nt*12].reshape(nf,nt,12)); Fl.append(fl)
    T=np.concatenate(T,1); Fl=np.concatenate(Fl,1)
    if not np.isfinite(T[:,:,[0,1,2,4,5,6,7]]).all(): raise Unknown('values left unset')
    return dict(n=nf,fps=fps,scale=T[:,:,:3],quat=T[:,:,4:8],trans=T[:,:,8:11],floats=Fl)
if __name__=='__main__':
    sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import char_anim as A,glob,time,random
    L=sys.argv[2:] or sorted(glob.glob('E:/DemonsSouls/data/animations/characters/c*/**/*.cani',recursive=True)); random.seed(4); L=random.sample(L,min(len(L),int(sys.argv[1]) if sys.argv[1].isdigit() else 40)); told=tnew=0; bad=0; W=0
    for f in L:
        t=time.time(); a=eo=None
        try: a=A.load(f)
        except Exception as x: eo=repr(x)
        told+=time.time()-t; t=time.time(); b=en=None
        try: b=load(f)
        except Exception as x: en=repr(x)
        tnew+=time.time()-t
        if (a is None)!=(b is None): bad+=1; print(f.split('/')[-1],'old',eo,'new',en); continue
        if a is None: continue
        d=max(np.abs(a[k]-b[k]).max() if a[k].size else 0 for k in('scale','quat','trans','floats')); W=max(W,d)
        if not d<1e-5: bad+=1; print(f[-60:],{k:float(np.abs(a[k]-b[k]).max()) for k in('scale','quat','trans','floats') if a[k].size})
    print(len(L),'clips, different',bad,'largest difference',W,'old %.1f s new %.1f s'%(told,tnew))
