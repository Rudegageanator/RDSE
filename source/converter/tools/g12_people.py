import sys,os,json,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_b12/game/'; import people_build as B
A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps']['Boletaria12']=A['maps']['Boletaria12']
for k in('wep','arm','ring','goods','magic'): B.G[k].update(A.get(k,{}))
P=B.people('m02_01_00_00','Boletaria12'); P['623']['name']='Dregling Merchant'; json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1)
for k,p in P.items(): print(k,p['name'],p['hp'],'talk',p['talk'],'stay',p['stay_id'],p['damage_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[x for x in p['loot']],p.get('anim'),(p.get('face') or {}).get('head'))
s=open(T+'people_port.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/')); sub("WHO=['624','628','231','691','697']","WHO=['620','622','623']"); sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
sub("{'624':0,'697':20000,'628':990000,'231':990000}.get(e,20)","{'620':0,'622':20000}.get(e,20)"); sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
L=json.load(open(R+'NexusUE/Content/Ds/Data/ppl.json',encoding='utf8')); print('fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(R+'NexusUE/Content/Ds/Data/talk.json',encoding='utf8')); print('talks',list(t['talks']),'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'other text',[k for k in t['lines'] if k in o['lines'] and o['lines'][k]!=t['lines'][k]],'motions',sorted({str(l['m']) for l in t['lines'].values()}))
print('live motions',sorted({str(l['m']) for l in o['lines'].values()})); print('commands',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
c=lambda x,S: [S.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S) for y in (x if isinstance(x,list) else [])]
a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print('new conditions',a-b)
