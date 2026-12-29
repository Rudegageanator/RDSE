import sys,os,json,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; import people_build as B
LIVE=R+'NexusUE/Content/Ds/Data/'
for lv,KEY in(('m02_02','Boletaria13'),('m02_03','Boletaria14')):
    OUT=R+'export_%s/game/'%lv; os.makedirs(OUT+'voice',exist_ok=True); print('=====',lv,KEY)
    A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps'][KEY]=A['maps'][KEY]
    for k in('wep','arm','ring','goods','magic'): B.G[k].update(A.get(k,{}))
    P=B.people(lv+'_00_00',KEY)
    for e,nm_,why in(('821','False King Allant','name READ from the character script c7230_falsekingallant.cgpr; NpcParam nameId 28 has no text'),('679','Dregling Merchant','READ name Dregling; merchant as the 1-2 port names its c2005 (shop rows 1000-1199)')):
        if e in P: P[e]['name_read']=P[e]['name']; P[e]['name']=nm_; P[e]['name_why']=why
    json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1)
    for k,p in P.items(): print(k,p['name'],p['part'],'npc',p['npc'],'hp',p['hp'],'talk',p['talk'],'stay',p['stay_id'],p['damage_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[x for x in p['loot']],(p.get('anim') or {}).get('why'),'shop',[(s['rows'],len(s['goods'])) for s in p['shop']])
    WHO=[k for k,p in P.items() if p['talk']>0]
    s=open(T+'people_port.py',encoding='utf8').read()
    def sub(a,b):
        global s
        assert a in s,a; s=s.replace(a,b)
    prev=[R+'export_b12/game/voice/']+([R+'export_m02_02/game/voice/'] if lv=='m02_03' else [])
    sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/')); sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO)
    sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not any(os.path.exists(q+b) for q in %r) and not os.path.exists(V+b): shutil.copy(s,V+b)"%prev)
    sub("{'624':0,'697':20000,'628':990000,'231':990000}.get(e,20)","{}.get(e,20)")
    sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
    g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
    L=json.load(open(LIVE+'ppl.json',encoding='utf8')); print('fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
    t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(LIVE+'talk.json',encoding='utf8'))
    print('people',len(P),'talking',WHO,'already live',[k for k in P if k in L['people']],'talks',list(t['talks']),'talks already live',[k for k in t['talks'] if k in o['talks']],'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'other text',[k for k in t['lines'] if k in o['lines'] and o['lines'][k]!=t['lines'][k]],'motions',sorted({str(l['m']) for l in t['lines'].values()}))
    print('voices new here',len(os.listdir(OUT+'voice')))
    print('commands new',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
    c=lambda x,S: [S.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S) for y in (x if isinstance(x,list) else [])]
    a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print('new conditions',a-b)
