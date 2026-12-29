import sys,os,re,io,json
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); os.chdir(R); O=R+'export_fxm/'
import bol_scene as S, b12_scene as B, bol_convert as C
from PIL import Image
D='E:/DemonsSouls/data/models/particles/environment/'; import glob
L={re.sub(r'_[0-9a-f]{8}$','',os.path.basename(x)[:-5]):'$/particles/environment/'+x.replace(chr(92),'/')[len(D):-5].replace('/_cmn/','/****/') for p in('debris/models/_cmn/ceramic_shard_0*.cmdl','debris/models/_cmn/debris_brick01*.cmdl','fire/m02/_cmn/wood_frag_0*.cmdl','foliage/models/_cmn/sharp_grass01*.cmdl','foliage/models/_cmn/vfx_bol_ivy_leaves0*.cmdl','water/models/_cmn/vfx_stew_*.cmdl','water/models/_cmn/vfx_watersplash*.cmdl','water/models/_cmn/vfx_shiningwatersplash_geom*.cmdl','debris/models/_cmn/ice_shard_0*.cmdl','debris/models/_cmn/snow_shard_0*.cmdl','debris/models/_cmn/vfx_debris_rocks_01*.cmdl') for x in glob.glob(D+p)}
J={}
for n,x in L.items():
    gm,mt,al=B.model(S.res(x+'.cmdl','models')); ms,gf=B.mesh(S.res(gm,'models')); sl={a:n for a in mt}; C.glb(ms,sl,O+n+'.glb'); cm=list(mt.values())[0]; f=open(S.res(cm,'materials'),'rb').read(); T={}; print('   MAT',cm,[y.decode() for y in re.findall(rb'\$/[ -~]*?\.(?:ctxr|csdr)',f)][:9])
    for y in [y.decode() for y in re.findall(rb'\$/[ -~]*?\.ctxr',f)]:
        k=C.nm(y); m=re.search(r'_(col|nml|rgh|alpha)(_[0-9a-f]{8})?$',k)
        if not m or m[1] in T or 'mud' in k or 'clouds' in k: continue
        b=bytearray(open('E:/DemonsSouls/data/textures_dds/'+y[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128])
        im=Image.open(io.BytesIO(bytes(b))); im.load(); im=im.convert('RGB') if im.mode!='L' else im; im.save(O+'tex/'+k+'.png',compress_level=1); T[m[1]]=k
    J[n]={'tex':T}; q=ms['pos'] if 'pos' in ms else None; print(n,T,[(min(a),max(a)) for a in zip(*[tuple(v)[:3] for v in q])] if q is not None else list(ms))
json.dump(J,open(O+'proj.json','w'),indent=1)
