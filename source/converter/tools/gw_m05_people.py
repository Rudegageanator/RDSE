import sys,os,json,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'
TD=R+'export_m05_00/game/_build/talk/'; os.makedirs(TD+'voice',exist_ok=True)
if '--talk' in sys.argv or not os.path.exists(TD+'talk.json'):
    s=open(T+'talk_build.py',encoding='utf8').read()
    for a,b in(("O=R+'export_bol/talk/'","O=%r"%TD),("for mp in('m02','m01'):","for mp in('m05',):")):
        assert s.count(a)==1,a; s=s.replace(a,b)
    g={'__name__':'tb','__file__':T+'talk_build.py'}; exec(compile(s,'talk_build','exec'),g); g['main']()
import people_build as B
B.TK=json.load(open(TD+'talk.json',encoding='utf8'))
LIVE=R+'NexusUE/Content/Ds/Data/'
for lv,KEY in(('m05_00','Valley51'),('m05_01','Valley52'),('m05_02','Valley53')):
    OUT=R+'export_%s/game/'%lv; A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps'][KEY]=A['maps'][KEY]
    for k in('wep','arm','ring','goods','magic'): B.G[k].update(A.get(k,{}))
    P=B.people(lv+'_00_00',KEY)
    for k,p in P.items():
        if B.NPC[p['npc']]['nameId']<=0: p['name_note']='NpcParam %d has nameId %d: no name in the files (READ); the text lookup gave %r'%(p['npc'],B.NPC[p['npc']]['nameId'],p['name']); p['name']=''
    json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1)
    print('=====',lv,KEY,len(P),'people')
    for k,p in P.items(): print(k,p['name'],'npc',p['npc'],'hp',p['hp'],'talk',p['talk'],'team',p['team_param'],'stay',p['stay_id'],p['damage_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[y['name'] for x in p['loot'] for y in x['items']],'shop',sum(len(x['goods']) for x in p['shop']),p.get('anim',{}).get('idle','-').split('/')[-1],(p.get('face') or {}).get('head'))
    WHO=[k for k,p in P.items()]
    s=open(T+'people_port.py',encoding='utf8').read()
    def sub(a,b):
        global s
        assert s.count(a)==1,a; s=s.replace(a,b)
    sub("T=J(X+'talk/talk.json')","T=J(%r)"%(TD+'talk.json')); sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/'))
    sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO); sub("s=X+'talk/'+v['wav']","s=%r+v['wav']"%TD)
    sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
    sub("{'624':0,'697':20000,'628':990000,'231':990000}.get(e,20)","{}.get(e,20)")
    sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json'))
    sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
    g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
    L=json.load(open(LIVE+'ppl.json',encoding='utf8')); print('fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
    t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(LIVE+'talk.json',encoding='utf8'))
    print('talks',list(t['talks']),'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'motions',sorted({str(l['m']) for l in t['lines'].values()}))
    print('commands the live talks never use',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
    c=lambda x,S: [S.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S) for y in (x if isinstance(x,list) else [])]
    a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print('conditions the live talks never use',a-b)
    print('voices copied',len(os.listdir(OUT+'voice')) if os.path.exists(OUT+'voice') else 0)
