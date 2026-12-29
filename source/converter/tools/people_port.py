import json,os,shutil,math
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; X=R+'export_bol/'; J=lambda f:json.load(open(f,encoding='utf8'))
T=J(X+'talk/talk.json'); P=J(X+'talk/people.json'); N={r['id']:r for r in J(X+'data/NpcParam.json')}; V=D+'../voice/'; os.makedirs(V,exist_ok=True)
WHO=['624','628','231','691','697']; W=lambda p,k:(p.get('wears') or {}).get(k,{}).get('id',0); out={}
for e in WHO:
    p=P['Boletaria'][e]; f=p.get('effects') or []; m=lambda k,d=1.0:math.prod([x[k] for x in f if k in x] or [d]); st=p.get('stats') or {}; n=p['npc']
    o=dict(nm=p['name'],npc=n,talk=int(p['talk']),female=int(p.get('female') or 0),hp=p['hp'],souls=p['souls'],team={0:0,7:10,3:3,2:-1}.get(p['team_param'],0),goal=p['think']['battle_goal'],home=p['think'].get('home',65),lots=[x['lot'] for x in p['loot']],stay=int(p.get('stay_id') or -1),hurt=int(p.get('damage_id') or -1))
    if st: o.update(stat=[st[k] for k in('vit','wil','end','str','dex','mag','fai','luc')],right=W(p,'right'),left=W(p,'left'),arm=[W(p,k) for k in('head','body','arms','legs')],
        atk=[m('physicsAttackRate')*m('physicsAttackPowerRate'),m('magicAttackRate')*m('magicAttackPowerRate'),m('fireAttackRate')*m('fireAttackPowerRate')],cut=[m('physicsDamageCutRate'),m('magicDamageCutRate'),m('fireDamageCutRate')],dfn=[m('physicsDiffenceRate'),m('magicDiffenceRate'),m('fireDiffenceRate')],end=m('staminaAttackRate'))
    o['idle']={'624':0,'697':20000,'628':990000,'231':990000}.get(e,20); out[e]=o; print(e,o)
K={'talks':{},'lines':{},'ui':T['ui_text']}
for e in WHO:
    t=T['talks'].get(e)
    if not t: continue
    K['talks'][e]={'start':t['start'],'states':{s:{'do':x.get('do',[]),'leave':x.get('leave',[]),'next':[{'to':n['to'],'c':n['c'],'do':n.get('do',[])} for n in x['next']]} for s,x in t['states'].items()}}
    todo=[str(x) for x in t['says']]+[str(d['first']) for x in t['states'].values() for d in x.get('do',[])+x.get('leave',[])+[y for n in x['next'] for y in n.get('do',[])] if d['do']=='say']
    while todo:
        i=todo.pop()
        if i in K['lines'] or i not in T['lines']: continue
        l=T['lines'][i]; w=[]
        for v in l.get('voice') or []:
            s=X+'talk/'+v['wav']; b=os.path.basename(v['wav'])
            if os.path.exists(s):
                if not os.path.exists(V+b): shutil.copy(s,V+b)
                w.append([b,v['sec']])
            else: print('no file',v['wav'])
        K['lines'][i]={'t':l['text'],'w':w,'m':l.get('motion') or 0}; todo.append(str(int(i)+1))
print(len(K['lines']),'lines',sum(os.path.getsize(V+f) for f in os.listdir(V))>>20,'MB of voices',{d['do'] for t in K['talks'].values() for s in t['states'].values() for d in s['do']})
json.dump(K,open(D+'talk.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); 
Q={r['id']:[r['areaJudgeUnderWB'],r['areaJudgeTopWB']] for r in J(X+'data/QwcJudge.json') if 'areaJudgeTopWB' in r}
A={i:r['areaAttrW']-r['areaAttrB'] for i,r in N.items() if r['areaAttrW']!=r['areaAttrB']}
L={}; CAT={0:0,268435456:1,536870912:2,1073741824:4}
G=J(D+'game.json'); print('lot categories in use',sorted({x[0] for l in G['lots'].values() for x in l}))
for r in J(X+'data/ItemLotParam.json'):
    if r.get('hostOnlyItemId',0)>0 and r.get('hostOnlyItemCate',-1)>=0: L[r['id']]=[CAT[r['hostOnlyItemCate']],r['hostOnlyItemId'],r['hostOnlyItemNum'],r['eventId']]
json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); print(len(Q),'tests',len(A),'kills',len(L),'fixed drops',L.get(172))
