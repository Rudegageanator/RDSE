import sys,os,json,re,collections,math,struct; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import events_build as E
def unlong(s):
    o=[]; i=0; n=len(s)
    while i<n:
        c=s[i]
        if c in '"\'':
            j=i+1
            while j<n and s[j]!=c and s[j]!='\n': j+=2 if s[j]=='\\' else 1
            o.append(s[i:j+1]); i=j+1; continue
        if s.startswith('--[[',i):
            d=0; k=i+2
            while k<n:
                if s.startswith('[[',k): d+=1; k+=2
                elif s.startswith(']]',k):
                    d-=1; k+=2
                    if d==0: break
                else: k+=1
            o.append('\n'*s.count('\n',i,k)); i=k; continue
        if s.startswith('--',i):
            k=s.find('\n',i); k=n if k<0 else k; o.append(s[i:k]); i=k; continue
        o.append(c); i+=1
    return ''.join(o)
def read(f):
    t=open(E.S+f,'rb').read().decode('cp932','replace').replace('\r','')
    return _rest(unlong(t))
import inspect as _in
_src=_in.getsource(E.read); _k="s=re.sub(r'--\\[\\[.*?\\]\\]','',s,flags=re.S); o=[]"; assert _src.count(_k)==1,_k
_src=_src.replace("def read(f):","def _rest(s):").replace("s=open(S+f,'rb').read().decode('cp932','replace').replace('\\r',''); "+_k,"o=[]"); assert 'open(' not in _src,_src[:300]
_g=dict(vars(E)); exec(_src,_g); _rest=_g['_rest']
E.read=read
R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'; NM=json.load(open(T+'lv_names.json')); LV=sys.argv[1]; KEY=NM[LV]; F=LV+'_00_00'; OUT=R+'export_%s/game/'%LV; os.makedirs(OUT+'_build',exist_ok=True)
s,need=E.script(F); s=re.sub(r'(?m)^ *warp_list *=.*$','',s)
WL='warp_list ={GO_TO_WARP_OUJOU,GO_TO_WARP_FURUTORIDE,GO_TO_WARP_ROUJOU,GO_TO_WARP_FUJOU,GO_TO_WARP_KOUDOU,GO_TO_WARP_HOKUGEN};'
assert WL.replace(' ','') in open(LIVE+'ev_Boletaria.lua',encoding='utf8').read().replace(' ','')
k=re.search(r'(?m)^function ',s).start(); s=s[:k]+WL+'\n'+s[k:]
own=E.read(F+'.lua')+'\n'+E.read(F+'_eventboss.lua'); G,_=E.funcs(E.read('global_event.lua'))
B0=R+'export_m06_00/game/ev_Stonefang.lua'; B1=R+'export_m06_01/game/ev_Stonefang22_own.lua'
if LV=='m06_00':
    open(B0,'w',encoding='utf8',newline='\n').write(s); live=''; extra=[]; newg={}
else:
    open(OUT+'ev_%s.lua'%KEY,'w',encoding='utf8',newline='\n').write(s)
    live=open(B0,encoding='utf8').read()+('\n'+open(B1,encoding='utf8').read() if LV=='m06_02' else '')
    fl=set(re.findall(r'(?m)^ *function +(\w+)',live)); O,_=E.funcs(own); extra=[n for n in need if n not in fl]
    def glob_(t): return dict(re.findall(r'(?m)^(\w+) *= *([^\n;]+)',t))
    gl,g2=glob_(live),glob_(s); newg={k:v for k,v in g2.items() if k not in gl}; print('globals the base lacks',len(newg),list(newg)[:20],'| same name other value',[(k,gl[k],v) for k,v in g2.items() if k in gl and gl[k].strip()!=v.strip()][:10])
    print('own functions',len(O),'already in the base',sorted(set(O)&fl),'| shared functions still needed',extra)
    open(OUT+'ev_%s_own.lua'%KEY,'w',encoding='utf8',newline='\n').write('\n'.join('%s = %s;'%x for x in newg.items())+'\n'+'\n'.join(G[n] for n in extra)+'\n'+own+'\n')
    open(OUT+'_build/ev_joined.lua','w',encoding='utf8',newline='\n').write(live+'\n'+open(OUT+'ev_%s_own.lua'%KEY,encoding='utf8').read())
both=(live or s)+'\n'+own; df=set(re.findall(r'function +(\w+)',both+'\n'+'\n'.join(G[n] for n in extra))); ca=set(re.findall(r'(?<![\w.:])(\w+) *\(',own))-{'function','if','and','or','not','while','return','elseif','for','until'}
print('called but nowhere',sorted(ca-df)); print('named but nowhere',sorted(x for x in set(re.findall(r'"(\w+)"',own)) if re.match('OnEvent|Check|Boss|Second|Initialize',x) and x not in df))
src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E)); exec(src[a:b].replace('export_bol/obj','export_%s/game/obj'%LV),g); OB,PL=g['port']()
J=json.load(open(OUT+'obj/objects.json'))
for f in J['fog']:
    if sum(x['name']==f['name'] for x in J['fog'])>1: OB[f['name']].setdefault('size_by_entity',{})[str(f['entity'])]=[f['card_width_height_m'][0]*100,20,f['card_width_height_m'][1]*100]
    OB[f['name']]['effect']=f['effect']; OB[f['name']].setdefault('which',{})[str(f['entity'])]=f['which']
import obj_export as X
W=X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F); yaw=lambda a:round(math.degrees(math.atan2(a[1],a[0])),2)
co=[]; LI=X.ents(W); base=set(PL)-{'o0300','o0400','o5995'}
for j,(n,par,q) in enumerate(LI):
    t=X.tr(q); m=re.match(r'(o\d{4})_?',n)
    if par<0 and m and t:
        p=X.place(t)
        if m[1] not in base: PL.setdefault(m[1],[]).append((p['ue_pos_cm'],yaw(p['ue_axis_x'])))
        if m[1] in('o0500','o0501','o0502','o0503'):
            d=next((x for x in LI if x[1]==j and x[0]=='generic_dead_body'),None)
            if d is None: print('corpse without body',n); continue
            z=[x.decode().split('/')[-1] for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani)',d[2])]; co.append(dict(n=n,model='o0500_'+re.sub('^o0500_','',next(x for x in z if x.endswith('cmdl'))[:-5]),clip=next(x for x in z if x.endswith('cani'))[:-5],pos=p['ue_pos_cm'],yaw=yaw(p['ue_axis_x']),x=p['ue_axis_x'],y=p['ue_axis_y'],z=p['ue_axis_z']))
L=E.level(F); E.fit(L['obj'],PL)
import map_data as M; b_,o_=M.sections(F); name={}
for e in o_['PARTS_PARAM_ST']:
    if struct.unpack_from('<I',b_,e+8)[0]==1: name[b_[e+struct.unpack_from('<Q',b_,e)[0]:].split(b'\0',1)[0].decode('cp932')]=struct.unpack_from('<i',b_,e+struct.unpack_from('<Q',b_,e+0x68)[0])[0]
for c in co: c['ent']=name.get(c['n'],0)
EV=json.load(open(LIVE+'ev.json',encoding='utf8')); txt={}
for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
    m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
    if m and m[1] not in EV['text']: txt[m[1]]=m[2].replace('\\n','\n')
used=set(re.findall(r'\b(\d{8})\b',own))|set(re.findall(r'\b(\d{5,8})\b',own)); txt={k:v for k,v in txt.items() if k in used}
json.dump({'text':txt,'levels':{KEY:L}},open(OUT+'ev_add.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); LO=json.load(open(LIVE+'objects.json'))
json.dump({k:v for k,v in OB.items() if k not in LO},open(OUT+'objects_add.json','w'),separators=(',',':')); json.dump(co,open(OUT+'corpses.json','w'),indent=0)
print('objects',len(L['obj']),'regions',len(L['reg']),'new kinds',[k for k in OB if k not in LO],'corpses',len(co),'without treasure id',[c['n'] for c in co if c['ent']<=0],'new texts used by the script',len(txt))
cpp={n:open(R+'NexusUE/Source/NexusUE/'+n,encoding='utf8',errors='replace').read() for n in (os.listdir(R+'NexusUE/Source/NexusUE') if os.path.isdir(R+'NexusUE/Source/NexusUE') else ()) if n.endswith('.cpp')}; have={}
for n,t in cpp.items():
    for m in re.finditer(r'VERB\("(\w+)"\)([^\n]*)',t): have[m[1]]=(n,m[2].strip())
shared='\n'.join(G[n] for n in extra) if LV!='m06_00' else '\n'.join(G[n] for n in need); u=collections.Counter(re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',own+'\n'+shared)); V=[]
for n,c in u.most_common():
    h=have.get(n); V.append(dict(verb=n,times=c,where=h[0] if h else None,code=h[1][:160] if h else next((f for f,t in cpp.items() if '"%s"'%n in t),None)))
json.dump(V,open(OUT+'_build/verbs.json','w'),indent=0)
print('verbs',len(V),'not in C++',sum(1 for v in V if not v['where'] and not v['code']),[ (v['verb'],v['times']) for v in V if not v['where'] and not v['code']])
