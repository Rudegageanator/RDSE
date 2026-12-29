import sys,os,json,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; NM=json.load(open(T+'lv_names.json'))
LV=sys.argv[1]; KEY=NM[LV]; OUT=R+'export_%s/game/'%LV; TD=R+'export_m06_00/game/_build/talk/'
import people_build as B
B.TK=json.load(open(TD+'talk.json',encoding='utf8'))
A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps'][KEY]=A['maps'][KEY]
for k in('wep','arm','ring','goods','magic','npc'): B.G.setdefault(k,{}).update(A.get(k,{}))
P=B.people(LV+'_00_00',KEY)
import re as _re
_nz=lambda x:_re.sub('[^a-z]','',x.lower()); _names={_nz(v):v.strip() for v in B.TX['NPC名'].values() if v.strip()}
for k,p in P.items():
    vf=B.TK['talks'].get(str(p['talk']),{}).get('voice_folder','')
    if vf and _nz(vf.split('_',1)[1])!=_nz(p['name']) and _nz(vf.split('_',1)[1]) in _names: p['name_param']=p['name']; p['name']=_names[_nz(vf.split('_',1)[1])]; p['name_why']='voice folder %s of talk %s (READ); NpcParam nameId gives %r'%(vf,p['talk'],p['name_param'])
for k,p in P.items():
    if p['npc'] in(63,64): p['name']='Black Phantom'; p['name_why']='NpcParam nameId 0 (no name); m06_01 script: AddCorpseEvent(15500, 500/501) commented "Normal / Black" (READ)'
miss=set()
def walk(x):
    if isinstance(x,dict):
        for v in x.values(): walk(v)
    elif isinstance(x,list):
        for v in x: walk(v)
    elif isinstance(x,str) and x.startswith(('animations/','models/','other/')) and not os.path.exists(B.D+x): miss.add(x)
walk(P); json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1); print('files named but missing',miss)
for k,p in P.items(): print(k,p['name'],'npc',p['npc'],'chara',p['chara'],'hp',p['hp'],'talk',p['talk'],'stay',p['stay_id'],p['damage_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[[y['name'] for y in x['items']] for x in p['loot']],'shop',[len(s['goods']) for s in p['shop']],(p.get('face') or {}).get('head'))
s=open(T+'people_port.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
WHO=[k for k in P]
sub("T=J(X+'talk/talk.json')","T=J(%r)"%(TD+'talk.json')); sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/'))
sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO); sub("s=X+'talk/'+v['wav']","s=%r+v['wav']"%TD)
sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
sub("print(len(K['lines']),'lines',sum(os.path.getsize(V+f) for f in os.listdir(V))>>20,'MB of voices'","print(len(K['lines']),'lines',sum(os.path.getsize(V+f) for f in os.listdir(V))>>20 if os.path.isdir(V) else 0,'MB of voices'")
g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
L=json.load(open(R+'NexusUE/Content/Ds/Data/ppl.json',encoding='utf8')); print('fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
print('kill tendency of these people (NpcParam areaAttrW-B):',{e:g['A'].get(P[e]['npc']) for e in P})
t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(R+'NexusUE/Content/Ds/Data/talk.json',encoding='utf8')); print('talks',list(t['talks']),'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'motions',sorted({str(l['m']) for l in t['lines'].values()}))
print('commands the live talks do not use',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
c=lambda x,S: [S.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S) for y in (x if isinstance(x,list) else [])]
a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print('new conditions',a-b)
print('voices written',len(os.listdir(OUT+'voice')) if os.path.isdir(OUT+'voice') else 0)
