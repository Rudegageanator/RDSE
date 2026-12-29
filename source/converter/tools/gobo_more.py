import sys,os,glob,struct
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import gobo_export as G
from PIL import Image
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_light/gobo/'
for k in open(R+'out/gn.txt').read().split():
    if os.path.exists(OUT+k+'.png'): continue
    f=[x for x in glob.glob('E:/DemonsSouls/data/textures_dds/**/'+k+'.dds',recursive=True)]
    if not f: print('NO FILE',k); continue
    b=open(f[0],'rb').read(200); fmt=struct.unpack_from('<I',b,128)[0]; G.dds_path=lambda g:f[0]
    try: P=G.point_picture(k) if k.endswith('_cubegobo') else G.spot_picture(k)
    except Exception as e: print('ERR',k,fmt,struct.unpack_from('<II',b,12),len(open(f[0],'rb').read()),e); continue
    Image.fromarray(P).save(OUT+k+'.png'); print(k,fmt,P.shape,P.reshape(-1,3).mean(0).round(1))
