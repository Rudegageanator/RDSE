import sys,os,json,re
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_b12/game/'; B=OUT+'_build/'; LIVE=R+'NexusUE/Content/Ds/Data/'; KEY='Boletaria12'; os.makedirs(B,exist_ok=True)
s=open(T+'game_build.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert s.count(a)==1,a; s=s.replace(a,b)
sub("O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'","O=%r"%B)
sub("(('m02_00_00_00','Boletaria',0),('m01_00_00_00','Nexus',480),('m08_00_00_00','Tutorial',0),('m08_01_00_00','Tutorial',0))","(('m02_01_00_00','%s',0),)"%KEY)
sub("print(G['npc'][200012]); print(G['nbeh'][20001]);","")
g={'__file__':T+'game_build.py','__name__':'g12'}; exec(compile(s,T+'game_build.py','exec'),g)
N=json.load(open(B+'game.json',encoding='utf8')); L=json.load(open(LIVE+'game.json',encoding='utf8')); A={r['id']:r for r in json.load(open(R+'export_bol/data/AtkParam_Npc.json',encoding='utf8'))}
for i,a in N['atk'].items():
    q=A.get(int(i))
    if q: a['h']=[[q['hit%d_Radius'%n],q['hit%d_DmyPoly1'%n],q['hit%d_DmyPoly2'%n]] for n in range(4) if q['hit%d_Radius'%n]>0 and q['hit%d_DmyPoly1'%n]>=0]
add={}; clash=[]
for k in('npc','atk','moves','nbeh','lots','bullet','patk','goods','ring','wep','arm','magic','curve'):
    d={i:v for i,v in N[k].items() if i not in L[k]}; df=[i for i,v in N[k].items() if i in L[k] and v!=L[k][i]]
    if d: add[k]=d
    if df: clash.append((k,len(df),df[:5]))
add['maps']=N['maps']; json.dump(add,open(OUT+'game_add.json','w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
print('new',{k:len(v) for k,v in add.items()},'| same id but other content',clash)
live=open(LIVE+'ai.lua',encoding='utf8').read(); d=g['bnd']('E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/m02.luabnd'); out=[]; used=sorted({v['goal'] for v in N['npc'].values() if v['goal']}); miss=[]; have=[]; new=[]
for q in used:
    f='%06d_battle.lua'%q
    if f not in d: miss.append(q); continue
    t=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',d[f].decode('shift_jis','replace'),flags=re.S); t='\n'.join(x.rstrip() for x in t.split('\n') if x.strip()); t=''.join(c if ord(c)<128 else '?' for c in t); fn=re.findall(r'(?m)^function +(\w+)',t)
    if fn and all(re.search(r'function +%s\b'%x,live) for x in fn): have.append(q); continue
    out.append(t); new.append((q,fn))
open(OUT+'ai_add.lua','w',newline='\n').write('\n'.join(out)+'\n'); print('goals used',used,'| already in ai.lua',have,'| no script',miss,'| new',new)
print(sorted(k for k in d))
