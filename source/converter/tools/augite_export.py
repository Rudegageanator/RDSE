import sys,os,re,json,struct,io,shutil; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, char_skel as K, char_mesh as C, char_export as X, char_tex as TX, enemy_export as EX, cgpr
from PIL import Image
OUT='E:/DemonsSouls/source/nexus_ue/export_bol/augite/'; D='E:/DemonsSouls/data/'; CM='$/parts/augite_of_souls/****/augite_of_souls.cmdl'
SCR=D+'other/scripts/cp11/characters/_cmn/c0000_main_localplayer.cgpr'; B=['augite_01','augite_02','augite_03','augite_04']
os.makedirs(OUT+'tex',exist_ok=True); os.makedirs(OUT+'gobo',exist_ok=True)
N=X.N; W=K.world(K.mats(X.SK['scale'],X.SK['quat'],X.SK['trans']),X.PAR)
def H(s):
    r=0x811c9dc5
    for c in s.encode(): r=((r^c)*0x01000193)&0xffffffff
    return struct.pack('<I',r)
def flds(q):
    n=struct.unpack_from('<H',q)[0]; p=2; o={}
    for _ in range(n): h=q[p:p+4]; z,k=cgpr.varint(q,p+4); o[h]=q[k:k+z]; p=k+z
    return o
b=open(SCR,'rb').read(); CO,EN,_=cgpr.entities(b)
def part(e,name):
    for i in next(x for x in EN if x[0]==e)[2]:
        h,p,z=CO[i]; h=bytes.fromhex(h) if isinstance(h,str) else h
        if h==H(name): q=b[p:p+z]; n,k=cgpr.varint(q,4); return flds(q[k:k+n])
def fl(q): v=struct.unpack('<%df'%(len(q)//4),q); return [round(x,6) for x in v] if len(v)>1 else round(v[0],6)
def transform(e): return fl(flds(part(e,'RequiredGameComponent')[H('BaseProperties')])[H('Transform')])
def uev(v,s=1): return [round(float(x)*s,4) for x in (v[0],v[2],v[1])]
def ueq(q): return [round(float(x),6) for x in (-q[0],-q[2],-q[1],q[3])]
def quat(R):
    w=max(0,1+R[0,0]+R[1,1]+R[2,2])**.5/2; x=max(0,1+R[0,0]-R[1,1]-R[2,2])**.5/2; y=max(0,1-R[0,0]+R[1,1]-R[2,2])**.5/2; z=max(0,1-R[0,0]-R[1,1]+R[2,2])**.5/2
    return np.array([np.copysign(x,R[2,1]-R[1,2]),np.copysign(y,R[0,2]-R[2,0]),np.copysign(z,R[1,0]-R[0,1]),w])
def rel(t,bone):
    return (np.linalg.inv(W[N.index(bone)])@np.r_[t,1])[:3]
def R_(v,src='READ',**k): return dict(value=v,source=src,**k)
f=EX.resolve(CM); m=C.read(f[:-5]+'_lod0.cmsh'); sl=EX.slotfix(C.slots(f),[s[0] for s in m['subs']]); m['bi']=np.where(m['bw']>0,m['bi'],0); bad=np.zeros(len(m['pos']),bool)
keep={N.index(x) for x in B+['playerLight']}
for i in list(keep):
    while X.PAR[i]>=0: i=X.PAR[i]; keep.add(i)
keep=sorted(keep); X.build(OUT+'augite.glb',[('augite',m,sl,bad)],keep); print('bones',[N[i] for i in keep],'vertices',len(m['pos']),'triangles',len(m['idx'])//3)
mt,L=EX.mat_files({k:v for k,v in X.MATS.items()},OUT); T={}
for p in sorted(L):
    p,n,sz,err=EX.tex((p,OUT)); assert not err,(p,err); dx=open(D+'textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read(129)[128]
    T[p]=dict(ctxr=p,png='tex/'+n+'.png',size=sz,role=TX.role(n) if 'augite' in n else 'shared_'+TX.role(n).replace('shared_',''),srgb=dx in(29,72,75,78,91,99),dxgi=dx)
GD=D+'textures_dds/textures/lighting/gobos/_ps5/player_light_test_gobo_01_cubegobo.dds'; g=open(GD,'rb').read(); shutil.copyfile(GD,OUT+'gobo/'+os.path.basename(GD))
h=bytearray(g[:148]); h[128]=71; struct.pack_into('<I',h,136,0); struct.pack_into('<I',h,112,0); struct.pack_into('<I',h,28,1); n=(len(g)-148)//6; F=[]
for i,s in enumerate(('px','nx','py','ny','pz','nz')):
    im=Image.open(io.BytesIO(bytes(h)+g[148+i*n:148+i*n+8192])).convert('RGB'); im.save(OUT+'gobo/gobo_%s.png'%s); F.append(np.asarray(im).astype(float))
lin=lambda c:np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4); FL=lin(np.array(F)/255)
u=(np.arange(128)+.5)/64-1; om=1/(1+u[:,None]**2+u[None]**2)**1.5; gm=float((FL.mean(3)*om).sum()/(6*om.sum())); gx=float(FL.max())
v_,u_=np.mgrid[0:256,0:512]; az=((u_+.5)/512-.5)*2*np.pi; po=(v_+.5)/256*np.pi; d=np.stack([np.sin(po)*np.cos(az),np.cos(po),np.sin(po)*np.sin(az)],-1); a=abs(d); ax=a.argmax(-1); LL=np.zeros((256,512,3)); x,y,z=d[...,0],d[...,1],d[...,2]
for k,(c,s,t,M) in enumerate([((ax==0)&(x>0),-z,-y,a[...,0]),((ax==0)&(x<=0),z,-y,a[...,0]),((ax==1)&(y>0),x,z,a[...,1]),((ax==1)&(y<=0),x,-z,a[...,1]),((ax==2)&(z>0),x,-y,a[...,2]),((ax==2)&(z<=0),-x,-y,a[...,2])]):
    LL[c]=F[k][np.clip(((t/M+1)*64).astype(int),0,127),np.clip(((s/M+1)*64).astype(int),0,127)][c]
Image.fromarray(LL.round().astype('u1')).save(OUT+'gobo/T_augite_gobo_longlat.png')
c=open(D+'materials/parts/augite_of_souls/materials/_cmn/obj_augite_of_souls.cmat','rb').read(); k=c.rfind(b'.ctxr')+5; n=struct.unpack_from('<I',c,k)[0]; cb=c[k+4:k+4+n]; p=k+4+n
PN='globalfxfadeout_centerpos alpha_blend_value alpha_transition_value globalfxfadeout_dynamicenable globalfxfadeout_radius_inner globalfxfadeout_radius_outer blood_blend_value scorched_blend_value fire_blend_value webbing_blend_value phantom_glow_emissive_color phantom_glow_fresnel_control phantom_glow_normal_control phantom_glow_alpha_strength phantom_glow_ao phantom_glow_blend_value'.split(); HN={H(x.upper()):x for x in PN}; PR={}
for i in range(struct.unpack_from('<I',c,p)[0]//8):
    q=c[p+4+8*i:p+12+8*i]; o,z=struct.unpack_from('<HH',q,4); PR[HN.get(q[:4],'hash_'+q[:4].hex())]=dict(offset=o,value=fl(cb[o:o+z]),source='READ' if q[:4] in HN else 'READ, name not known')
CF=lambda o:round(struct.unpack_from('<f',cb,o)[0],4)
glow=dict(strength=R_(CF(84),'READ_FROM_CODE',at='constant block +84; no name in the file'),view_power=R_(CF(80),'READ_FROM_CODE',at='+80'),texture_power=R_(CF(88),'READ_FROM_CODE',at='+88'),
  formula='emissive = pow(linear(ems.rgb), texture_power) * strength * pow(saturate(dot(pixel normal, to camera)), view_power) * global exposure factor',
  formula_source='READ_FROM_CODE: pixel shader 20baddc6b2a0163d (menu) and d92c412ee37d0e53 (player): three constants of the .cmat. The last factor is taken to be exposure (ASSUMED).',
  colour='from ems texture; no tint constant is used. Texture is sRGB, so it is linearised by the sampler BEFORE the power',unit='ASSUMED 1 unit = 1 Unreal emissive unit (cd/m2 before exposure)',flicker='none on the material: no evaluator writes to it')
MT={k:dict(cmat=v['cmat'],found=v['found'],tex=[T[t] for t in v['tex']],use=dict(color='augite_of_souls_col',normal='augite_of_souls_nml',roughness='augite_of_souls_rgh_20851699',emissive='augite_of_souls_ems'),
  channels='rgh: R roughness, G ambient occlusion, A metal (B unused); same packing as the other character materials',glow=glow,parameters=PR,constants_raw=[round(x,5) for x in struct.unpack('<%df'%(len(cb)//4),cb)],
  shared='shared_* textures are blood / fire / scorch / phantom layers; their blend values are all 0 in normal play') for k,v in mt.items()}
json.dump(MT,open(OUT+'materials.json','w'),indent=1)
print('gobo mean',gm,'max',gx)
