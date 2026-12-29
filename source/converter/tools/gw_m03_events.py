import sys,os,json,re,collections,math,struct; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import events_build as E
R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'; NM=json.load(open(T+'lv_names.json')); NM['m03_00']='Storms40'
WL='warp_list ={GO_TO_WARP_OUJOU,GO_TO_WARP_FURUTORIDE,GO_TO_WARP_ROUJOU,GO_TO_WARP_FUJOU,GO_TO_WARP_KOUDOU,GO_TO_WARP_HOKUGEN};'
LVS=['m03_00','m03_01','m03_02','m03_03']
import obj_export as X, map_data as M
G,_=E.funcs(E.read('global_event.lua')); EV=json.load(open(LIVE+'ev.json',encoding='utf8')); LO=json.load(open(LIVE+'objects.json'))
cpp={n:open(R+'NexusUE/Source/NexusUE/'+n,encoding='utf8',errors='replace').read() for n in os.listdir(R+'NexusUE/Source/NexusUE') if n.endswith('.cpp')}; have={}
for n,t in cpp.items():
    for m in re.finditer(r'VERB\("(\w+)"\)([^\n]*)',t): have[m[1]]=(n,m[2].strip())
livelua='\n'.join(open(LIVE+f,encoding='utf8').read() for f in os.listdir(LIVE) if f.startswith('ev_') and f.endswith('.lua'))
JU={r['id']:r for r in json.load(open(R+'export_bol/data/QwcJudge.json',encoding='utf8'))}; CH={r['id']:r for r in json.load(open(R+'export_bol/data/QwcChange.json',encoding='utf8'))}
yaw=lambda a:round(math.degrees(math.atan2(a[1],a[0])),2)
def glob_(t): return {k:v for k,v in re.findall(r'(?m)^(\w+) *= *([^\n;]+)',t) if v.count('{')==v.count('}')}
def addwl(s):
    s=re.sub(r'(?m)^ *warp_list *=.*$',lambda m:WL,s,count=1)
    if 'warp_list' in s and WL not in s: k=re.search(r'(?m)^function ',s).start(); s=s[:k]+WL+'\n'+s[k:]
    return s
_read=E.read
def read(f):
    t=open(E.S+f,'rb').read().decode('cp932','replace'); o=[]; i=0
    while True:
        k=t.find('--[[',i)
        if k<0: o.append(t[i:]); break
        q=t.rfind('\n',0,k)+1
        if t[q:k].count('"')%2: o.append(t[i:k+4]); i=k+4; continue
        o.append(t[i:k]); d=0; j=k+2
        while j<len(t):
            if t.startswith('[[',j): d+=1; j+=2
            elif t.startswith(']]',j):
                d-=1; j+=2
                if d==0: break
            else: j+=1
        i=j
    import tempfile; tmp=OUTTMP+f; open(tmp,'wb').write(''.join(o).encode('cp932','replace')); S0=E.S
    try: E.S=OUTTMP; return _read(f)
    finally: E.S=S0
OUTTMP=R+'export_m03_00/game/_build/src/'; os.makedirs(OUTTMP,exist_ok=True)
E.read=read
base=None; sofar=''
for lv in LVS:
    F=lv+'_00_00'; KEY=NM[lv]; OUT=R+'export_%s/game/'%lv; os.makedirs(OUT+'_build',exist_ok=True); print('==',lv,KEY,flush=True)
    s,need=E.script(F); s=addwl(s); open(OUT+'ev_%s.lua'%KEY,'w',encoding='utf8',newline='\n').write(s)
    own=E.read(F+'.lua')+'\n'+E.read(F+'_eventboss.lua')
    if base is None:
        base=s; sofar=s; open(OUT+'ev_Storms.lua','w',encoding='utf8',newline='\n').write(s); shared=''
    else:
        fl=set(re.findall(r'(?m)^ *function +(\w+)',sofar)); O,_=E.funcs(own); extra=[n for n in need if n not in fl]
        gl,g2=glob_(sofar),glob_(s); newg={k:v for k,v in g2.items() if k not in gl}; difg=[(k,gl[k],v) for k,v in g2.items() if k in gl and gl[k].strip()!=v.strip()]
        print('globals new',len(newg),'| same name other value',difg[:10]); print('own functions',len(O),'already there',sorted(set(O)&fl)[:20],'| shared functions added',extra)
        shared='\n'.join(G[n] for n in extra); t=('\n'.join('%s = %s;'%x for x in newg.items())+'\n'+(WL+'\n' if 'warp_list' in shared and WL not in sofar else '')+shared+'\n'+own+'\n')
        open(OUT+'ev_%s_own.lua'%KEY,'w',encoding='utf8',newline='\n').write(t); sofar=sofar+'\n'+t
        df=set(re.findall(r'function +(\w+)',sofar)); ca=set(re.findall(r'(?<![\w.:])(\w+) *\(',own))-{'function','if','and','or','not','while','return','elseif','for','until'}
        print('called but nowhere',sorted(ca-df)); print('named but nowhere',sorted(x for x in set(re.findall(r'"(\w+)"',own)) if re.match('OnEvent|Check|Boss|Second|Initialize',x) and x not in df))
    open(OUT+'_build/ev_sofar.lua','w',encoding='utf8',newline='\n').write(sofar)
    L=E.level(F)
    if os.path.exists(OUT+'obj/objects.json'):
        src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E)); exec(src[a:b].replace('export_bol/obj','export_%s/game/obj'%lv),g); OB,PL=g['port']()
        J=json.load(open(OUT+'obj/objects.json')); fogs=collections.defaultdict(list)
        for f in J['fog']: fogs[f['name']].append(f)
        b_,o_=M.sections(F); name={}
        for e in o_['PARTS_PARAM_ST']:
            if struct.unpack_from('<I',b_,e+8)[0]==1: name[b_[e+struct.unpack_from('<Q',b_,e)[0]:].split(b'\0',1)[0].decode('cp932')]=struct.unpack_from('<i',b_,e+struct.unpack_from('<Q',b_,e+0x68)[0])[0]
        for k,fs in fogs.items():
            PL[k]=[(p['ue_pos_cm'],yaw(p['ue_axis_x'])) for f in fs for p in f['placed']]; w,h=fs[0]['card_width_height_m']; OB[k]['size']=[w*100,20,h*100]
            OB[k]['sizes']={str(name.get(f['instance'],0)):[f['card_width_height_m'][0]*100,20,f['card_width_height_m'][1]*100] for f in fs}; OB[k]['effects']={str(name.get(f['instance'],0)):f['effect'] for f in fs}
        co=[]
        for c in J['corpses']:
            co.append(dict(n=c['name'],model='o0500_'+re.sub('^o0500_','',c['model'][:-5]),clip=c['clip'][:-5],pos=c['ue_pos_cm'],yaw=yaw(c['ue_axis_x']),x=c['ue_axis_x'],y=c['ue_axis_y'],z=c['ue_axis_z'],ent=name.get(c['name'],0)))
        base_k=set(PL)-{'o0300','o0400','o5995'}
        LI=X.ents(X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F))
        for n,par,q in LI:
            t=X.tr(q); m=re.match(r'(o\d{4})_?',n)
            if par<0 and m and t and m[1] not in base_k and not m[1].startswith('o050'): p=X.place(t); PL.setdefault(m[1],[]).append((p['ue_pos_cm'],yaw(p['ue_axis_x'])))
        E.fit(L['obj'],PL)
        json.dump({k:v for k,v in OB.items() if k not in LO},open(OUT+'objects_add.json','w'),separators=(',',':')); json.dump(co,open(OUT+'corpses.json','w'),indent=0)
        print('corpses',len(co),'without treasure id',[c['n'] for c in co if c['ent']<=0],'| new kinds',[k for k in OB if k not in LO])
    else:
        for o in L['obj']: o['yaw']=o.pop('rot')[1]
    txt={}
    for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
        m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
        if m and m[1] not in EV['text'] and re.search(r'\b%s\b'%m[1],own): txt[m[1]]=m[2].replace('\\n','\n')
    json.dump({'text':txt,'levels':{KEY:L}},open(OUT+'ev_add.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False)
    print('objects',len(L['obj']),'regions',len(L['reg']),'new texts',len(txt),'kinds',collections.Counter(o['n'] for o in L['obj']).most_common(12))
    u=collections.Counter(re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',own+'\n'+shared)); V=[]
    for n,c in u.most_common():
        h=have.get(n); V.append(dict(verb=n,times=c,times_in_live=len(re.findall(r'[:.] *%s *\('%n,livelua)),where=h[0] if h else None,code=h[1][:160] if h else next((f for f,t in cpp.items() if '"%s"'%n in t),None)))
    json.dump(V,open(OUT+'_build/verbs.json','w'),indent=0); print('verbs',len(V),'not in C++',[(v['verb'],v['times']) for v in V if not v['where'] and not v['code']])
    Fn,_=E.funcs(own); TD=[]
    for fn,body in Fn.items():
        q=[int(x) for x in re.findall(r'IsSuccessQWC *\( *(\d+)',body)]; ad=re.findall(r'(?:Synchro)?AddQWC *\( *([^)]*)\)',body)
        if not q and not ad: continue
        calls=[(m[1],m[2].strip()) for m in re.finditer(r'proxy *: *(\w+) *\(([^()]*(?:\([^()]*\))?[^()]*)\)',body) if m[1] not in('IsSuccessQWC','NotNetMessage_begin','NotNetMessage_end','IsClient')]
        br=[]; Ls=body.split('\n')
        st=[]
        for i,l in enumerate(Ls):
            if 'IsSuccessQWC' not in l: continue
            k=i
            while k>i-6 and not re.match(r' *(if|elseif)\b',Ls[k]): k-=1
            if re.match(r' *(if|elseif)\b',Ls[k]) and k not in st: st.append(k)
        for i in st:
            l=Ls[i]
            cond=[l.strip()]; j=i
            while not re.search(r'\bthen\b',re.sub(r'"[^"]*"','',Ls[j])): j+=1; cond.append(Ls[j].strip())
            d=1; yes=[]; no=[]; cur=yes; k=j+1
            while k<len(Ls) and d>0:
                t=re.sub(r'"[^"]*"','',Ls[k]); 
                if d==1 and re.match(r' *(else|elseif)\b',t): cur=no
                d+=len(re.findall(r'\b(?:function|if|do|repeat)\b',t))-len(re.findall(r'\b(?:end|until)\b',t))
                if d>0: cur.append(Ls[k].strip())
                k+=1
            cl=lambda L:[m[1]+'('+m[2].strip()+')' for m in re.finditer(r'(?:proxy *: *)?(\w+) *\(([^()]*(?:\([^()]*\))?[^()]*)\)','\n'.join(L)) if m[1] not in('print','if')]
            br.append(dict(line=i,condition=' '.join(cond),when_passed=cl(yes),otherwise=cl(no)))
        TD.append(dict(function=fn,tests=[dict(id=i,world_from=JU[i]['areaJudgeUnderWB'],world_to=JU[i]['areaJudgeTopWB'],char_from=JU[i]['pcJudgeUnderWB'],char_to=JU[i]['pcJudgeTopWB']) if i in JU else dict(id=i,row=None) for i in dict.fromkeys(q)],
            changes=[dict(args=a,row=CH.get(int(a.split(',')[0])) if a.split(',')[0].strip().isdigit() else None) for a in ad],branches=br,calls=calls,
            verbs_missing=sorted({c for c,_ in calls if c not in have and not any('"%s"'%c in t for t in cpp.values())})))
    json.dump(dict(note='READ: functions of the original script with IsSuccessQWC (tests: world tendency WB from/to, QwcJudge rows) or AddQWC (changes, QwcChange rows); calls = every proxy call in that function. C++: IsSuccessQWC is there, but Ds::WorldOf knows only Boletaria (Storms -> -1 => every test false)',functions=TD),open(OUT+'tendency.json','w',encoding='utf8'),indent=1,ensure_ascii=False)
    print('tendency functions',[(t['function'],[x['id'] for x in t['tests']],len(t['changes'])) for t in TD])
