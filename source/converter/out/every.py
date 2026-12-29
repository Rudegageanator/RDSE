import sys,collections; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import cgpr,re
W='E:/DemonsSouls/data/other/scripts/worlds/'
for f in sys.argv[1:]:
    b=open(W+f,'rb').read(); c,E,_=cgpr.entities(b); print('==',f,len(b),'entities',len(E))
    n=collections.Counter(re.sub(r'[\d_]+$','',e[0]) for e in E); print(n.most_common(40))
    h=collections.Counter(c[i][0] for e in E for i in e[2]); print(h.most_common(40))
