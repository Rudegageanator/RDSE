import json,struct,os,sys,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; M='E:/DemonsSouls/data/models/cp11demonssouls/dvdroot/chr/'
BODY={'c5080':R+'export_m05_01/game/enemy/c5080/c5080_moves.glb','c5090':R+'export_m05_00/game/enemy/c5090/c5090_moves.glb'}
WANT={'c5080':list(range(100,126)),'c5090':[100,101,102,103]}
def flver(c):
    b=open(M+'%s/%s.flver'%(c,c),'rb').read(); v,do,dl,nd,nm,nb,ns=struct.unpack_from('<7I',b,8); D=[]
    for i in range(nd):
        o=0x80+64*i; p=struct.unpack_from('<3f',b,o); f=struct.unpack_from('<3f',b,o+16); ref,par=struct.unpack_from('<hh',b,o+28); u=struct.unpack_from('<3f',b,o+32); at=struct.unpack_from('<h',b,o+44)[0]
        D.append((ref,par,at,np.array(p),np.array(f),np.array(u)))
    o=0x80+64*nd+48*nm; B=[]
    for i in range(nb):
        q=o+128*i; t=struct.unpack_from('<3f',b,q); no=struct.unpack_from('<I',b,q+80)[0]; r=struct.unpack_from('<3f',b,q+16); pa=struct.unpack_from('<h',b,q+28)[0]
        n=b[no:no+96].decode('utf-16-le','replace').split('\0')[0]; n=n if n.isascii() and n else b[no:b.index(b'\0',no)].decode('shift_jis','replace'); B.append((n,pa,t,r))
    W=[]
    for n,pa,t,r in B:
        cx,sx,cy,sy,cz,sz=np.cos(r[0]),np.sin(r[0]),np.cos(r[1]),np.sin(r[1]),np.cos(r[2]),np.sin(r[2])
        X=np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]]); Y=np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]]); Z=np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]])
        L=np.eye(4); L[:3,:3]=Y@Z@X; L[:3,3]=t; W.append(L if pa<0 else W[pa]@L)
    return D,B,W
def joints(p):
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); N=j['nodes']; return {N[k]['name'].lower() for k in j['skins'][0]['joints']}
def ue(v,s): return [round(-float(v[0])*s,3),round(float(v[2])*s,3),round(float(v[1])*s,3)]
out={}; O=R+'NexusUE/Content/Ds/Data/dmy_hang.json'
for c,want in WANT.items():
    D,B,W=flver(c); J=joints(BODY[c]); out[c]={}
    for ref,par,at,p,f,u in D:
        if ref not in want or str(ref) in out[c]: continue
        Wp=W[par] if par>=0 else np.eye(4); w=(Wp@np.array([*p,1]))[:3]; fw=Wp[:3,:3]@f; up=Wp[:3,:3]@u
        fw/=max(np.linalg.norm(fw),1e-9); up/=max(np.linalg.norm(up),1e-9)
        k=at; chain=[]
        while k>=0:
            nm=B[k][0].lower(); q=nm.replace(c+' ','').replace(' ','_')
            hit=next((x for x in (nm,q) if x in J),None); chain.append(B[k][0])
            if hit: break
            k=B[k][1]
        bone=hit if k>=0 else 'master'
        out[c][str(ref)]=[bone]+ue(w,100)+ue(fw,1)+ue(up,1)
        print(c,ref,'follows',B[at][0] if at>=0 else '-','->',bone,'(%d up)'%(len(chain)-1),[round(x,1) for x in ue(w,100)])
    miss=[x for x in want if str(x) not in out[c]]
    if miss: print(c,'missing dummies',miss)
json.dump(out,open(O,'w'),indent=0); print('wrote',O)
