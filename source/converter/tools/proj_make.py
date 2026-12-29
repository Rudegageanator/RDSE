import sys,os,re,io,json
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); os.chdir(R); O=R+'export_proj/'
import bol_scene as S, b12_scene as B, bol_convert as C
from PIL import Image
P='$/weapons/projectiles/'; L={'arrow300':P+'proj_arrows/****/arrow_ordinary_000000300_68109292','arrow304':P+'proj_arrows/****/arrow_fire_000000304_c7e2087c','arrow310':P+'proj_arrows/****/arrow_ordinarythick_000000310_cdbea6fe','bottle601':P+'proj_misc/****/flaming_bottle_000000601_29b97f95','spear15005':'$/characters/c5000_phalanxhoplite/****/c5000_phalanxhoplitespear_7fcb561b'}
J={}
for n,x in L.items():
    gm,mt,al=B.model(S.res(x+'.cmdl','models')); ms,gf=B.mesh(S.res(gm,'models')); sl={a:n for a in mt}; C.glb(ms,sl,O+n+'.glb'); cm=list(mt.values())[0]; f=open(S.res(cm,'materials'),'rb').read(); T={}
    for y in [y.decode() for y in re.findall(rb'\$/[ -~]*?\.ctxr',f)]:
        k=C.nm(y); m=re.search(r'_(col|nml|rgh|alpha)(_[0-9a-f]{8})?$',k)
        if not m or m[1] in T or 'mud' in k or 'clouds' in k: continue
        b=bytearray(open('E:/DemonsSouls/data/textures_dds/'+y[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128])
        im=Image.open(io.BytesIO(bytes(b))); im.load(); im=im.convert('RGB') if im.mode!='L' else im; im.save(O+'tex/'+k+'.png',compress_level=1); T[m[1]]=k
    J[n]={'tex':T,'cmat':cm}; q=ms['pos'] if 'pos' in ms else None; print(n,T,[(min(a),max(a)) for a in zip(*[tuple(v)[:3] for v in q])] if q is not None else list(ms))
json.dump(J,open(O+'proj.json','w'),indent=1)
