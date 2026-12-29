import json,struct,glob,os,sys,math,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; P='E:/DemonsSouls/data/other/cp11demonssouls/dvdroot/obj/%s.objbnd'
def flver(b):
    b=b[b.index(b'FLVER\0'):]; v,do,dl,nd,nm,nb,ns=struct.unpack_from('<7I',b,8); D=[]
    for i in range(nd):
        o=0x80+64*i; D.append((*struct.unpack_from('<hh',b,o+28),np.array(struct.unpack_from('<3f',b,o)),np.array(struct.unpack_from('<3f',b,o+16))))
    o=0x80+64*nd+48*nm; W=[]; B=[]
    for i in range(nb):
        q=o+128*i; t=struct.unpack_from('<3f',b,q); no=struct.unpack_from('<I',b,q+80)[0]; r=struct.unpack_from('<3f',b,q+16); pa=struct.unpack_from('<h',b,q+28)[0]
        n=b[no:no+96].decode('utf-16-le','replace').split('\0')[0]; n=n if n and n.isascii() else b[no:b.index(b'\0',no)].decode('shift_jis','replace')
        cx,sx,cy,sy,cz,sz=np.cos(r[0]),np.sin(r[0]),np.cos(r[1]),np.sin(r[1]),np.cos(r[2]),np.sin(r[2])
        X=np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]]); Y=np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]]); Z=np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]])
        L=np.eye(4); L[:3,:3]=Y@Z@X; L[:3,3]=t; W.append(L if pa<0 else W[pa]@L); B.append(n)
    return D,B,W
if __name__=='__main__':
    who=sys.argv[1]; O=json.load(open(R+'NexusUE/Content/Ds/Data/objects.json',encoding='utf8')); EV=json.load(open(R+'NexusUE/Content/Ds/Data/ev.json',encoding='utf8')); out=[]
    for n in sorted({o['n'] for l in EV['levels'].values() for o in l['obj']}):
        if not os.path.exists(P%n[:5]): continue
        try: D,B,W=flver(open(P%n[:5],'rb').read())
        except Exception as e: print(n,'not read:',e); continue
        mk=(O.get(n) or {}).get('marks',{}); best={}
        for ref,par,p,f in D:
            M=W[par] if 0<=par<len(W) else np.eye(4); w=(M@np.array([*p,1]))[:3]; fw=M[:3,:3]@f; at=np.array([-w[0],w[2],w[1]])*100
            d=float(np.linalg.norm(np.array(mk[str(ref)][:3])-at)) if str(ref) in mk else 0
            if ref not in best or d<best[ref][0]-1e-3: best[ref]=(d,B[par] if 0<=par<len(B) else '-',at,math.degrees(math.atan2(fw[2],-fw[0])))
        for ref,(d,bn,at,yaw) in sorted(best.items()): out.append('%s %d %s %.2f %.2f %.2f %.2f'%(n,ref,bn.replace(' ','_') if bn and bn.isascii() and bn.isprintable() else '-',*at,yaw))
    d=R+'out/next/%s/src/Content/Ds/Data/'%who; os.makedirs(d,exist_ok=True); open(d+'objdmy.txt','w',newline='\n',encoding='utf8').write('\n'.join(out)+'\n'); print(len(out),'points of',len({x.split()[0] for x in out}),'things')
