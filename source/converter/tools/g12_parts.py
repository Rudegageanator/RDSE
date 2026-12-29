import sys,os,json,re; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_b12/game/'
s=open(T+'dmy_build.py',encoding='utf8').read(); s=s[:s.index('if len(sys.argv)>1')]
a="sorted({e['n'][:5] for m in G['maps'].values() for e in m['enemies']}-{'c0000'})"; assert a in s; s=s.replace(a,"['c2080','c3010','c5010']"); a="R+'export_bol/enemy/%s/%s_moves.glb'"; assert a in s; s=s.replace(a,"R+'export_b12/game/enemy/%s/%s_moves.glb'")
g={'__name__':'d'}; exec(compile(s,'dmy_build','exec'),g); json.dump(g['D'],open(OUT+'dmy_add.json','w')); print({k:sorted(v) for k,v in g['D'].items()})
P={}
for c in('c2080','c3010','c5010'):
    L=json.load(open(OUT+'enemy/%s/parts.json'%c))['parts']; P[c]=[dict(file=q['file'][:-4],skin=q['skinned'],bone=q.get('bone') or '',mask=-1 if q['mask'] is None else q['mask']) for q in L if q['file']!='mesh.glb' and (q['skinned'] or q.get('bone'))]
json.dump(P,open(OUT+'parts_add.json','w'),indent=1); print(P)
