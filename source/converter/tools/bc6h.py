import struct,re,sys,io,numpy as np
from PIL import Image
LAY={0:('gy4 by4 bz4 rw9:0 gw9:0 bw9:0 rx4:0 gz4 gy3:0 gx4:0 bz0 gz3:0 bx4:0 bz1 by3:0 ry4:0 bz2 rz4:0 bz3',10,(5,5,5),1,1),
1:('gy5 gz4 gz5 rw6:0 bz0 bz1 by4 gw6:0 by5 bz2 gy4 bw6:0 bz3 bz5 bz4 rx5:0 gy3:0 gx5:0 gz3:0 bx5:0 by3:0 ry5:0 rz5:0',7,(6,6,6),1,1),
2:('rw9:0 gw9:0 bw9:0 rx4:0 rw10 gy3:0 gx3:0 gw10 bz0 gz3:0 bx3:0 bw10 bz1 by3:0 ry4:0 bz2 rz4:0 bz3',11,(5,4,4),1,1),
6:('rw9:0 gw9:0 bw9:0 rx3:0 rw10 gz4 gy3:0 gx4:0 gw10 gz3:0 bx3:0 bw10 bz1 by3:0 ry3:0 bz0 bz2 rz3:0 gy4 bz3',11,(4,5,4),1,1),
10:('rw9:0 gw9:0 bw9:0 rx3:0 rw10 by4 gy3:0 gx3:0 gw10 bz0 gz3:0 bx4:0 bw10 by3:0 ry3:0 bz1 bz2 rz3:0 bz4 bz3',11,(4,4,5),1,1),
14:('rw8:0 by4 gw8:0 gy4 bw8:0 bz4 rx4:0 gz4 gy3:0 gx4:0 bz0 gz3:0 bx4:0 bz1 by3:0 ry4:0 bz2 rz4:0 bz3',9,(5,5,5),1,1),
18:('rw7:0 gz4 by4 gw7:0 bz2 gy4 bw7:0 bz3 bz4 rx5:0 gy3:0 gx4:0 bz0 gz3:0 bx4:0 bz1 by3:0 ry5:0 rz5:0',8,(6,5,5),1,1),
22:('rw7:0 bz0 by4 gw7:0 gy5 gy4 bw7:0 gz5 bz4 rx4:0 gz4 gy3:0 gx5:0 gz3:0 bx4:0 bz1 by3:0 ry4:0 bz2 rz4:0 bz3',8,(5,6,5),1,1),
26:('rw7:0 bz1 by4 gw7:0 by5 gy4 bw7:0 bz5 bz4 rx4:0 gz4 gy3:0 gx4:0 bz0 gz3:0 bx5:0 by3:0 ry4:0 bz2 rz4:0 bz3',8,(5,5,6),1,1),
30:('rw5:0 gz4 bz0 bz1 by4 gw5:0 gy5 by5 bz2 gy4 bw5:0 gz5 bz3 bz5 bz4 rx5:0 gy3:0 gx5:0 gz3:0 bx5:0 by3:0 ry5:0 rz5:0',6,(6,6,6),0,1),
3:('rw9:0 gw9:0 bw9:0 rx9:0 gx9:0 bx9:0',10,(10,10,10),0,0),7:('rw9:0 gw9:0 bw9:0 rx8:0 rw10 gx8:0 gw10 bx8:0 bw10',11,(9,9,9),1,0),
11:('rw9:0 gw9:0 bw9:0 rx7:0 rw10:11 gx7:0 gw10:11 bx7:0 bw10:11',12,(8,8,8),1,0),15:('rw9:0 gw9:0 bw9:0 rx3:0 rw10:15 gx3:0 gw10:15 bx3:0 bw10:15',16,(4,4,4),1,0)}
PRG={}
for k,(l,*r) in LAY.items():
    o=[]
    for t in l.split():
        m=re.fullmatch(r'([rgb])([wxyz])(\d+)(?::(\d+))?',t); c='rgb'.index(m[1])+3*'wxyz'.index(m[2]); a=int(m[3]); b=int(m[4]) if m[4] else a
        o+=[(c,x) for x in (range(b,a+1) if a>=b else range(b,a-1,-1))]
    PRG[k]=(o,*r)
PART=[0xCCCC,0x8888,0xEEEE,0xECC8,0xC880,0xFEEC,0xFEC8,0xEC80,0xC800,0xFFEC,0xFE80,0xE800,0xFFE8,0xFF00,0xFFF0,0xF000,0xF710,0x008E,0x7100,0x08CE,0x008C,0x7310,0x3100,0x8CCE,0x088C,0x3110,0x6666,0x366C,0x17E8,0x0FF0,0x718E,0x399C]
ANC=[15]*16+[15,2,8,2,2,8,8,15,2,8,2,2,8,8,2,2]; W3=[0,9,18,27,37,46,55,64]; W4=[0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64]
def block(b):
    v=int.from_bytes(b,'little'); m=v&3; n=2
    if m>1: m=v&31; n=5
    if m not in PRG: return np.zeros((16,3),'f4')
    o,bits,dl,tr,two=PRG[m]; e=[0]*12; v>>=n
    for c,x in o: e[c]|=(v&1)<<x; v>>=1
    if two: d=v&31; v>>=5
    ne=4 if two else 2; sx=lambda q,k:q-(1<<k) if q>>(k-1)&1 else q; E=[[0]*3 for _ in range(4)]
    for c in range(3):
        E[0][c]=e[c]
        for j in range(1,ne): E[j][c]=(e[c]+sx(e[c+3*j],dl[c]))&((1<<bits)-1) if tr else e[c+3*j]
    def uq(q): return q if bits>=15 else 0 if q==0 else 0xFFFF if q==(1<<bits)-1 else ((q<<16)+0x8000)>>bits
    E=[[uq(q) for q in r] for r in E]; R=np.empty((16,3),'u2'); ib=3 if two else 4; wt=W3 if two else W4
    for i in range(16):
        s=PART[d]>>i&1 if two else 0; k=ib-1 if i==0 or (two and i==ANC[d]) else ib; w=wt[v&((1<<k)-1)]; v>>=k
        for c in range(3): R[i,c]=((E[s*2][c]*(64-w)+E[s*2+1][c]*w+32)>>6)*31>>6
    return R.view('f2').astype('f4')
def face(b,off,n):
    I=np.zeros((n,n,3),'f4')
    for y in range(n//4):
        for x in range(n//4): I[y*4:y*4+4,x*4:x*4+4]=block(b[off:off+16]).reshape(4,4,3); off+=16
    return I
def cube(f,mip=1):
    b=open(f,'rb').read(); h,w=struct.unpack_from('<2I',b,12); M=struct.unpack_from('<I',b,28)[0]; sz=[max(1,(w>>i)+3>>2)**2*16 for i in range(M)]; return [face(b,148+k*sum(sz)+sum(sz[:mip]),w>>mip) for k in range(6)]
def look(F,D):
    x,y,z=D[...,0],D[...,1],D[...,2]; a=np.abs(D); k=np.argmax(a,-1); n=F[0].shape[0]; R=np.zeros(D.shape,'f4')
    for f,(ax,sg,u,v) in enumerate([(0,1,-z,-y),(0,-1,z,-y),(1,1,x,z),(1,-1,x,-z),(2,1,x,-y),(2,-1,-x,-y)]):
        q=(k==ax)&(np.sign(D[...,ax])==sg); m=a[...,ax][q]; i=((u[q]/m+1)/2*n).astype(int).clip(0,n-1); j=((v[q]/m+1)/2*n).astype(int).clip(0,n-1); R[q]=F[f][j,i]
    return R
def hdr(p,I):
    m=I.max(2); e=np.where(m>1e-32,np.floor(np.log2(np.maximum(m,1e-32)))+1,-128); s=np.where(m>1e-32,256/2.0**e,0); o=np.zeros(I.shape[:2]+(4,),'u1'); o[...,:3]=np.clip(I*s[...,None],0,255); o[...,3]=np.where(m>1e-32,e+128,0)
    open(p,'wb').write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n'%I.shape[:2]+o.tobytes())
if __name__=='__main__':
    for n in('default','shrine','stonefang'):
        f='E:/DemonsSouls/data/textures_dds/textures/ibl/charactercreator/_ps5/%s_ibl.dds'%n; F=cube(f)
        try:
            b=open(f,'rb').read(); z=np.asarray(Image.frombytes('RGB',(512,512),b[148:148+512*512],'bcn',(6,'BC6H'))).astype(int) if 0 else None
        except Exception as e: z=None
        H,W=512,1024; th=(np.arange(W)+.5)/W*2*np.pi; ph=(np.arange(H)+.5)/H*np.pi; T,Q=np.meshgrid(th,ph)
        X=-np.cos(T)*np.sin(Q); Y=-np.sin(T)*np.sin(Q); Z=np.cos(Q); I=look(F,np.stack([-X,Z,Y],-1)); hdr('export_bol/ibl/cc_%s.hdr'%n,I)
        g=np.clip(I/(1+I),0,1)**(1/2.2)*255; Image.fromarray(g.astype('u1')).save('out/ibl_%s.png'%n); print(n,'mean',I.mean((0,1)).round(3),'max',I.max())
        np.save('export_bol/ibl/%s_f0.npy'%n,F[0])
