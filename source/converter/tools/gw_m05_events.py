import sys,os,json,re,collections,math,struct,builtins,io; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import events_build as E
R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'
def unblock(t):
    o=[]; i=0
    while True:
        k=t.find('--[[',i)
        if k<0: o.append(t[i:]); break
        ls=t.rfind('\n',0,k)+1; pre=t[ls:k]
        if '--' in re.sub(r'"[^"]*"','',pre): j=t.find('\n',k); j=len(t) if j<0 else j; o.append(t[i:j]); i=j; continue
        o.append(t[i:k]); d=0; j=k+2
        while j<len(t):
            if t.startswith('[[',j): d+=1; j+=2
            elif t.startswith(']]',j):
                d-=1; j+=2
                if d==0: break
            else: j+=1
        o.append('\n'*t.count('\n',k,j)); i=j
    return ''.join(o)
_read=E.read
def read(f):
    b=open(E.S+f,'rb').read().decode('cp932','replace').replace('\r','')
    if '--[[' not in b: return _read(f)
    u=unblock(b); real=builtins.open
    def fake(n,*a,**k):
        if n==E.S+f: return io.BytesIO(u.encode('cp932','replace'))
        return real(n,*a,**k)
    builtins.open=fake
    try: return _read(f)
    finally: builtins.open=real
E.read=read
WL='warp_list ={GO_TO_WARP_OUJOU,GO_TO_WARP_FURUTORIDE,GO_TO_WARP_ROUJOU,GO_TO_WARP_FUJOU,GO_TO_WARP_KOUDOU,GO_TO_WARP_HOKUGEN};'
assert WL in open(LIVE+'ev_Boletaria.lua',encoding='utf8').read()
PARTS=[('m05_00','Valley51'),('m05_01','Valley52'),('m05_02','Valley53')]
EV=json.load(open(LIVE+'ev.json',encoding='utf8')); LO=json.load(open(LIVE+'objects.json'))
QJ={r['id']:r for r in json.load(open(R+'export_bol/data/QwcJudge.json'))}
cpp={n:open(R+'NexusUE/Source/NexusUE/'+n,encoding='utf8',errors='replace').read() for n in os.listdir(R+'NexusUE/Source/NexusUE') if n.endswith('.cpp')}; have={}
for n,t in cpp.items():
    for m in re.finditer(r'VERB\("(\w+)"\)([^\n]*)',t): have[m[1]]=(n,m[2].strip())
G,_=E.funcs(E.read('global_event.lua'))
def blocks(fn_text):
    L=fn_text.split('\n'); r=[]
    for i,l in enumerate(L):
        for m in re.finditer(r'IsSuccessQWC *\( *(\d+) *\) *(==|~=)? *(true|false)?',l):
            if not re.match(r' *(if|elseif)\b',l): r.append((int(m[1]),None,l.strip(),'')); continue
            neg=(m[2]=='==' and m[3]=='false') or (m[2]=='~=' and m[3]=='true'); d=0; th=[]; el=[]; cur=th
            for j in range(i,len(L)):
                t=re.sub(r'"[^"]*"','',L[j]); k=j>i and d==1 and re.match(r' *(else|elseif)\b',t)
                if k: cur=el
                d+=len(re.findall(r'\b(?:function|if|do|repeat)\b',t))-len(re.findall(r'\b(?:end|until)\b',t))
                if j>i: cur.append(L[j])
                if d<=0: break
            if neg: th,el=el,th
            r.append((int(m[1]),neg,'\n'.join(th),'\n'.join(el)))
    return r
def does(t): return dict(verbs=sorted(collections.Counter(re.findall(r'proxy *: *(\w+)',t)).items()),calls=sorted(set(re.findall(r'(?<![\w.:])((?:OnEvent|Check|Second|Boss)\w*|[A-Z]\w+) *\(',t))-{'IsSuccessQWC'}),ids=sorted({int(x) for x in re.findall(r'[(,]\s*(\d{3,6})\b',t)}))
def glob_(t): return {k:v for k,v in re.findall(r'(?m)^(\w+) *= *([^\n;]+)',t) if v.count('{')==v.count('}')}
base=''
for lv,KEY in PARTS:
    F=lv+'_00_00'; OUT=R+'export_%s/game/'%lv; os.makedirs(OUT+'_build',exist_ok=True); print('=====',lv,KEY)
    s,need=E.script(F)
    assert len(re.findall(r'(?m)^ *warp_list *=.*$',s))==1; s=re.sub(r'(?m)^ *warp_list *=.*$',WL,s)
    own=E.read(F+'.lua')+'\n'+E.read(F+'_eventboss.lua'); O,_=E.funcs(own)
    if not base:
        open(OUT+'ev_Valley.lua','w',encoding='utf8',newline='\n').write(s); ownf=''; extra=list(need); both=s
        print('world script ev_Valley.lua',len(s.split('\n')),'lines; shared functions',len(need)); twice=[]
    else:
        open(OUT+'ev_%s.lua'%KEY,'w',encoding='utf8',newline='\n').write(s)
        fl=set(re.findall(r'(?m)^ *function +(\w+)',base)); extra=[n for n in need if n not in fl]
        gl,g2=glob_(base),glob_(s); newg={k:v for k,v in g2.items() if k not in gl}; diff=[(k,gl[k],v) for k,v in g2.items() if k in gl and gl[k].strip()!=v.strip()]
        print('globals the world script lacks',len(newg),'| same name other value',diff[:10]); twice=sorted(set(O)&fl)
        print('own functions',len(O),'already in the world script',twice,'| shared functions still needed',extra)
        ownf='\n'.join('%s = %s;'%x for x in newg.items())+'\n'+'\n'.join(G[n] for n in extra)+'\n'+own+'\n'
        open(OUT+'ev_%s_own.lua'%KEY,'w',encoding='utf8',newline='\n').write(ownf); both=base+'\n'+ownf
        BF,_=E.funcs(base); print('written twice with other body (the later one wins in one Lua state)',[n for n in twice if BF.get(n,'').strip()!=O[n].strip()])
    open(OUT+'_build/ev_both.lua','w',encoding='utf8',newline='\n').write(both)
    df=set(re.findall(r'function +(\w+)',both)); ca=set(re.findall(r'(?<![\w.:])(\w+) *\(',own))-{'function','if','and','or','not','while','return','elseif','for','until'}
    print('called but nowhere',sorted(ca-df)); print('named but nowhere',sorted(x for x in set(re.findall(r'"(\w+)"',own)) if re.match('OnEvent|Check|Boss|Second|Initialize',x) and x not in df))
    src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E)); assert src[a:b].count('export_bol/obj')==1
    exec(src[a:b].replace('export_bol/obj','export_%s/game/obj'%lv),g); OB,PL=g['port']()
    import obj_export as X
    W=X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F); yaw=lambda a:round(math.degrees(math.atan2(a[1],a[0])),2)
    co=[]; LI=X.ents(W); bse=set(PL)-{'o0300','o0400','o5995'}
    for j,(n,par,q) in enumerate(LI):
        t=X.tr(q); m=re.match(r'(o\d{4})_?',n)
        if par<0 and m and t:
            p=X.place(t)
            if m[1] not in bse: PL.setdefault(m[1],[]).append((p['ue_pos_cm'],yaw(p['ue_axis_x'])))
            d=next((x for x in LI if x[1]==j and x[0]=='generic_dead_body'),None)
            if d:
                z=[x.decode().split('/')[-1] for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani)',d[2])]
                co.append(dict(n=n,model='o0500_'+re.sub('^o0500_','',next(x for x in z if x.endswith('cmdl'))[:-5]),clip=next((x for x in z if x.endswith('cani')),'')[:-5],pos=p['ue_pos_cm'],yaw=yaw(p['ue_axis_x']),x=p['ue_axis_x'],y=p['ue_axis_y'],z=p['ue_axis_z']))
    L=E.level(F); E.fit(L['obj'],PL)
    import map_data as M; b_,o_=M.sections(F); name={}
    for e in o_['PARTS_PARAM_ST']:
        if struct.unpack_from('<I',b_,e+8)[0]==1: name[b_[e+struct.unpack_from('<Q',b_,e)[0]:].split(b'\0',1)[0].decode('cp932')]=struct.unpack_from('<i',b_,e+struct.unpack_from('<Q',b_,e+0x68)[0])[0]
    for c in co: c['ent']=name.get(c['n'],name.get(re.sub(r'_0000$','',c['n']),0))
    txt={}
    for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
        m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
        if m and m[1] not in EV['text']: txt[m[1]]=m[2].replace('\\n','\n')
    json.dump({'text':txt,'levels':{KEY:L}},open(OUT+'ev_add.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False)
    json.dump({k:v for k,v in OB.items() if k not in LO},open(OUT+'objects_add.json','w'),separators=(',',':')); json.dump(co,open(OUT+'corpses.json','w'),indent=0)
    ck={c['n'][:5] for c in co}; nomodel=sorted({o['n'] for o in L['obj'] if o['n'] not in LO and o['n'] not in OB and o['n'] not in ck})
    print('objects',len(L['obj']),'regions',len(L['reg']),'new kinds',len([k for k in OB if k not in LO]),'kinds with ids but no model here',nomodel,'corpses',len(co),'without treasure id',[c['n'] for c in co if c['ent']<=0],'new texts',len(txt))
    shared='\n'.join(G[n] for n in extra); u=collections.Counter(re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',own+'\n'+shared)); V=[]
    for n,c in u.most_common():
        h=have.get(n); V.append(dict(verb=n,times=c,times_in_world=len(re.findall(r'[:.] *%s *\('%n,base)),where=h[0] if h else None,code=(h[1][:160] or '(VERB written over several lines)') if h else next((f for f,t in cpp.items() if '"%s"'%n in t),None)))
    json.dump(V,open(OUT+'_build/verbs.json','w'),indent=0)
    for v in V: print(v['times'],v['times_in_world'],v['verb'],'|',v['where'],'|',v['code'])
    print('VERBS',len(V),'not in C++',len([v for v in V if not v['code']]),[(v['verb'],v['times']) for v in V if not v['code']])
    TD=[]
    for fn,body in O.items():
        for q,neg,th,el in blocks(body):
            j=QJ.get(q,{}); TD.append(dict(function=fn,test=q,judge=dict(name=j.get('name'),area_wb=[j.get('areaJudgeUnderWB'),j.get('areaJudgeTopWB')],pc_wb=[j.get('pcJudgeUnderWB'),j.get('pcJudgeTopWB')],area_lr=[j.get('areaJudgeUnderLR'),j.get('areaJudgeTopLR')]),
                written_as_negated=neg,when_true=does(th),when_false=does(el),text_true=th,text_false=el))
    json.dump(dict(note='READ: every IsSuccessQWC test of the part script; when_true = the side run when the area tendency is inside judge.area_wb (QwcJudge row). The sides are wrong where the test is joined with or/and.',branches=TD),open(OUT+'tendency.json','w',encoding='utf8'),indent=1,ensure_ascii=False)
    for t in TD: print('QWC',t['test'],t['judge'],t['function'],'true:',t['when_true']['verbs'],t['when_true']['ids'],'| false:',t['when_false']['verbs'],t['when_false']['ids'])
    base=both
