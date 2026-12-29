import json,os,re,sys
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; O=R+'out/merged_worlds/'; os.makedirs(O,exist_ok=True); sys.path.insert(0,R+'tools')
J=lambda p:json.load(open(p,encoding='utf8')); N={}; NM=J(R+'tools/lv_names.json'); CL=[]
WORLDS=[('Boletaria',['m02_02','m02_03']),('Stonefang',['m06_00','m06_01','m06_02']),('Latria',['m04_00','m04_01','m04_02']),('Storms',['m03_00','m03_01','m03_02','m03_03']),('Valley',['m05_00','m05_01','m05_02'])]
if os.environ.get('LVM_WORLDS'): WORLDS=[w for w in WORLDS if w[0] in os.environ['LVM_WORLDS'].split(',')]
G=lambda lv:R+'export_'+lv+'/game/'
def opt(p,d=None): return J(p) if os.path.exists(p) else d
def new(a,b,w,replace=False):
    n=0
    for k,v in b.items():
        if k in a and a[k] and a[k]!=v and not replace: CL.append((w,k)); continue
        n+=k not in a or a[k]!=v; a[k]=v
    N[w]=N.get(w,0)+n
def put(o,n): json.dump(o,open(O+n,'w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
ids=lambda l,f:{x[f] for x in l if x.get(f,0)>0}
g=J(D+'game.json')
for W,parts in WORLDS:
    w=g['maps'].setdefault(W,{'enemies':[],'treasure':[],'points':[]})
    for lv in parts:
        a=J(G(lv)+'game_add.json'); K=NM[lv]
        for k in('npc','atk','moves','nbeh','sp','alias','lots','bullet','patk','goods','ring','wep','arm','magic','curve'):
            if k in a: g.setdefault(k,{}); new(g[k],a[k],'game.'+k,replace=(k=='alias'))
        la=opt(G(lv)+'lots_add.json')
        if la: new(g['lots'],la.get('lots',la),'game.lots_add')
        m=a['maps'][K]; ta=opt(G(lv)+'treasure_add.json',[])
        if ta: m['treasure']=m['treasure']+ta
        for k in('enemies','treasure','points'):
            sh=ids(w[k],'ent')&ids(m[k],'ent')
            if sh: CL.append(('map %s %s shares ent'%(W,k),sorted(sh)[:5]))
            w[k]+=m[k]; N['map.'+W+'.'+k]=N.get('map.'+W+'.'+k,0)+len(m[k])
        g['maps'][K]=m
if '723000' in g['npc'] and 'Allant' not in g['npc']['723000'].get('nm',''): g['npc']['723000']['nm']='False King Allant'
put(g,'game.json')
e=J(D+'ev.json')
for W,parts in WORLDS:
    lw=e['levels'].setdefault(W,{'obj':[],'reg':[]})
    for lv in parts:
        a=J(G(lv)+'ev_add.json'); K=NM[lv]; new(e['text'],a.get('text',{}),'ev.text'); m=a['levels'][K]; e['levels'][K]=m
        for k in m:
            if not isinstance(m[k],list): continue
            lw.setdefault(k,[]); sh=ids(lw[k],'id')&ids(m[k],'id')
            if sh: CL.append(('ev %s %s shares id'%(W,k),sorted(sh)[:5]))
            lw[k]+=m[k]; N['ev.'+W+'.'+k]=N.get('ev.'+W+'.'+k,0)+len(m[k])
put(e,'ev.json')
ob=J(D+'objects.json'); lo=set(ob)
for W,parts in WORLDS:
    for lv in parts:
        a=opt(G(lv)+'objects_add.json',{})
        for k,v in a.items():
            if k in ob and k not in lo and ob[k]!=v:
                if k.startswith('o050'): ob[k]=v; N['objects.body replaced']=N.get('objects.body replaced',0)+1; continue
                o=ob[k]
                for d in('sizes','effects','size_by_ent'):
                    if isinstance(v.get(d),dict): o.setdefault(d,{}).update(v[d])
                N['objects.joined']=N.get('objects.joined',0)+1; continue
            if k in lo and ob[k]!=v and not k.startswith('o050'): CL.append(('objects',k)); continue
            ob[k]=v; N['objects']=N.get('objects',0)+1
put(ob,'objects.json')
for f in('parts','dmy','film'):
    x=J(D+f+'.json')
    for W,parts in WORLDS:
        for lv in parts:
            a=opt(G(lv)+f+'_add.json')
            if a: new(x,a,f)
    put(x,f+'.json')
x=J(D+'ppl.json'); SCOPE=lambda m: next((w for w,_ in WORLDS if m==w or (m.startswith(w) and m[len(w):].isdigit())),m)
where={}
for m,v in g['maps'].items():
    for q in v.get('enemies',[]): where.setdefault(str(q['ent']),set()).add(SCOPE(m))
pp={}; lone=[]
for k,v in x['people'].items():
    sc=where.get(k) or set()
    if not sc: pp[k]=v; lone.append(k); continue
    for c in sorted(sc): pp[c+'/'+k]=v
for W,parts in WORLDS:
    for lv in parts:
        a=opt(G(lv)+'ppl_add.json')
        if a: new(pp,{W+'/'+k:v for k,v in a.get('people',{}).items()},'ppl')
x['people']=pp; N['ppl placed nowhere (kept plain)']=lone; put(x,'ppl.json')
x=J(D+'talk.json')
for W,parts in WORLDS:
    for lv in parts:
        t=opt(G(lv)+'talk_add.json')
        if not t: continue
        for k in('talks','lines'): new(x[k],t.get(k,{}),'talk.'+k)
        if isinstance(t.get('ui'),dict): new(x.setdefault('ui',{}),t['ui'],'talk.ui')
put(x,'talk.json')
DEAD=['OnEvent_4105','OnEvent_4105_0','OnEvent_4105_1','OnEvent_70_2']
def drop_fn(s,name):
    m=re.search(r'(?m)^function +%s *\('%name,s)
    if not m: return s,False
    n=re.search(r'(?m)^(function |\w+ *=|--|$)',s[m.end():])
    nx=re.search(r'(?m)^end\s*$',s[m.end():]); assert nx; return s[:m.start()]+s[m.end()+nx.end():],True
for W,parts in WORLDS:
    if W=='Boletaria':
        s=open(D+'ev_Boletaria.lua',encoding='utf8').read()
        for f in DEAD: s,ok=drop_fn(s,f); N['ev_Boletaria dropped '+f]=ok
        own=[G(lv)+'ev_%s_own.lua'%NM[lv] for lv in parts]
    else:
        base=next(p for p in [G(parts[0])+'ev_%s.lua'%W]+[G(lv)+'ev_%s.lua'%W for lv in parts] if os.path.exists(p)); s=open(base,encoding='utf8').read()
        own=[G(lv)+'ev_%s_own.lua'%NM[lv] for lv in parts if os.path.exists(G(lv)+'ev_%s_own.lua'%NM[lv]) and G(lv)+'ev_%s.lua'%W!=base]
    for p in own: s+='\n'+open(p,encoding='utf8').read()
    open(O+'ev_%s.lua'%W,'w',encoding='utf8',newline='\n').write(s); N['ev_%s.lua parts'%W]=len(own)
from tae_data import bnd
ai=open(D+'ai.lua',encoding='utf8').read(); add=[]
for W,parts in WORLDS:
    d=bnd('E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/%s.luabnd'%parts[0][:3])
    goals=sorted({g['npc'][str(x['npc'])]['goal'] for lv in parts for x in g['maps'][NM[lv]]['enemies'] if str(x['npc']) in g['npc'] and g['npc'][str(x['npc'])].get('goal')})
    for q in goals:
        f='%06d_battle.lua'%q
        if f not in d: continue
        t=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',d[f].decode('shift_jis','replace'),flags=re.S); t='\n'.join(x.rstrip() for x in t.split('\n') if x.strip()); t=''.join(c if ord(c)<128 else '?' for c in t); fn=re.findall(r'(?m)^function +(\w+)',t)
        have=ai+'\n'.join(add)
        if fn and all(re.search(r'function +%s\b'%x,have) for x in fn): continue
        add.append(t); N['ai scripts']=N.get('ai scripts',0)+1
open(O+'ai.lua','w',encoding='utf8',newline='\n').write(ai+'\n'+'\n'.join(add)+'\n')
print('MERGED',N); print('CLASH',len(CL),CL[:30]); print({f:os.path.getsize(O+f) for f in sorted(os.listdir(O))})
