import sys,os,re,json,collections
D=(sys.argv[1] if len(sys.argv)>1 else 'E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data').rstrip('/')+'/'; bad=[]
def minds():
    ai=open(D+'ai.lua',encoding='utf8').read(); g=json.load(open(D+'game.json',encoding='utf8')); no={k:int(v) for k,v in re.findall(r'(?m)^\s*(GOAL_\w+)\s*=\s*(\d+)',ai)}; fn=set(re.findall(r'function\s+(\w+)',ai))
    has={no[k] for k,f in re.findall(r'REGISTER_GOAL\(\s*(GOAL_\w+)\s*,\s*"(\w+)"',ai) if k in no and f+'_Activate' in fn}; gone=collections.defaultdict(collections.Counter)
    for m,v in g['maps'].items():
        for e in v['enemies']:
            n=g['npc'].get(str(e['npc']))
            if n and n['goal'] and n['goal'] not in has: gone[n['goal']][m]+=1
    for q in sorted(gone): bad.append('the battle script %d: %s'%(q,', '.join('%d in %s'%(c,m) for m,c in gone[q].items())))
    print('minds: %d goals with a script, %d creatures asked, %d goals without'%(len(has),sum(len(v['enemies']) for v in g['maps'].values()),len(gone)))
def icons():
    g=json.load(open(D+'game.json',encoding='utf8')); P=D+'../ui/pics/'; have={x[:-4].lower() for x in os.listdir(P) if x.endswith('.png')} if os.path.isdir(P) else set(); n=0
    for s in('wep','arm','ring','goods','magic'):
        for k,v in g[s].items():
            if v['name'].strip() in('','No Equipment','UNUSED DATA') or s=='arm' and int(k)>=500000: continue
            n+=1
            if not v.get('img') or v['img'].lower() not in have: bad.append('the picture of %s (%s %s, %s)'%(v['name'],s,k,v.get('img')))
    gift=[t for t in('9962',) if t not in g['ring']]; [bad.append('ring %s, one of the gifts of the character creator'%t) for t in gift]; print('icons: %d things looked at, %d pictures there'%(n,len(have)))
def looks():
    g=json.load(open(D+'game.json',encoding='utf8')); p=json.load(open(D+'ppl.json',encoding='utf8'))['people']; C=D+'../../Clean/'; ids=lambda s:{int(k) for k in g[s]}; arm,wep=ids('arm'),ids('wep')
    for k,v in p.items():
        for a in v.get('arm',[]):
            if a>0 and a not in arm: bad.append('armour %d of %s (%s)'%(a,v['nm'],k))
        for a in(v.get('right',0),v.get('left',0)):
            if a>0 and a not in wep: bad.append('weapon %d of %s (%s)'%(a,v['nm'],k))
    if not any(v.get('draw') for v in p.values()): bad.append('how anybody is drawn (souls, black phantoms)')
    if not os.path.exists(C+'Things.dsr'): bad.append('Things.dsr'); return
    b=open(C+'Things.dsr','rb').read(24<<20); want=set(); n=0
    for l in open(D+'creator.txt',encoding='utf8'):
        w=l.rstrip('\n').split('\t')
        if w[0]=='tone': want|={x%int(i) for i in w[2:4] for x in('head_%02d_col','head_%02d_nml','m_body_%02d_col','m_arm_%02d_col','m_legs_%02d_col')}
        else: want|={q.lower() for q in w[1:] if re.fullmatch(r'(eye_iris|eyebrows|paint|tattoo|scar|blemish)_\w+|\w+_scalp(_msk)?|beard_stubble_msk',q)}
    no=sorted(q for q in want if ('/Game/Ds/T/%s.%s'%(q,q)).encode() not in b); [bad.append('the picture %s of the character creator'%q) for q in no]
    m=b.count(b'\x07\x00M_plain\x00\x00\x00\x00\x00\x00\x00'); print('looks: %d people, %d creator pictures wanted, %d not there, %d surfaces of things plain white'%(len(p),len(want),len(no),m)); m and bad.append('the surface of %d things (they are plain white)'%m)
def films():
    J=json.load(open(D+'film.json')); X=json.load(open(D+'fxdecal.json')); C=D+'../../Clean/'; b=b''.join(open(C+n,'rb').read(48<<20) for n in('Things.dsr','More.dsr') if os.path.exists(C+n)); n=0
    want={('the thing %s of film %s'%(x[0].split('/')[-1],i),x[0]+'.'+x[0].split('/')[-1]) for i,f in J.items() for x in f.get('body',[])}
    want|={('the mark %s'%q,'/Game/Ds/dcl/MI_%s.MI_%s'%(q,q)) for q in {y[0] for f in J.values() for x in f.get('fx',[]) if x[1][:6]=='decal:' for y in x[15]}|{y[0] for l in X.values() for y in l}}
    for t,a in sorted(want):
        n+=1; a.encode() in b or bad.append(t)
    for i,f in J.items():
        for x in f.get('snd',[]):
            for v in(range(6) if '#' in x[0] else (0,)):
                n+=1; q=x[0].replace('#',str(v)); os.path.exists(D+'../film_snd/'+q) or bad.append('the sound %s of film %s'%(q,i))
    print('films: %d things, marks and sounds looked at'%n)
for f in(minds,icons,looks,films):
    try: f()
    except Exception as e: bad.append('the check %s itself: %r'%(f.__name__,e))
for x in bad: print('LEFT OUT',x,'is not there')
print('self check:',len(bad),'things missing')
