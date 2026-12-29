import sys,os,glob,re; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); os.chdir(R)
H={}
for p in glob.glob('E:/DemonsSouls/data/models/weapons/projectiles/proj_arrows/_cmn/arrow_*_*.cmdl'):
    m=re.fullmatch(r'arrow_\w+?_0+(30[1-35-8])(?:_[0-9a-f]{8})?\.cmdl',os.path.basename(p))
    if m and ("arrow"+m[1] not in H or len(os.path.basename(p))>len(H["arrow"+m[1]].split("/")[-1])+5): H['arrow'+m[1]]='$/weapons/projectiles/proj_arrows/****/'+os.path.basename(p)[:-5]
print(H); s=open('export_proj/make.py',encoding='utf8').read(); a=s.index("L={"); b=s.index("}\nJ={}"); s=s[:a]+'L=H'+s[b+1:]; s=s.replace("proj.json','w'","proj_bow.json','w'"); assert 'proj_bow' in s; exec(s)
import char_export as X, char_anim as A
from char_export import KNIGHT,BODY,OUT
keep=X.keepset([X.parts(KNIGHT),X.parts(BODY)]); Q=OUT.replace('char/','pose/'); clips=[('a14_%04d'%i,A.load('a14/_cmn/a14_%04d.cani'%i)) for i in(400,410,420)]
X.build(Q+'bow_moves.glb',X.parts(KNIGHT),keep,clips); print('bow_moves',[(n,a['n'],a['fps']) for n,a in clips],os.path.getsize(Q+'bow_moves.glb'))
