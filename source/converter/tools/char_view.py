import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, char_skel as K, char_anim as A, char_mesh as C, cmsh
from PIL import Image,ImageDraw
P='parts/m_8010_fluted_armor/_cmn/'
KNIGHT=[P+x+'.cmsh' for x in ('bd_m_8010_fluted','am_m_8010_fluted','lg_m_8010_fluted','hd_m_8010_fluted','m8010_fluted_scarf_cloth_display','m8010_fluted_bag_cloth_display','m8010_fluted_leatherfaulds_cloth_display','m8010_fluted_pelviscloth_cloth_display')]
BODY=['parts/m_base/_cmn/%s_m_base.cmsh'%x for x in('bd','am','lg')]+['parts/heads/_cmn/fc_m_0000_head.cmsh']
SWORD=('weapons/wp_a_0201_longsword/_cmn/wp_a_0201_longsword_instalod0.cmsh','r_weapon'); SHIELD=('weapons/wp_a_1510_knightsshield/_cmn/wp_a_1510_knightsshield_instalod0.cmsh','l_shield')
SK=K.load(); IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1
BIND=K.world(K.mats(SK['scale'],SK['quat'],SK['trans']),SK['parent'])
def body(parts,weapons=(SWORD,SHIELD)):
    pos=[];bi=[];bw=[];tri=[];col=[];o=0
    pal=[(.75,.75,.8),(.7,.7,.78),(.65,.68,.78),(.82,.82,.86),(.7,.35,.3),(.6,.45,.3),(.55,.4,.3),(.45,.4,.5),(.9,.85,.6),(.6,.7,.9)]
    L=[(C.read(C.M+p),None) for p in parts]+[(cmsh.read(C.M+p),SK['name'].index(b)) for p,b in weapons]
    for n,(m,b) in enumerate(L):
        v=np.c_[m['pos'],np.ones(len(m['pos']))].astype(float)
        if b is None: B=m['bi'];W=m['bw']/255.
        else: v=v@BIND[b].T; B=np.full((len(v),4),b);W=np.tile([1.,0,0,0],(len(v),1))
        pos.append(v);bi.append(B);bw.append(W);tri.append(m['idx'].reshape(-1,3).astype(int)+o);o+=len(v); col.append(np.tile(pal[n%10],(len(tri[-1]),1)))
    return [np.concatenate(x) for x in(pos,bi,bw,tri,col)]
def skin(b,w):
    S=w@IB; v=np.zeros((len(b[0]),4))
    for k in range(4): v+=np.einsum('nij,nj->ni',S[b[1][:,k]],b[0])*b[2][:,k:k+1]
    return v[:,:3]
BC=np.array([(a,c,1-a-c) for a in np.arange(.06,1,.17) for c in np.arange(.06,1,.17) if a+c<1])
def draw(v,tri,col,yaw,size,span,center):
    c,s=np.cos(yaw),np.sin(yaw); r=(v-center)@np.array([[c,0,-s],[0,1,0],[s,0,c]]).T
    t=r[tri]; n=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]); n/=np.linalg.norm(n,axis=1)[:,None]+1e-12
    sh=(.35+.65*abs(n@np.array([.4,.6,.7])))[:,None]*col
    p=np.einsum('bk,tkj->tbj',BC,t).reshape(-1,3); q=np.repeat(sh,len(BC),0); f=size/span
    x=(size/2+p[:,0]*f).astype(int); y=(size/2-p[:,1]*f).astype(int); ok=(x>=0)&(x<size)&(y>=0)&(y<size); x,y,z,q=x[ok],y[ok],p[ok,2],q[ok]
    o=np.argsort(z); im=np.full((size,size,3),.16); gy=int(size/2+center[1]*f)
    if 0<=gy<size: im[gy]=(.4,.3,.2)
    im[y[o],x[o]]=q[o]; return im
def worlds(a): return K.world(K.mats(a['scale'],a['quat'],a['trans']),SK['parent'])
def sheet(path,rows,size=250,cols=9,mesh=None):
    b=mesh; im=Image.new('RGB',(size*cols,(size+16)*len(rows))); d=ImageDraw.Draw(im)
    for r,(lab,a,yaw,follow) in enumerate(rows):
        n=1 if a is None else a['n']; W=BIND[None] if a is None else worlds(a); fr=np.linspace(0,n-1,min(cols,n)).round().astype(int)
        for k,f in enumerate(fr):
            c=W[f,0,:3,3].copy() if follow else np.zeros(3); c[1]=.95
            g=draw(skin(b,W[f]),b[3],b[4],yaw,size,2.5,c); im.paste(Image.fromarray((np.clip(g,0,1)*255).astype('uint8')),(k*size,r*(size+16)+16))
        d.text((4,r*(size+16)+2),'%s  frames %s'%(lab,fr.tolist()),fill=(255,255,255))
    im.save(path); print(path)
if __name__=='__main__':
    b=body(KNIGHT); S='shots/char/'
    print('bind pose: worst vertex error %.6f m'%abs(skin(b,BIND)-b[0][:,:3]).max())
    R=lambda n:A.load('a00/_cmn/a00_%04d.cani'%n)
    sheet(S+'bind_idle.png',[('bind, front',None,0,1),('bind, back',None,np.pi,1),('idle front (faces -z)',R(0),np.pi,1)],360,4,b)
    sheet(S+'roll.png',[('RollF a00_0700 side',R(700),np.pi/2,1),('RollB a00_0701 side',R(701),np.pi/2,1),('RollL a00_0702 front',R(702),np.pi,1),('RollR a00_0703 front',R(703),np.pi,1)],230,11,b)
