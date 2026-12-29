import sys,os,json,re,shutil,collections; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; import people_build as B
NM=json.load(open(T+'lv_names.json')); TKF=R+'export_m04_00/game/_build/talk/'; LIVE=R+'NexusUE/Content/Ds/Data/'; S='E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/'
B.TK=json.load(open(TKF+'talk.json',encoding='utf8'))
FAM={'640':['ROGARN','MAGIC_STUDENT'],'641':['NOBLE_WOMAN'],'644':['YURUTO'],'646':['VIRAIDEL'],'510':['VIRAIDEL']}
def scripts():
    o={}
    for f in sorted(os.listdir(S)):
        if re.match(r'(m\d\d_\d\d_\d\d_\d\d(_eventboss)?|global_event)\.lua$',f): o[f]=open(S+f,'rb').read().decode('cp932','replace')
    return o
def quest(ED,SC,fam):
    st={k:int(v) for k,v in re.findall(r'(?m)^\s*(%s_STATE_\w+)\s*=\s*(\d+)'%fam,ED)}; use={}
    for f,t in SC.items():
        for k in st:
            n=len(re.findall(r'\b%s\b'%k,t))+len(re.findall(r'\b%d\b'%st[k],t))
            if n: use.setdefault(k,{})[f]=n
    return {'states':st,'used_in':use}
def one(lv):
    F=lv+'_00_00'; KEY=NM[lv]; OUT=R+'export_%s/game/'%lv; A=json.load(open(OUT+'game_add.json',encoding='utf8')); B.G['maps'][KEY]=A['maps'][KEY]
    for k in('wep','arm','ring','goods','magic'): B.G[k].update(A.get(k,{}))
    _N=B.NPC
    class Safe(dict):
        def __missing__(s,k): return {'nameId':-1,'hp':0,'spEffectID0':0,'getSoul':0,'teamType':-1,'aiThinkId':-1,'def_phys':0,'def_mag':0,'def_fire':0,**{'itemLotId_%d'%i:0 for i in range(1,7)}}
    B.NPC=Safe(_N)
    try: P=B.people(F,KEY)
    finally: B.NPC=_N
    for k,p in P.items():
        if not re.search('[A-Za-z]',p['name']): p['name_text']=p['name']; p['name']=''; p.setdefault('notes',[]).append('NpcParam name text has no English name (READ)')
        if p['npc'] not in _N: p['note']='NpcParam row %d does not exist (READ: placement npc id); hp/souls/loot are empty'%p['npc']
    ED=open(S+'event_define.lua','rb').read().decode('cp932','replace'); SC=scripts()
    for k,p in P.items():
        if k in FAM: p['questline']={f:quest(ED+'\n'+'\n'.join(SC.values()),SC,f) for f in FAM[k]}
    json.dump(P,open(OUT+'people.json','w',encoding='utf8'),ensure_ascii=False,indent=1)
    for k,p in P.items(): print(lv,k,p['name'],p['part'],'hp',p['hp'],'talk',p['talk'],'stay',p['stay_id'],{a:(b['id'],b['name']) for a,b in (p.get('wears') or {}).items()},[y['name'] for x in p['loot'] for y in x['items']],'shop',sum(len(x['goods']) for x in p['shop']),p.get('note',''))
    WHO=[k for k,p in P.items() if p['talk']>0] or [k for k in P]
    if not WHO: return P
    s=open(T+'people_port.py',encoding='utf8').read()
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    sub("T=J(X+'talk/talk.json')","T=J(%r)"%(TKF+'talk.json')); sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)}"%(OUT+'people.json')); sub("V=D+'../voice/'","V=%r"%(OUT+'voice/'))
    sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO); sub("s=X+'talk/'+v['wav']","s=%r+v['wav']"%TKF)
    sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
    sub("{'624':0,'697':20000,'628':990000,'231':990000}.get(e,20)","0")
    sub("t=T['talks'].get(e)","t=T['talks'].get(str(P['Boletaria'][e]['talk']))"); sub("K['talks'][e]=","K['talks'][str(P['Boletaria'][e]['talk'])]=")
    sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(OUT+'talk_add.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(OUT+'ppl_add.json'))
    sub("print(len(K['lines']),'lines',sum(os.path.getsize(V+f) for f in os.listdir(V))>>20,'MB of voices'","print(len(K['lines']),'lines',sum(os.path.getsize(V+f) for f in os.listdir(V))>>20 if os.path.isdir(V) else 0,'MB of voices'")
    g={'__name__':'p'}; exec(compile(s,'people_port','exec'),g)
    L=json.load(open(LIVE+'ppl.json',encoding='utf8')); print(' fixed lots / judge / kill same as live:',{str(k):v for k,v in g['L'].items()}==L['fixed'],{str(k):v for k,v in g['Q'].items()}==L['judge'],{str(k):v for k,v in g['A'].items()}==L['kill'])
    t=json.load(open(OUT+'talk_add.json',encoding='utf8')); o=json.load(open(LIVE+'talk.json',encoding='utf8'))
    print(' talks',list(t['talks']),'lines',len(t['lines']),'of them in the live file',len(set(t['lines'])&set(o['lines'])),'voices copied',len(os.listdir(OUT+'voice')) if os.path.isdir(OUT+'voice') else 0)
    print(' commands the live talks never use',{d['do'] for q in t['talks'].values() for z in q['states'].values() for d in z['do']}-{d['do'] for q in o['talks'].values() for z in q['states'].values() for d in z['do']})
    c=lambda x,S_: [S_.add(y[0]) if isinstance(y,list) and y and isinstance(y[0],str) else 0 for y in [x]]+[c(y,S_) for y in (x if isinstance(x,list) else [])]
    a,b=set(),set(); [c(n['c'],a) for q in t['talks'].values() for z in q['states'].values() for n in z['next']]; [c(n['c'],b) for q in o['talks'].values() for z in q['states'].values() for n in z['next']]; print(' conditions the live talks never use',a-b)
    return P
if __name__=='__main__':
    for lv in sys.argv[1:] or ['m04_00','m04_01','m04_02']: one(lv)
