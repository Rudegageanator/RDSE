import re,glob,os
B='E:/DemonsSouls/source/nexus_ue/'; DD=B+'NexusUE/Content/Ds/Data/'; H=B+'out/fxaudit/'
conf=set()
for f in ['fxg.txt','fxg_all.txt','fxg_magic.txt','fxg_tk.txt']:
    conf|={l.split()[1][2:] for l in open(DD+f,encoding='utf8') if l.startswith('C g:')}
IDX={os.path.basename(p).lower():p for p in glob.glob('E:/DemonsSouls/data/other/particles/**/*.cgpr',recursive=True)}
out=['# kits for bullet prefabs (out/fxaudit/bullet_kits.py)']; miss=[]
for l in open(H+'named.txt'):
    w=[x.strip() for x in l.split('|')]
    if len(w)<6 or not w[5].startswith('NOT EXPORTED') or not w[3].endswith('.cgpr'): continue
    if re.search('dirtycolossus|barista|exploding_wisps|fortress_arrow_trap|cracked_stone',w[3]): continue
    p=IDX.get(w[4].lower()+'.cgpr')
    fx=sorted({m[1].decode().lower() for m in re.finditer(rb'/([\w\-]+)\.cprt',open(p,'rb').read())}) if p else []
    got=[f for f in fx if f in conf]
    if got: out.append('K '+w[4]); out+=['F g:%s 0 0 0'%f for f in got]
    miss.append('%s: particles %s, exported %s'%(w[4],fx,got))
open(H+'bullet_kits.txt','w',newline='\n').write('\n'.join(out)+'\n'); print('\n'.join(miss))
