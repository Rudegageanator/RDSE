import sys,os,json,re,glob,struct
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'
LV=sys.argv[1]; F=LV+'_00_00'; OUT=R+'export_%s/game/obj/'%LV; os.makedirs(OUT,exist_ok=True)
FOGMAP={'m05_00':{'o5511':'m05_00_leechmonger_entry','o5512':'m05_00_leechmonger_exit','o5991':'m05_00_sec05_nesttower','o5990':'m05_00_sec07_lizardpath'},
        'm05_01':{'o5986':'m05_01_dirtycolossus_entry','o5987':'m05_01_dirtycolossus_exit','o5988':'m05_01_sec06_hangingwalkway','o5989':'m05_01_sec15_villagestart'},
        'm05_02':{'o5985':'m05_02_maidenastraea_entry'}}[LV]
FD=R.replace('source/nexus_ue/','')+'data/effects/particles/fogdoors/_cmn/'
import fogsize; FOGSIZE={o:fogsize.size('fd_'+n) for o,n in FOGMAP.items()}
s=open(T+'obj_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/%s/'"%F); sub('m02_00_00_00_legacy','%s_legacy'%F)
sub("'m02_00_sec*/_cmn/*.cgpr'","'%s_sec*/_cmn/*.cgpr'"%LV); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/%s_sec*.cgpr'"%LV); sub('o2120|o2290|o2291|o0140','o0140')
sub("fd_m02_00_%s","fd_%s",3); sub('fd_m02_00_[a-z0-9_]+:','fd_m0[0-9]_[0-9][0-9]_[a-z0-9_]+:')
sub("E=ents(R+'other/particles/fogdoors/_cmn/fd_%s.cgpr'%n)","E=ents(R+'other/particles/fogdoors/_cmn/fd_%s.cgpr'%n) if os.path.exists(R+'other/particles/fogdoors/_cmn/fd_%s.cgpr'%n) else [('Point_fog_none',0,b'')]")
sub("light=dict(pos=tr(L[2])[9:12],","light=None if not L[2] else dict(pos=tr(L[2])[9:12],")
s=re.sub(r"(?m)^FOG=.*$","FOG=FOGMAP",s)
sub("miss=[n for n,*_ in m['subs'] if n not in mt]","mt.update({n:next(v for k,v in mt.items() if len(k)>=48 and n.endswith(k)) for n,*_ in m['subs'] if n not in mt and any(len(k)>=48 and n.endswith(k) for k in mt)}); miss=[n for n,*_ in m['subs'] if n not in mt]")
sub("assert abs(k['scale']-1).max()<1e-3,'bind scale'","assert abs(abs(k['scale'])-1).max()<1e-3,'bind scale'")
sub("f=glob.glob(SCR+'cp11/objects/_cmn/'+o[:5]+'_*.cgpr')","f=sorted(glob.glob(SCR+'cp11/objects/_cmn/'+o[:5]+'_*.cgpr'),key=lambda x:('_destructible' in x or bool(re.search(r'o[0-9]{4}_[0-9]_',x)),x))")
sub("if o.startswith('o0500'): I['placed']=[x for x in placements()['o0500'] if (x.get('model') or '')[:-5]==I['model']]","if o in CP: I['placed']=CP[o]")
sub("and o[:5]!='o0500'","and o not in CP")
sub("J['corpses']=[x for k in('o0500','o0502','o0503') for x in placements().get(k,[]) if x.get('model')]","J['corpses']=[x for k in CK for x in placements().get(k,[]) if x.get('model')]")
i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe','FOGMAP':FOGMAP,'FOGSIZE':FOGSIZE,'CP':{},'CK':[]}; exec(compile(s[:i],'obj_export','exec'),g)
import g12_objlist as GL
X=g; MD=X['R']+'models/'; AN=X['AN']; SCR=X['SCR']
LIVE=set(json.load(open(R+'NexusUE/Content/Ds/Data/objects.json')))
P=X['placements'](); LI=X['ents'](SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F))
def path(a): return a[2:].rsplit('.',1)[0].replace('/****/','/_cmn/')
body={}; CK=set()
for j,(n,par,q) in enumerate(LI):
    m=re.match(r'(o\d{4})_?',n)
    if par>=0 or not m: continue
    d=next((x for x in LI if x[1]==j and x[0]=='generic_dead_body'),None)
    if not d: continue
    z=[x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cani|cskl)',d[2])]; cm=next(x for x in z if x.endswith('.cmdl')); sk=next((x for x in z if x.endswith('.cskl')),None); cl=[x for x in z if x.endswith('.cani')]
    k='o0500_'+re.sub('^o0500_','',cm.split('/')[-1][:-5]); CK.add(m[1]); e=body.setdefault(k,dict(m=path(cm),s=path(sk) if sk else 'props/dead_bodies/generic_dead_body/_cmn/generic_dead_body',only=set()))
    e['only']|={c.split('/')[-1][:-5] for c in cl}
had={}
for f in(R+'export_bol/obj/objects.json',R+'export_b12/game/obj/objects.json'):
    for k,v in json.load(open(f))['objects'].items(): had[k]=set(c['name'] for c in v['clips'])
EARLY=set()
for e in ['m05_00','m05_01','m05_02'][:['m05_00','m05_01','m05_02'].index(LV)]:
    for k,v in json.load(open(R+'export_%s/game/obj/plan.json'%e))['kinds'].items():
        if k.startswith('o0500_'): had[k]=had.get(k,set())|set(v['only']); EARLY.add(k)
REPL={}
for k in list(body):
    if k in LIVE or k in EARLY:
        if body[k]['only']<=had.get(k,set()): body.pop(k); continue
        REPL[k]=sorted(body[k]['only']-had.get(k,set())); body[k]['only']|=had.get(k,set())
for k,e in body.items():
    e['only']=sorted(e['only']); X['CP'][k]=[x for c in sorted(CK) for x in P.get(c,[]) if (x.get('model') or '')[:-5]==k[6:] or (x.get('model') or '')[:-5]=='o0500_'+k[6:]]
X['CK'][:]=sorted(CK)
ids={}
for n,e in GL.objs(F): ids.setdefault(n[:5],[]).append(e)
O={}; OPEN={}
for k in sorted(ids):
    if k in LIVE or k in CK or k in FOGMAP or not any(e>0 for e in ids[k]): continue
    fs=sorted(glob.glob(SCR+'cp11/objects/_cmn/%s_*.cgpr'%k)); main=[f for f in fs if '_destructible' not in f and not re.search(r'o\d{4}_\d_',os.path.basename(f))]; brk=[f for f in fs if f not in main]
    def assets(f): b=open(f,'rb').read(); return [x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|cskl)',b) if b'collision' not in x]
    a=assets(main[0]) if main else []; cm=[x for x in a if x.endswith('.cmdl')]; sk=[x for x in a if x.endswith('.cskl')]
    if not cm or not os.path.exists(MD+path(cm[0])+'.cmdl'):
        OPEN[k]=dict(ids=[e for e in ids[k] if e>0],why='no model: '+('object file %s names none'%os.path.basename(main[0]) if main else 'no cp11 object file, no model folder, no child asset in the legacy instances')); continue
    O[k]=dict(m=path(cm[0]))
    if sk: O[k]['s']=path(sk[0])
    for f in brk[:1]:
        b=[x for x in assets(f) if x.endswith('.cmdl')]
        if b and os.path.exists(MD+path(b[0])+'.cmdl'):
            hs=re.sub(r'_[0-9a-f]{8}$','',path(b[0])); O[k+'_broken']=dict(m=path(b[0]),s=hs) if os.path.exists(AN+hs+'.cskl') else dict(m=path(b[0]),rigid=True)
O.update(body); X['O'].clear(); X['O'].update(O)
json.dump(dict(replaces_live_with_more_clips=REPL,open=OPEN,fog={o:dict(effect=n,card_width_height_m=FOGSIZE[o]) for o,n in FOGMAP.items()},kinds={k:{a:b for a,b in v.items()} for k,v in O.items()},in_world_scene=sorted({k[:5] for k in O if re.search(r'"%s'%k[:5],open(R+'export_%s/scene.json'%LV).read())})),open(OUT+'plan.json','w'),indent=1)
if __name__=='__main__':
    print(LV,'kinds',len(O),sorted(O)); print('open',OPEN); print('fog',FOGSIZE); print('corpse kinds',sorted(CK),{k:len(v) for k,v in X['CP'].items()})
    if '--list' in sys.argv: sys.exit()
    X['__name__']='__main__'; sys.argv=[sys.argv[0]]+[a for a in sys.argv[2:] if not a.startswith('--')]
    exec(compile(s[i:],'obj_export_main','exec'),X)
    t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
