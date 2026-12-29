import sys,os,json,re
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'; NM=json.load(open(T+'lv_names.json'))
LVS=sys.argv[1:] or ['m02_02','m02_03','m03_00','m03_01','m03_02','m03_03','m04_00','m04_01','m04_02','m05_00','m05_01','m05_02','m06_00','m06_01','m06_02']
src=open(T+'game_build.py',encoding='utf8').read(); fsrc=open(T+'fight_data.py',encoding='utf8').read()
def one(lv):
    KEY=NM[lv]; OUT=R+'export_'+lv+'/game/'; B=OUT+'_build/'; os.makedirs(B,exist_ok=True); s=src
    def sub(a,b):
        nonlocal s
        assert s.count(a)==1,a; s=s.replace(a,b)
    sub("O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'","O=%r"%B)
    sub("(('m02_00_00_00','Boletaria',0),('m01_00_00_00','Nexus',480),('m08_00_00_00','Tutorial',0),('m08_01_00_00','Tutorial',0))","(('%s_00_00','%s',0),)"%(lv,KEY))
    sub("print(G['npc'][200012]); print(G['nbeh'][20001]);","")
    sub("print(G['moves']['a23'].get(3000),G['moves']['a00'].get(700),G['moves']['c2000'].get(3000));","")
    sub("script/m02.luabnd","script/%s.luabnd"%lv[:3])
    f=fsrc.replace("O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/game.json'","O=%r"%(B+'game.json')); assert B in f
    f='\n'.join(x for x in f.split('\n') if not x.startswith("print('alias'"))
    open(B+'fight_data_here.py','w',encoding='utf8').write(f)
    sub("_fd=os.path.join(os.path.dirname(os.path.abspath(__file__)),'fight_data.py')","_fd=%r"%(B+'fight_data_here.py'))
    g={'__file__':T+'game_build.py','__name__':'lvg'}; exec(compile(s,T+'game_build.py','exec'),g)
    N=json.load(open(B+'game.json',encoding='utf8')); L=json.load(open(LIVE+'game.json',encoding='utf8')); A={r['id']:r for r in json.load(open(R+'export_bol/data/AtkParam_Npc.json',encoding='utf8'))}
    for i,a in N['atk'].items():
        q=A.get(int(i))
        if q: a['h']=[[q['hit%d_Radius'%n],q['hit%d_DmyPoly1'%n],q['hit%d_DmyPoly2'%n]] for n in range(4) if q['hit%d_Radius'%n]>0 and q['hit%d_DmyPoly1'%n]>=0]
    add={}; clash=[]
    for k in('npc','atk','moves','nbeh','lots','bullet','patk','goods','ring','wep','arm','magic','curve','sp','alias'):
        if k not in N: continue
        d={i:v for i,v in N[k].items() if i not in L.get(k,{})}; df=[i for i,v in N[k].items() if i in L.get(k,{}) and v!=L[k][i]]
        if d: add[k]=d
        if df: clash.append((k,len(df),df[:5]))
    add['maps']=N['maps']; json.dump(add,open(OUT+'game_add.json','w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
    live=open(LIVE+'ai.lua',encoding='utf8').read(); d=g['bnd']('E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/%s.luabnd'%lv[:3]); out=[]; used=sorted({v['goal'] for v in N['npc'].values() if v['goal']}); miss=[]; new=[]
    for q in used:
        fn_='%06d_battle.lua'%q
        if fn_ not in d: miss.append(q); continue
        t=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',d[fn_].decode('shift_jis','replace'),flags=re.S); t='\n'.join(x.rstrip() for x in t.split('\n') if x.strip()); t=''.join(c if ord(c)<128 else '?' for c in t); fn=re.findall(r'(?m)^function +(\w+)',t)
        if fn and all(re.search(r'function +%s\b'%x,live) for x in fn): continue
        out.append(t); new.append(q)
    open(OUT+'ai_add.lua','w',newline='\n').write('\n'.join(out)+'\n')
    m=N['maps'][KEY]; print('LVG',lv,KEY,'enemies',len(m['enemies']),'treasure',len(m['treasure']),'points',len(m['points']),'| new',{k:len(v) for k,v in add.items() if k!='maps'},'| clash',[(k,n) for k,n,_ in clash],'| battle scripts new',len(new),'missing',miss,flush=True)
for lv in LVS: one(lv)
