import sys,os,json,re,collections,math,struct; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import events_build as E
R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'; NM=json.load(open(T+'lv_names.json')); WORLD='Latria'; ORDER=['m04_00','m04_01','m04_02']
WL='warp_list ={GO_TO_WARP_OUJOU,GO_TO_WARP_FURUTORIDE,GO_TO_WARP_ROUJOU,GO_TO_WARP_FUJOU,GO_TO_WARP_KOUDOU,GO_TO_WARP_HOKUGEN};'
assert WL in open(LIVE+'ev_Boletaria.lua',encoding='utf8').read()
def LSTRIP(t):
    o=[]; i=0; n=len(t); q=None
    while i<n:
        c=t[i]
        if q:
            o.append(c)
            if c=='\\' and i+1<n: o.append(t[i+1]); i+=2; continue
            if c==q or c=='\n': q=None
            i+=1; continue
        if c in'"\'': q=c; o.append(c); i+=1; continue
        if t.startswith('--[[',i):
            d=1; i+=4
            while i<n and d:
                if t.startswith('[[',i): d+=1; i+=2
                elif t.startswith(']]',i): d-=1; i+=2
                else: i+=1
            continue
        if t.startswith('--',i):
            j=t.find('\n',i); o.append(t[i:j] if j>=0 else t[i:]); i=j if j>=0 else n; continue
        o.append(c); i+=1
    return ''.join(o)
_src=open(T+'events_build.py',encoding='utf8').read(); _a="s=re.sub(r'--\\[\\[.*?\\]\\]','',s,flags=re.S)"; assert _src.count(_a)==1,_a
_r=_src[_src.index('def read(f):'):_src.index('def funcs(s):')].replace(_a,'s=LSTRIP(s)'); E.LSTRIP=LSTRIP; exec(_r,E.__dict__)
G,_=E.funcs(E.read('global_event.lua'))
cpp={n:open(R+'NexusUE/Source/NexusUE/'+n,encoding='utf8',errors='replace').read() for n in os.listdir(R+'NexusUE/Source/NexusUE') if n.endswith(('.cpp','.h'))}; HAVE={}
for n,t in cpp.items():
    for m in re.finditer(r'VERB\("(\w+)"\)([^\n]*)',t): HAVE[m[1]]=(n,m[2].strip())
NOOP=set()
for n in('DsEventVerbs.cpp','DsEvents.cpp'):
    t=cpp.get(n,'')
    for m in re.finditer(r'for \(const TCHAR\* X : \{([^}]*)\}\)([^\n]*)',t):
        for v in re.findall(r'TEXT\("(\w+)"\)',m[1]): HAVE.setdefault(v,(n,('list: '+m[2].strip())[:160]))
    for m in re.finditer(r'(?:Same\(|Mt == )TEXT\("(\w+)"\)',t): HAVE.setdefault(m[1],(n,'alias / param verb'))
    k=t.find('have no meaning here')
    if k>0: NOOP|=set(re.findall(r'TEXT\("(\w+)"\)',t[k:t.index('})',k)]))
QJ={r['id']:r for r in json.load(open(R+'export_bol/data/QwcJudge.json',encoding='utf8'))}; PPL=json.load(open(LIVE+'ppl.json',encoding='utf8'))
def out(lv): return R+'export_%s/game/'%lv
def glob_(t): return dict(re.findall(r'(?m)^(\w+) *= *([^\n;]+)',t))
def prep(F):
    s,need=E.script(F); s=re.sub(r'(?m)^ *warp_list *=.*$','',s); k=re.search(r'(?m)^function ',s).start(); return s[:k]+WL+'\n'+s[k:],need
def yaw(a): return round(math.degrees(math.atan2(a[1],a[0])),2)
def tendency(own,lv):
    L=own.split('\n'); B=[]; fn=None
    for i,l in enumerate(L):
        m=re.match(r'function +(\w+)',l)
        if m: fn=m[1]
        if not re.search(r'IsSuccessQWC|GetLocalQWC',l) or not re.match(r' *(if|elseif|or|and)\b',l) and 'if' not in l: continue
        j=i; c=l
        while not re.search(r'\bthen\b',L[j]): j+=1; c+=' '+L[j].strip()
        k=j+1; d=1; body=[]
        while k<len(L) and d>0:
            t=re.sub(r'"[^"]*"','',L[k]); d+=len(re.findall(r'\b(?:function|if|do|repeat)\b',t))-len(re.findall(r'\b(?:end|until)\b',t))
            if d==1 and re.match(r' *else\b',L[k]): body.append('--else--')
            elif d>0: body.append(L[k].strip())
            k+=1
        tests=[int(x) for x in re.findall(r'IsSuccessQWC\( *(\d+)',c)]; rng=re.findall(r'GetLocalQWC\( *(\d+) *\) *([<>=]+) *(-?\d+)',c)
        calls=[(m_[0],m_[1]) for b in body for m_ in re.findall(r'(?:proxy|param) *: *(\w+) *\(([^;]*)\)',b)]
        ents=sorted({int(a.split(',')[0]) for v,a in calls if re.match(r' *\d+ *,| *\d+ *$',a)}|{int(x) for b in body for x in re.findall(r'\w+ *\( *proxy *, *(\d+)',b)})
        el=body.index('--else--') if '--else--' in body else len(body)
        B.append(dict(part=lv,function=fn,line=i+1,test=re.sub(r'\s+',' ',c.strip()),judges={str(t):dict(white_black_from=QJ.get(t,{}).get('areaJudgeUnderWB'),to=QJ.get(t,{}).get('areaJudgeTopWB'),in_live_ppl_judge=str(t) in PPL['judge']) for t in tests},
            local_qwc_ranges=[[int(a),o,int(v)] for a,o,v in rng],then=body[:el],else_=body[el+1:],verbs=sorted({v for v,_ in calls}),verbs_missing_in_cpp=sorted({v for v,_ in calls if v not in HAVE}),entities=ents))
    return B
def main(lv):
    F=lv+'_00_00'; KEY=NM[lv]; OUT=out(lv); os.makedirs(OUT+'_build',exist_ok=True); s,need=prep(F)
    own=E.read(F+'.lua')+'\n'+E.read(F+'_eventboss.lua')
    if lv==ORDER[0]:
        open(OUT+'ev_%s.lua'%WORLD,'w',encoding='utf8',newline='\n').write(s); base='';extra=list(need); ownfile=None
        print(lv,'base script ev_%s.lua'%WORLD,len(s.split('\n')),'lines; shared functions',len(need))
    else:
        base=open(out(ORDER[0])+'ev_%s.lua'%WORLD,encoding='utf8').read()
        for p in ORDER[1:ORDER.index(lv)]: base+='\n'+open(out(p)+'ev_%s_own.lua'%NM[p],encoding='utf8').read()
        open(OUT+'ev_%s.lua'%KEY,'w',encoding='utf8',newline='\n').write(s)
        fl=set(re.findall(r'(?m)^ *function +(\w+)',base)); O,_=E.funcs(own); extra=[n for n in need if n not in fl]
        gl,g2=glob_(base),glob_(s); newg={k:v for k,v in g2.items() if k not in gl}
        print(lv,'globals the base lacks',newg,'| same name other value',[(k,gl[k],v) for k,v in g2.items() if k in gl and gl[k].strip()!=v.strip()][:10])
        print(' own functions',len(O),'also in the base (the later one wins in Lua)',sorted(set(O)&fl),'| shared functions still needed',extra)
        ownfile=OUT+'ev_%s_own.lua'%KEY
        open(ownfile,'w',encoding='utf8',newline='\n').write('\n'.join('%s = %s;'%x for x in newg.items())+'\n'+'\n'.join(G[n] for n in extra)+'\n'+own+'\n')
        open(OUT+'_build/ev_joined.lua','w',encoding='utf8',newline='\n').write(base+'\n'+open(ownfile,encoding='utf8').read())
    whole=(base+'\n' if base else '')+(open(ownfile,encoding='utf8').read() if ownfile else s); df=set(re.findall(r'function +(\w+)',whole))
    ca=set(re.findall(r'(?<![\w.:])(\w+) *\(',own))-{'function','if','and','or','not','while','return','elseif','for','until'}
    print(' called but nowhere',sorted(ca-df)); print(' named but nowhere',sorted(x for x in set(re.findall(r'"(\w+)"',own)) if re.match('OnEvent|Check|Boss|Second|Initialize',x) and x not in df))
    import obj_export as X
    LI=X.ents(X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F)); PL={}; co=[]
    for j,(n,par,q) in enumerate(LI):
        t=X.tr(q); m=re.match(r'(o\d{4})_?',n)
        if par<0 and m and t:
            p=X.place(t); PL.setdefault(m[1],[]).append((p['ue_pos_cm'],yaw(p['ue_axis_x'])))
            if m[1] in('o0500','o0502','o0503','o0504'):
                d=next(x for x in LI if x[1]==j and x[0]=='generic_dead_body'); z=[x.decode().split('/')[-1] for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani)',d[2])]
                co.append(dict(n=n,model='o0500_'+re.sub('^o0500_','',next(x for x in z if x.endswith('cmdl'))[:-5]),clip=next(x for x in z if x.endswith('cani'))[:-5],pos=p['ue_pos_cm'],yaw=yaw(p['ue_axis_x']),x=p['ue_axis_x'],y=p['ue_axis_y'],z=p['ue_axis_z']))
    L=E.level(F); E.fit(L['obj'],PL)
    import map_data as M; b_,o_=M.sections(F); name={}
    for e in o_['PARTS_PARAM_ST']:
        if struct.unpack_from('<I',b_,e+8)[0]==1: name[b_[e+struct.unpack_from('<Q',b_,e)[0]:].split(b'\0',1)[0].decode('cp932')]=struct.unpack_from('<i',b_,e+struct.unpack_from('<Q',b_,e+0x68)[0])[0]
    for c in co: c['ent']=name.get(c['n'],0)
    OB={}; LO=json.load(open(LIVE+'objects.json'))
    if os.path.exists(OUT+'obj/objects.json'):
        src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E)); fs=src[a:b].replace("'E:/DemonsSouls/source/nexus_ue/export_bol/obj/objects.json'",repr(OUT+'obj/objects.json'))
        fs=fs.replace("    for o in J['fog']:","    for o in []:"); exec(fs,g); OB,_=g['port']()
        J=json.load(open(OUT+'obj/objects.json'))
        for f in J['fog']:
            if not f['card_width_height_m']: continue
            w,h=f['card_width_height_m']; e=OB.setdefault(f['kind'],{'marks':{},'size':[w*100,20,h*100]}); e.setdefault('size_by_ent',{})[str(f['ent'])]=[w*100,20,h*100]; e.setdefault('effect_by_ent',{})[str(f['ent'])]=f['effect']
    EV=json.load(open(LIVE+'ev.json',encoding='utf8')); txt={}
    for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
        m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
        if m and m[1] not in EV['text']: txt[m[1]]=m[2].replace('\\n','\n')
    used=set(re.findall(r'\b(10010\d{3})\b',own)); txt={k:v for k,v in txt.items() if k in used}
    json.dump({'text':txt,'levels':{KEY:L}},open(OUT+'ev_add.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False)
    json.dump({k:v for k,v in OB.items() if k not in LO},open(OUT+'objects_add.json','w'),separators=(',',':')); json.dump(co,open(OUT+'corpses.json','w'),indent=0)
    print(' objects',len(L['obj']),'regions',len(L['reg']),'objects_add kinds',len([k for k in OB if k not in LO]),'corpses',len(co),'without treasure id',[c['n'] for c in co if c['ent']<=0],'new texts',sorted(txt),'prompt texts not anywhere',sorted(x for x in used if x not in EV['text'] and x not in txt))
    shared='\n'.join(G[n] for n in extra); u=collections.Counter(re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',own+'\n'+shared)); V=[]
    for n,c in u.most_common():
        h=HAVE.get(n); V.append(dict(verb=n,times=c,where=h[0] if h else None,does_nothing=n in NOOP,code=h[1][:160] if h else next((f for f,t in cpp.items() if '"%s"'%n in t),None)))
    json.dump(V,open(OUT+'_build/verbs.json','w'),indent=0); miss=[v for v in V if not v['where']]
    print(' verbs',len(V),'missing in C++',len(miss),', '.join('%s %d'%(v['verb'],v['times']) for v in miss))
    raw=open(E.S+F+'.lua','rb').read().decode('cp932','replace')+'\n'+open(E.S+F+'_eventboss.lua','rb').read().decode('cp932','replace'); dead=[]
    for m in re.finditer(r'--\[\[.*?\]\]',raw,re.S):
        if 'QWC' in m[0]: dead.append(dict(line=raw[:m.start()].count('\n')+1,tests=re.findall(r'(?:IsSuccessQWC|GetLocalQWC)\( *\d+ *\)[^\n]*',m[0])[:6],note='inside --[[ ]] in the original: never runs'))
    TD=tendency(own,lv); json.dump({'branches':TD,'commented_out':dead},open(OUT+'tendency.json','w',encoding='utf8'),ensure_ascii=False,indent=1)
    print(' tendency branches',len(TD),'commented out',len(dead),[(t['function'],list(t['judges']) or t['local_qwc_ranges'],t['entities'][:8],t['verbs_missing_in_cpp']) for t in TD])
if __name__=='__main__':
    for lv in sys.argv[1:] or ORDER: main(lv)
