import sys,os,json,re; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'
src=open(T+'dmy_build.py',encoding='utf8').read(); src=src[:src.index('if len(sys.argv)>1')]
for lv,L in (('m06_00',['c2110','c3120','c5100','c7100','c7131']),('m06_01',['c3100','c3130','c3131','c3132','c3133','c4050'])):
    OUT=R+'export_%s/game/'%lv; s=src
    a="sorted({e['n'][:5] for m in G['maps'].values() for e in m['enemies']}-{'c0000'})"; assert a in s; s=s.replace(a,repr(L)); a="R+'export_bol/enemy/%s/%s_moves.glb'"; assert a in s; s=s.replace(a,"R+'export_%s/game/enemy/%%s/%%s_moves.glb'"%lv)
    g={'__name__':'d'}; exec(compile(s,'dmy_build','exec'),g); json.dump(g['D'],open(OUT+'dmy_add.json','w')); print(lv,{k:len(v) for k,v in g['D'].items()})
    P={}
    for c in L:
        q_=json.load(open(OUT+'enemy/%s/parts.json'%c))['parts']; P[c]=[dict(file=q['file'][:-4],skin=q['skinned'],bone=q.get('bone') or '',mask=-1 if q['mask'] is None else q['mask']) for q in q_ if q['file']!='mesh.glb' and (q['skinned'] or q.get('bone'))]
    json.dump(P,open(OUT+'parts_add.json','w'),indent=1); print(P)
