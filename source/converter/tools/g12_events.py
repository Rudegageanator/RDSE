import sys,os,json,re,collections; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import events_build as E
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_b12/game/'; LIVE=R+'NexusUE/Content/Ds/Data/'; KEY='Boletaria12'; F='m02_01_00_00'
s,need=E.script(F); s=re.sub(r'(?m)^ *warp_list *=.*$','',s)
WL='warp_list ={GO_TO_WARP_OUJOU,GO_TO_WARP_FURUTORIDE,GO_TO_WARP_ROUJOU,GO_TO_WARP_FUJOU,GO_TO_WARP_KOUDOU,GO_TO_WARP_HOKUGEN};'
live=open(LIVE+'ev_Boletaria.lua',encoding='utf8').read()
assert WL in live
k=re.search(r'(?m)^function ',s).start(); s=s[:k]+WL+'\n'+s[k:]
own=E.read(F+'.lua')+'\n'+E.read(F+'_eventboss.lua')
open(OUT+'ev_Boletaria12.lua','w',encoding='utf8',newline='\n').write(s)
fl=set(re.findall(r'(?m)^ *function +(\w+)',live)); O,_=E.funcs(own); G,_=E.funcs(E.read('global_event.lua')); extra=[n for n in need if n not in fl]
def glob(t): return dict(re.findall(r'(?m)^(\w+) *= *([^\n;]+)',t))
gl,g2=glob(live),glob(s); newg={k:v for k,v in g2.items() if k not in gl}; print('globals the live script lacks',newg,'| same name other value',[(k,gl[k],v) for k,v in g2.items() if k in gl and gl[k].strip()!=v.strip()][:10])
print('own functions',len(O),'already in the live script',sorted(set(O)&fl),'| shared functions still needed',extra)
open(OUT+'ev_Boletaria12_own.lua','w',encoding='utf8',newline='\n').write('\n'.join('%s = %s;'%x for x in newg.items())+'\n'+'\n'.join(G[n] for n in extra)+'\n'+own+'\n')
open(OUT+'_build/ev_both.lua','w',encoding='utf8',newline='\n').write(live+'\n'+open(OUT+'ev_Boletaria12_own.lua',encoding='utf8').read())
both=live+'\n'+own; df=set(re.findall(r'function +(\w+)',both+'\n'+'\n'.join(G[n] for n in extra))); ca=set(re.findall(r'(?<![\w.:])(\w+) *\(',own))-{'function','if','and','or','not','while','return','elseif','for','until'}
print('called but nowhere',sorted(ca-df)); print('named but nowhere',sorted(x for x in set(re.findall(r'"(\w+)"',own)) if re.match('OnEvent|Check|Boss|Second|Initialize',x) and x not in df))
src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E)); exec(src[a:b].replace('export_bol/obj','export_b12/game/obj'),g); OB,PL=g['port']()
import cgpr, obj_export as X
W=X.SCR+'worlds/m02_01_00_00/_cmn/m02_01_00_00_legacy_instances.cgpr'; yaw=lambda a:round(__import__('math').degrees(__import__('math').atan2(a[1],a[0])),2)
co=[]; LI=X.ents(W); base=set(PL)-{'o0300','o0400','o5995'}
for j,(n,par,q) in enumerate(LI):
    t=X.tr(q); m=re.match(r'(o\d{4})_?',n)
    if par<0 and m and t:
        p=X.place(t)
        if m[1] not in base: PL.setdefault(m[1],[]).append((p['ue_pos_cm'],yaw(p['ue_axis_x'])))
        if m[1] in('o0500','o0502','o0503'):
            d=next(x for x in LI if x[1]==j and x[0]=='generic_dead_body'); z=[x.decode().split('/')[-1] for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani)',d[2])]; co.append(dict(n=n,model='o0500_'+re.sub('^o0500_','',next(x for x in z if x.endswith('cmdl'))[:-5]),clip=next(x for x in z if x.endswith('cani'))[:-5],pos=p['ue_pos_cm'],yaw=yaw(p['ue_axis_x']),x=p['ue_axis_x'],y=p['ue_axis_y'],z=p['ue_axis_z']))
L=E.level(F); ids={o['id']:o for o in L['obj']}; E.fit(L['obj'],PL)
import map_data as M,struct; b_,o_=M.sections(F); name={}
for e in o_['PARTS_PARAM_ST']:
    if struct.unpack_from('<I',b_,e+8)[0]==1: name[b_[e+struct.unpack_from('<Q',b_,e)[0]:].split(b'\0',1)[0].decode('cp932')]=struct.unpack_from('<i',b_,e+struct.unpack_from('<Q',b_,e+0x68)[0])[0]
for c in co: c['ent']=name.get(c['n'],0)
EV=json.load(open(LIVE+'ev.json',encoding='utf8')); txt={}
for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
    m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
    if m and m[1] not in EV['text']: txt[m[1]]=m[2].replace('\\n','\n')
json.dump({'text':txt,'levels':{KEY:L}},open(OUT+'ev_add.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); LO=json.load(open(LIVE+'objects.json')); json.dump({k:v for k,v in OB.items() if k not in LO},open(OUT+'objects_add.json','w'),separators=(',',':')); json.dump(co,open(OUT+'corpses.json','w'),indent=0)
print([(o['id'],o['n'],o['pos'],o['yaw']) for o in L['obj'] if o['n'] not in('o0500','o0502','o0503')])
print('objects',len(L['obj']),'regions',len(L['reg']),'new kinds',[k for k in OB if k not in LO],'corpses',len(co),'without treasure id',[c['n'] for c in co if c['ent']<=0],'new texts',len(txt))
cpp={n:open(R+'NexusUE/Source/NexusUE/'+n,encoding='utf8',errors='replace').read() for n in os.listdir(R+'NexusUE/Source/NexusUE') if n.endswith('.cpp')}; have={}
for n,t in cpp.items():
    for m in re.finditer(r'VERB\("(\w+)"\)([^\n]*)',t): have[m[1]]=(n,m[2].strip())
shared='\n'.join(G[n] for n in extra); u=collections.Counter(re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',own+'\n'+shared)); V=[]
for n,c in u.most_common():
    h=have.get(n); V.append(dict(verb=n,times=c,times_in_11=len(re.findall(r'[:.] *%s *\('%n,live)),where=h[0] if h else None,code=h[1][:160] if h else next((f for f,t in cpp.items() if '"%s"'%n in t),None)))
json.dump(V,open(OUT+'_build/verbs.json','w'),indent=0)
for v in V: print(v['times'],v['times_in_11'],v['verb'],'|',v['where'],'|',v['code'])
