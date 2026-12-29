import struct,os,json,glob
from PIL import Image; Image.MAX_IMAGE_PIXELS=None
import numpy as np
U='E:/DemonsSouls/data/other/ui/textures/'; X='E:/DemonsSouls/data/textures_dds/ui/textures/'; O='E:/DemonsSouls/source/nexus_ue/export_bol/ui/'
A={'global':(U+'_ps5/global.ctal',X+'_ps5/_ps5/global_pages.dds'),'cc':(U+'charactercreator/_ps5/charcreator.ctal',X+'charactercreator/_ps5/_ps5/charcreator_pages.dds')}
def ctal(f):
    b=open(f,'rb').read(); i=b.index(b'.ctxr')+5; c=struct.unpack_from('<I',b,i)[0]
    return [(lambda v:(v[0],v[1:9],v[9]))(struct.unpack_from('<I8fI',b,i+4+40*k)) for k in range(c)]
def pages(f):
    b=open(f,'rb').read(); h,w=struct.unpack_from('<II',b,12); n=struct.unpack_from('<I',b,140)[0]; mips=max(1,struct.unpack_from('<I',b,28)[0]); st=(len(b)-148)//n
    return [np.frombuffer(b,'u1',w*h*4,148+st*i).reshape(h,w,4) for i in range(n)],w,h
def sprites(k):
    P,w,h=pages(A[k][1]); R={}
    for hs,uv,pg in ctal(A[k][0]):
        x=[round(v*w,2) for v in uv[0::2]]; y=[round(v*h,2) for v in uv[1::2]]; r=(pg,min(x),min(y),max(x),max(y))
        o=('%d%d'%(x[0]>x[2],y[0]>y[2]))+('r' if x[0]!=x[1] else ''); R.setdefault(r,[]).append(('%08x'%hs,o))
    return P,R
if __name__=='__main__':
    for k in A:
        P,R=sprites(k); D=O+'atlas_'+k+'/'; os.makedirs(D,exist_ok=True); J=[]
        for i,(r,v) in enumerate(sorted(R.items())):
            pg,a,b,c,d=r; im=P[pg][int(b):int(d+.99),int(a):int(c+.99)]; n='%s_%03d'%(k,i); Image.fromarray(im.copy(),'RGBA').save(D+n+'.png'); J.append(dict(file=n+'.png',page=pg,rect=r[1:],size=[im.shape[1],im.shape[0]],names=v))
        json.dump(J,open(O+'atlas_%s.json'%k,'w'),indent=0); print(k,len(P),'pages',len(J),'sprites',[ (j['page'],) for j in J[:1]])
        os.makedirs('E:/DemonsSouls/source/nexus_ue/shots/ui',exist_ok=True)
        for i,p in enumerate(P):
            im=Image.fromarray(p.copy(),'RGBA'); bg=Image.new('RGBA',im.size,(70,40,90,255)); bg.alpha_composite(im); bg.convert('RGB').resize((im.size[0]//2,im.size[1]//2)).save('E:/DemonsSouls/source/nexus_ue/shots/ui/page_%s_%d.png'%(k,i))
