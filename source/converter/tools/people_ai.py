import sys,os,re,json; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd
R='E:/DemonsSouls/source/nexus_ue/'; D=os.environ.get('OUT',R+'NexusUE/Content/Ds/Data/').rstrip('/')+'/'; LIVE=R+'NexusUE/Content/Ds/Data/'
L=lambda n:{x['id']:x for x in json.load(open(R+'export_bol/data/%s.json'%n,encoding='utf8'))}; NP,TH,CH=L('NpcParam'),L('NpcThinkParam'),L('CharaInitParam')
src=lambda n:n if os.path.exists(n) else LIVE+os.path.basename(n); J=json.load(open(src(D+'ppl.json'),encoding='utf8')); G=json.load(open(LIVE+'game.json',encoding='utf8')); ai=open(src(D+'ai.lua'),encoding='utf8').read()
KEY=dict(near='nearDist',mid='midDist',far='farDist',out='outDist',eye='eye_dist',ex='eye_angX',ear='ear_dist',start='BattleStartDist',home='backhomeDist',maxhome='maxBackhomeDist',bathome='backhomeBattleDist',forget='SightTargetForgetTime')
LOGIC={200000:'Dorei200000_Logic',807000:'ouji_807000_Logic',809000:'Patch809000_Logic',311000:'tokage311000_Logic',816000:'GalV816000_Logic'}
logic={}; goals=set(); miss=[]
for k,p in J['people'].items():
    w,ent=k.split('/'); at=[e for m,v in G['maps'].items() if re.sub(r'\d+$','',m)==w for e in v['enemies'] if e['ent']==int(ent)]; at=[e for e in at if e['npc']==p['npc']] or at
    c=CH.get(at[0].get('chara') or -1) if at else None; t=TH.get(c['npcPlayerThinkId'] if c else NP.get(p['npc'],{}).get('aiThinkId'))
    if not t or t['battleGoalID']!=p['goal']: o=[x for x in TH.values() if x['battleGoalID']==p['goal']]; print('  by its goal:',k,p['nm'],p['goal'],'instead of',t and t['battleGoalID'],[x['id'] for x in o]); t=o[0] if o else t
    if not t: miss.append(k); continue
    p['think']={a:round(float(t[b]),3) for a,b in KEY.items()}; goals.add(p['goal'])
    if t['logicId'] in LOGIC: logic.setdefault(p['npc'],LOGIC[t['logicId']])
for k,r in NP.items():
    t=TH.get(r['aiThinkId'],{}); 
    if str(k) in G['npc'] and t.get('logicId') in LOGIC: logic.setdefault(k,LOGIC[t['logicId']])
B={}
for m in('m02','m01','m03','m04','m05','m06'):
    f='E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/%s.luabnd'%m
    if os.path.exists(f):
        for n,b in bnd(f).items(): B.setdefault(n,b)
def clean(b): s=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',b.decode('shift_jis','replace'),flags=re.S); s='\n'.join(x.rstrip() for x in s.split('\n') if x.strip()); return ''.join(c if ord(c)<128 else '?' for c in s)
add=[]; new=[]
for q in sorted(goals):
    n='%06d_battle.lua'%q
    if n not in B: print('  no script',q); continue
    s=clean(B[n]); fn=re.findall(r'(?m)^\s*function\s+(\w+)',s)
    if fn and all(re.search(r'function\s+%s\b'%x,ai) for x in fn): continue
    add.append(s); new.append(q)
fnew=[]
for i,f in LOGIC.items():
    if re.search(r'function\s+%s\b'%f,ai): continue
    s=clean(B['%06d_logic.lua'%i]); a=re.search(r'(?m)^\s*function\s+%s\b'%f,s); e=re.search(r'(?m)^\s*(function\s+\w+_Interupt)\b',s); assert a and e and e.start()>a.start(),i; add.append(s[a.start():e.start()].rstrip()); fnew.append(f)
if add: open(D+'ai.lua','w',encoding='utf8',newline='\n').write(ai.rstrip('\n')+'\n'+'\n'.join(add)+'\n')
json.dump(J,open(D+'ppl.json','w',encoding='utf8',newline='\n'),ensure_ascii=False,separators=(',',':')); open(D+'logic.txt','w',newline='\n').write(''.join('%d %s\n'%(k,logic[k]) for k in sorted(logic)))
print('people',len(J['people']),'without a think row',miss); print('battle scripts added',new); print('logic functions added',fnew,'| rows in logic.txt',len(logic))
