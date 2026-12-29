import json,os,io,re
from multiprocessing import Pool
from PIL import Image
E='E:/DemonsSouls/source/nexus_ue/export_bol/char/'
def role(n):
    b=re.sub(r'_[0-9a-f]{8}$','',n)
    for s,r in(('_msk_nml','mud_normal'),('_mud_nml','mud_normal'),('_dmg_nml','damage_normal'),('_dmgl_col','damage_color'),('_fuzz_alpha','fuzz'),('_alpha','alpha'),('_trns','translucency'),('_col','color'),('_rgb','color'),('_nml','normal'),('_rgh','roughness'),('_ems','emissive'),('_msk','masks')):
        if b.endswith(s): return 'shared_'+r if b.startswith(('whitenoise','charring','soulform','default')) else r
    return 'wrinkle_normal' if 'wrinkle' in b else 'other'
def one(p):
    f='E:/DemonsSouls/data/textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'; n=os.path.basename(f)[:-4]
    try:
        b=bytearray(open(f,'rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128])
        im=Image.open(io.BytesIO(bytes(b))); im.load(); md=im.mode
        if md not in('RGB','RGBA','L'): im=im.convert('RGB')
        if im.mode=='RGBA' and im.getextrema()[3]==(255,255): im=im.convert('RGB')
        im.save(E+'tex/'+n+'.png',compress_level=1); return p,n,im.size,im.getextrema() if im.mode!='L' else (im.getextrema(),),None
    except Exception as e: return p,n,None,None,repr(e)[:90]
if __name__=='__main__':
    os.makedirs(E+'tex',exist_ok=True); m=json.load(open(E+'materials.json')); L=sorted({t if isinstance(t,str) else t['ctxr'] for v in m.values() for t in v['tex']})
    with Pool(4) as p: R={x[0]:x for x in p.map(one,L,2)}
    for v in m.values(): v['tex']=[{'ctxr':c,'png':'tex/'+R[c][1]+'.png','role':role(R[c][1]),'size':R[c][2]} for c in (t if isinstance(t,str) else t['ctxr'] for t in v['tex'])]
    json.dump(m,open(E+'materials.json','w'),indent=1); b=[x for x in R.values() if x[4]]; print('ok',len(R)-len(b),'failed',len(b),b); print([ (x[1],x[2]) for x in R.values() if 'col' in x[1] or 'head_map' in x[1]])
