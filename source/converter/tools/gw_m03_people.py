import sys,os,json,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'
TB=R+'export_m03_00/game/_build/talk/'; import people_build as B
NM=json.load(open(T+'lv_names.json')); B.TK=json.load(open(TB+'talk.json',encoding='utf8'))
LIVE=R+'NexusUE/Content/Ds/Data/'
for lv in ['m03_01','m03_02','m03_03']:
    KEY=NM[lv]; OUT=R+'export_%s/game/'%lv; A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps'][KEY]=A['maps'][KEY]
    for k in('wep','arm','ring','goods','magic'): B.G[k].update(A.get(k,{}))
    P=B.people(lv+'_00_00',KEY); P={k:v for k,v in P.items() if int(k)>0}
    json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1); print('==',lv,KEY,len(P),flush=True)
    for k,p in P.items(): print(k,p['name'],p['npc'],'hp',p['hp'],'talk',p['talk'],'team',p['team_param'],'stay',p['stay_id'],p['damage_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[[(y['id'],y['name']) for y in x['items']] for x in p['loot']],'shop',sum(len(x['goods']) for x in p['shop']),(p.get('face') or {}).get('head'),p.get('anim',{}).get('idle','-').split('/')[-1],flush=True)
    WHO=[k for k,p in P.items()]
    if not WHO: continue
    s=open(T+'people_port.py',encoding='utf8').read()
    def sub(a,b):
        global s
        assert a in s,a; s=s.replace(a,b)
    sub("T=J(X+'talk/talk.json')","T=J(%r)"%(TB+'talk.json')); sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/'))
    sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO); sub("s=X+'talk/'+v['wav']","s=%r+v['wav']"%TB)
    sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
    sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
    sub("sum(os.path.getsize(V+f) for f in os.listdir(V))>>20","sum(os.path.getsize(V+f) for f in os.listdir(V))>>20 if os.path.isdir(V) else 0")
    g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
    L=json.load(open(LIVE+'ppl.json',encoding='utf8')); print('fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
    t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(LIVE+'talk.json',encoding='utf8')); print('talks',list(t['talks']),'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'motions',sorted({str(l['m']) for l in t['lines'].values()}))
    print('commands not in live talks',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
    c=lambda x,S: [S.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S) for y in (x if isinstance(x,list) else [])]
    a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print('new conditions',a-b,flush=True)
