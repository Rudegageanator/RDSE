import json,sys,struct,numpy as np; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); import flver_dmy
O=R+'NexusUE/Content/Ds/Data/'; src=open(R+'tools/dmy_build.py',encoding='utf8').read(); g={'__file__':R+'tools/dmy_build.py'}; exec(src[:src.index('D={}\n')],g)
D=json.load(open(O+'dmy.json',encoding='utf8')); G=g['G']
MAP={'c5130':[(range(110,117),'c5130_dmg_head'),(range(100,106),None)],'c5120':[(range(110,118),'c5120_dmg_head'),(range(100,106),None)]}
for c,M in MAP.items():
    r=g['rest'](c); d,old=flver_dmy.load(c); new={}
    for ids,bone in M:
        for i,_,b,p in d:
            if i not in ids or not b: continue
            q=bone or b.lower().replace(c+' ',c+'_').replace(' ','_'); f=b if b in old else None
            if q not in r or f is None: print('  left out',c,i,b,q,q in r); continue
            o=np.array(p,float)-np.array(old[f],float); v=np.array(r[q],float)+np.array([-o[0],o[1],o[2]]); new[str(i)]=[q,round(float(v[0])*100,1),round(float(v[2])*100,1),round(float(v[1])*100,1)]
    print(c,len(new),new); 
    if new: D[c]=new
A=json.load(open(R+'export_bol/data/AtkParam_Npc.json',encoding='utf8')); A={int(x['id']):x for x in(A if isinstance(A,list) else A.values())}; s=open(R+'tools/game_build.py',encoding='utf8').read(); l=next(x for x in s.split('\n') if x.startswith('ATK=dict(')); q={}; exec(l,q)
for i in(10000,10210): G['atk'][str(i)]={k:A[i].get(v,0) for k,v in q['ATK'].items()}|{'h':[]}; print(i,G['atk'][str(i)])
if 'look' not in sys.argv: json.dump(D,open(O+'dmy.json','w')); json.dump(G,open(O+'game.json','w',encoding='utf-8'),ensure_ascii=False,separators=(',',':')); print('written')
