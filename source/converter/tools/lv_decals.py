import sys,json,math,collections,os
R='E:/DemonsSouls/source/nexus_ue/'; src=open(R+'tools/drg_decals.py',encoding='utf8').read()
exec(src[:src.index("if '--check' in sys.argv:")])
LVS=sys.argv[1:] or ['m02_02','m02_03','m03_00','m03_01','m03_02','m03_03','m04_00','m04_01','m04_02','m05_00','m05_01','m05_02','m06_00','m06_01','m06_02']
for lv in LVS:
    f=R+'export_'+lv+'/others.json'
    if not os.path.exists(f): print(lv,'no export'); continue
    O=json.load(open(f,encoding='utf8'))['decals']; rows=read([lv+'_00_00']); out=[]; miss=0
    for o in O:
        t=o['t']; s=o['s']; c=[t[9+i]-0.5*s[2]*t[6+i] for i in range(3)]; r=pick(rows,o['n'],c)
        if not r or math.dist(r['centre'],c)>=1e-3: miss+=1; out.append(None); continue
        out.append(dict(r,room=o['room'],m=o.get('m')))
    json.dump(out,open(R+'export_'+lv+'/decal_placements.json','w'),indent=0)
    print(lv,'decals',len(O),'not found',miss,'layers',dict(collections.Counter(x['layer'] for x in out if x)))
