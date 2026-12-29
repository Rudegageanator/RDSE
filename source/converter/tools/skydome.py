import sys,os,re,json,struct,glob,functools
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[p for p in(R+'tools',R+'out') if p not in sys.path]
import numpy as np
D='E:/DemonsSouls/data/'
WHERE={'m02_00':'sky/_cmn/sky_boletarian_01.cgpr','m08_00':'worlds/m08_00_00_00/_cmn/m08_00_everywhere.cgpr','m08_01':'worlds/m08_01_00_00/_cmn/m08_01_everywhere.cgpr','m08_02':'worlds/m08_02_00_00/_cmn/m08_02_everywhere.cgpr'}
KEY={'sky_boletarian_01_col':'bol','sky_tut_boletarian_01_col':'tut'}
def tree(p): import brk_props as P; return P,P.tree(D+'other/scripts/'+p)
@functools.lru_cache(None)
def picture(pic,mip=4):
    import bc6h
    b=open(glob.glob(D+'textures_dds/sky/*/textures/_ps5/'+pic+'.dds')[0],'rb').read(); h,w=struct.unpack_from('<II',b,12); o=148
    for i in range(mip): o+=max(4,w>>i)*max(4,h>>i)
    W,H=w>>mip,h>>mip; T=np.zeros((H,W,3),'f4')
    for y in range(H//4):
        for x in range(W//4): T[y*4:y*4+4,x*4:x*4+4]=bc6h.block(b[o:o+16]).reshape(4,4,3); o+=16
    return T
@functools.lru_cache(None)
def dome(lev):
    if lev not in WHERE: return None
    import bol_scene as S, b12_scene as B, cmsh, lt_sky as SK
    P,T=tree(WHERE[lev])
    for x in T:
        m=re.search(rb'\$/sky/[ -~]*?/(sky_base_[0-9a-f]+)\.cmdl',b''.join(c.b[c.o:c.e] for c in x.c))
        if not m: continue
        t,s=P.xform(x); g,mt,_=B.model(S.res(m[0].decode(),'models')); c=open(S.res(next(iter(mt.values())),'materials'),'rb').read(); pic=re.search(rb'/([\w-]+)\.ctxr',c)[1].decode(); i=c.rfind(b'.ctxr'); K=struct.unpack_from('<f',c,i+9+16)[0]; AX=(t[0],t[2])
        M=cmsh.read(S.res(g,'models')); MP,MU,MI=M['pos'],M['uv0'],M['idx'].reshape(-1,3); Q=picture(pic); H,W=Q.shape[:2]
        def nits(yaw,el):
            y,e=np.radians(yaw),np.radians(el); d=np.array([np.cos(y)*np.cos(e),np.sin(e),np.sin(y)*np.cos(e)]); uv=SK.ray(MP,MU,MI,np.array([d[0]*AX[0]+d[2]*AX[1],d[1],-d[0]*AX[1]+d[2]*AX[0]]))
            return np.full(3,np.nan) if uv is None else Q[int(uv[1]*H)%H,int(uv[0]*W)%W]*K
        el=np.arange(0,90,5); ya=np.arange(-180,180,10); G=np.array([[nits(y,e) for y in ya] for e in el]); w=np.cos(np.radians(el))[:,None]*np.ones(len(ya)); ok=~np.isnan(G[...,0])
        return dict(key=KEY.get(pic,pic),picture=pic,nits=float(K),axis=AX,mean=[round(float(v),4) for v in Q.reshape(-1,3).mean(0)],up=[float(v) for v in np.nansum(G*w[...,None],(0,1))/w[ok].sum()])
def strength(lev):
    import lt_vol as V; V.WORLD.setdefault('m08_02',['worlds/m08_02_00_00/**/*.cgpr']); A=[v for v in V.volumes('m02' if lev[:3]=='m02' else lev) if not v['fl']&1 and not v['fl']&4 and not v['cutscene']]
    m=max(A,key=lambda v:v['size'][0]*v['size'][1]*v['size'][2] if v['size'][0]<9e3 else 0)['set'].get('SkyProperties') or {}; return float(m.get('Intensity',1.) if m.get('EnableOverride') else 1.)
@functools.lru_cache(None)
def sun(lev):
    import lt_dump as L
    for x in L.B.tree(D+'other/scripts/'+WHERE[lev]):
        for c in x.c:
            a,b,v=L.comp(c)
            if a=='Light' and b=='Sun': return v,L.B.xform(x)[1]
@functools.lru_cache(None)
def cloud(lev,own=False):
    v,s=sun(lev if own or lev in WHERE else 'm02_00'); g=v.get('GoboTexture') or ''; soft='soft' in g
    if not own: v,s=sun('m02_00' if soft else 'm08_00'); g=v['GoboTexture']
    return line(g,v.get('#10305470') or 0,s[0]*100)
def line(g,drift,size):
    import gobo_export as GE
    return '%s %.4g %g %g'%('soft' if 'soft' in g else 'hard',mean(g),drift,size)
@functools.lru_cache(None)
def mean(g):
    from PIL import Image
    import io; b=bytearray(open(D+'textures_dds/'+g[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read()); srgb=b[128] in(29,72,75,78,91,99); b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128]); w=struct.unpack_from('<I',b,16)[0]; F=[bytes(b)]
    if g.endswith('cubegobo.ctxr'): h=bytearray(b[:148]); struct.pack_into('<I',h,136,0); struct.pack_into('<I',h,112,0); struct.pack_into('<I',h,28,1); n=(len(b)-148)//6; F=[bytes(h)+bytes(b[148+i*n:148+i*n+(w//4)**2*8]) for i in range(6)]
    a=np.array([np.asarray(Image.open(io.BytesIO(f)).convert('RGB'),float)[...,0] for f in F])/255
    if srgb: a=np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
    if len(F)==1: return float(a.mean())
    u=(np.arange(w)+.5)/w*2-1; q=1/(1+u[:,None]**2+u[None]**2)**1.5; return float((a*q).sum()/(6*q.sum()))
if __name__=='__main__':
    for l in WHERE: print(l,dome(l),strength(l),'|',cloud(l),'|',cloud(l,True))
