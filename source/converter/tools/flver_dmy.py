import struct,numpy as np
M='E:/DemonsSouls/data/models/cp11demonssouls/dvdroot/chr/'
def bone_name(o,c):
    o=(o or '').strip(); o=o[len(c):] if o.lower().startswith(c.lower()+' ') else o
    return o.strip().replace(' ','_').lower()
def load(c):
    b=open(M+'%s/%s.flver'%(c,c),'rb').read(); v,do,dl,nd,nm,nb,ns=struct.unpack_from('<7I',b,8); D=[]
    for i in range(nd):
        o=0x80+64*i; p=struct.unpack_from('<3f',b,o); f=struct.unpack_from('<3f',b,o+16); ref,par=struct.unpack_from('<hh',b,o+28); u=struct.unpack_from('<3f',b,o+32); at=struct.unpack_from('<h',b,o+44)[0]; D.append((ref,par,at,p))
    o=0x80+64*nd+48*nm; B=[]
    for i in range(nb):
        q=o+128*i; t=struct.unpack_from('<3f',b,q); no=struct.unpack_from('<I',b,q+80)[0]; r=struct.unpack_from('<3f',b,q+16); pa,ch=struct.unpack_from('<hh',b,q+28); s=struct.unpack_from('<3f',b,q+32)
        e=no
        n=b[no:no+96].decode('utf-16-le','replace').split('\0')[0]; n=n if n.isascii() and n else b[no:b.index(b'\0',no)].decode('shift_jis','replace'); B.append((n,pa,t,r,s))
    W=[]
    for n,pa,t,r,s in B:
        cx,sx,cy,sy,cz,sz=np.cos(r[0]),np.sin(r[0]),np.cos(r[1]),np.sin(r[1]),np.cos(r[2]),np.sin(r[2])
        X=np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]]); Y=np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]]); Z=np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]])
        L=np.eye(4); L[:3,:3]=Y@Z@X; L[:3,3]=t; W.append(L if pa<0 else W[pa]@L)
    out=[]
    for ref,par,at,p in D:
        w=(W[par]@np.array([*p,1]))[:3] if par>=0 else np.array(p); out.append((ref,B[par][0] if par>=0 else '',B[at][0] if at>=0 else '',w))
    return out,{B[i][0]:W[i][:3,3] for i in range(nb)}
if __name__=='__main__':
    import sys; d,b=load(sys.argv[1]); 
    for r in sorted(d,key=lambda r:r[0])[:40]: print(r[0],r[1],'|',r[2],r[3].round(2))
    print({k:v.round(2).tolist() for k,v in b.items()})
