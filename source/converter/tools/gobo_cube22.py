import sys,os,glob,numpy as np
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import gobo_export as G
from PIL import Image
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_light/gobo/'
for f in sorted(glob.glob(OUT+'*_cubegobo.png')):
    k=os.path.basename(f)[:-4]; d=[x for x in glob.glob('E:/DemonsSouls/data/textures_dds/textures/**/'+k+'.dds',recursive=True)] or [x for x in glob.glob('E:/DemonsSouls/data/textures_dds/**/'+k+'.dds',recursive=True)]
    if not d: print('NO FILE',k); continue
    G.dds_path=lambda g:d[0]; P=G.point_picture(k); o=np.asarray(Image.open(f).convert('RGB')).astype(int); e=np.abs(o-P.astype(int)).max(2); x=np.where(e.max(0)>8)[0]
    print(k,P.shape,'mean before',o.mean().round(1),'now',P.mean().round(1),'pixels changed %.1f %%'%(100*(e>8).mean()),'columns',(x.min(),x.max()) if len(x) else '-','middle columns',int((e[:,150:362]>8).sum())); Image.fromarray(P).save(f)
