import sys,os,re,json,glob,collections
B='E:/DemonsSouls/source/nexus_ue/'; O=B+'out/'; sys.path[:0]=[O,B+'tools']; os.chdir(O)
DA='E:/DemonsSouls/data/'; OT=DA+'other/'; DD=B+'NexusUE/Content/Ds/Data/'; HERE=O+'fxwire/'; os.makedirs(HERE,exist_ok=True)
import fx2_eff as EF, fx2_anim as AN, fxwire_have as HV
PART=HV.PART; CPRT=HV.all_cprt(); HAVE,_=HV.have_words()
UNW={n for n in CPRT if n not in HAVE and not re.search(r'rainbow|axis_finder|^debug|_debug|^test',n) and '/debug/' not in CPRT[n] and '/test/' not in CPRT[n]}
IDX=collections.defaultdict(list)
for root in (OT,DA+'effects/'):
    for p in glob.glob(root+'**/*.*',recursive=True):
        x=p.replace('\\','/')
        if x.endswith(('.cprt','.cgpr','.cesm')): IDX[os.path.basename(x).lower()].append(x)
REF=re.compile(rb'\$/[\w/*\$.\- ]+?\.(?:cprt|cgpr|cesm|particle)')
_mem={}
def resolve(ref,depth=0,seen=None):
    seen=seen if seen is not None else set(); b=ref.split('/')[-1].lower()
    if b.endswith('.cprt') or b.endswith('.particle'): return {b.rsplit('.',1)[0]}
    if b in seen or depth>4 or b in('cp11global.cgpr','cp11main.cgpr'): return set()
    seen.add(b)
    if b in _mem: return _mem[b]
    r=set()
    for p in IDX.get(b,[])[:1]:
        try: d=open(p,'rb').read()
        except Exception: continue
        for m in REF.finditer(d): r|=resolve(m[0].decode('latin1'),depth+1,seen)
    _mem[b]=r; return r
def scanfile(p):
    try: d=open(p,'rb').read()
    except Exception: return set()
    r=set()
    for m in REF.finditer(d): r|=resolve(m[0].decode('latin1'),1,set())
    return r
TRIG=collections.defaultdict(list)
def add(names,kind,who,where,detail=''):
    for n in names:
        if n in UNW: TRIG[n].append((kind,who,where,detail))
G=json.load(open(DD+'game.json',encoding='utf8'))
MAPS={k:sorted({e['n'][:5] for e in v['enemies']}) for k,v in G['maps'].items()}
CHDIR={os.path.basename(p)[:5]:os.path.basename(p) for p in glob.glob(OT+'characters/c*')}
for c,caws in sorted(CHDIR.items()):
    where=[m for m,l in MAPS.items() if c in l] or ['(no ported map)']
    for p in glob.glob(OT+'scripts/cp11/characters/_cmn/%s*.cgpr'%c): add(scanfile(p),'prefab',c,os.path.basename(p)[:-5],'maps '+','.join(where))
    try: w,R,M=AN.events(caws)
    except Exception as e: print('no events',caws,repr(e)[:80]); continue
    for (cf,stt),evs in M.items():
        for t,en,a,x in evs:
            for q,b in a:
                f=q.split('/')[-1]; ids=''
                if f.startswith('id:'):
                    i=int(f[3:]); r=EF.E.get(i); ids='id %d'%i
                    if not r or '|' in r or '/' not in r: continue
                    f=r
                if f in('(bone)','(light)') or 'audio' in f: continue
                add(resolve(f),'clip',c,'%s %s'%(cf,stt),'t=%g ev=%s bone=%s %s src=%s maps %s'%(t,en,b,ids,x.get('src'),','.join(where)))
for p in glob.glob(OT+'characters/**/*.c*',recursive=True):
    if p.endswith(('.cgpr','.cesm')): add(scanfile(p),'character-sm',os.path.basename(os.path.dirname(p))[:5] if 'common' not in p else 'all',os.path.basename(p),'other/characters')
rd=lambda n:json.load(open(B+'export_bol/data/%s.json'%n,encoding='utf8'))
NPC={x['id']:x for x in rd('NpcParam')}; BT={x['id']:x for x in rd('Bullet')}; OWN=collections.defaultdict(set)
for x in rd('BehaviorParam'):
    if x['refType']==1: OWN[x['bulletParamId']].add('player/human' if x['id']<200000000 else 'npc behaviour %d'%x['id'])
for i,b in BT.items():
    for k,z in (('flight',b['sfxId_Bullet']),('hit',b['sfxId_Hit'])):
        r=EF.E.get(z) if z and z>0 else None
        if r and '/' in r: add(resolve(r),'bullet','bullet %d'%i,'%s sfx %d'%(k,z),'shooters '+';'.join(sorted(OWN.get(i,[]))[:3]))
for f in glob.glob(DD+'ev_*.lua'):
    t=open(f,encoding='utf8',errors='replace').read(); lv=os.path.basename(f)[3:-4]
    for m in re.finditer(r'(CreateSfx\w*|SetSfx\w*|Sfx\w*)\s*\(([^)]*)\)',t):
        for z in re.findall(r'\b(\d{3,7})\b',m[2]):
            r=EF.E.get(int(z))
            if r and '/' in r: add(resolve(r),'script',lv,'%s %s'%(m[1],z),'sfx %s'%z)
for kind,pat in (('magic-script','scripts/cp11/magic/**/*.cgpr'),('goods-script','scripts/cp11/goods/**/*.cgpr'),('weapon-script','scripts/cp11/weapons/**/*.cgpr'),
                 ('armour-script','scripts/cp11/parts/**/*.cgpr'),('object','scripts/cp11/objects/**/*.cgpr'),('pickup','particles/pickups/**/*.cgpr'),('global','scripts/cp11/_cmn/*.cgpr'),('prefab','scripts/prefabs/**/*.cgpr')):
    for p in glob.glob(OT+pat,recursive=True):
        if not p.endswith('_ui.cgpr') and os.path.basename(p).lower() not in('cp11main.cgpr','cp11global.cgpr'): add(scanfile(p),kind,kind,os.path.basename(p)[:-5],pat)
BE={}
for b in rd('BehaviorParam'): BE.setdefault(b['id'],b)
for a in rd('EquipParamGoods'):
    b=BE.get(a['behaviorId']); i=22600+b['sfxVariationId'] if b and b.get('sfxVariationId',0)>0 else 0; m=i and EF.E.get(i)
    if m and '/' in m: add(resolve(m),'goods','player','goods %d'%a['id'],'sfx %d'%i)
WL={'m01_00_00_00':'Nexus','m02':'Boletaria','m02_00_00_00':'Boletaria','m02_01_00_00':'Boletaria12','m02_02_00_00':'Boletaria13','m02_03_00_00':'Boletaria14',
    'm03':'Stonefang','m03_00_00_00':'Stonefang','m03_01_00_00':'Stonefang21','m03_02_00_00':'Stonefang22','m03_03_00_00':'Stonefang23',
    'm04':'Latria','m04_00_00_00':'Latria','m04_01_00_00':'Latria32','m04_02_00_00':'Latria33','m05':'Valley','m05_00_00_00':'Valley','m05_01_00_00':'Valley52','m05_02_00_00':'Valley53',
    'm06':'Storms','m06_00_00_00':'Storms','m06_01_00_00':'Storms42','m06_02_00_00':'Storms43','m08':'Tutorial','m08_00_00_00':'Tutorial','m08_01_00_00':'Tutorial','m08_02_00_00':'TutorialDragon'}
for k in list(WL):
    m=re.match(r'm0([3-6])(_\d\d)?',k)
    if m:
        base={'3':'Storms','4':'Latria','5':'Valley','6':'Stonefang'}[m[1]]; sub={'3':['40','41','42','43'],'4':['31','32','33'],'5':['51','52','53'],'6':['21','22','23']}[m[1]]
        i=int(k[4:6]) if len(k)>3 else -1; WL[k]=base+(sub[i] if 0<=i<len(sub) else '')
for w in glob.glob(OT+'scripts/worlds/m*'):
    wn=os.path.basename(w)
    for p in glob.glob(w+'/**/*.cgpr',recursive=True): add(scanfile(p),'world-script',WL.get(wn,wn),os.path.basename(p)[:-5],'scripts/worlds/'+wn)
for p in glob.glob(OT+'levels/**/*.cgpr',recursive=True): add(scanfile(p),'level-prefab',p.replace('\\','/').split('/levels/')[1].split('/')[0],os.path.basename(p)[:-5],'other/levels')
for f in glob.glob(B+'export_fx2/placements*.json'):
    P=json.load(open(f,encoding='utf8'))
    for k,c in (P.get('configs') or {}).items():
        if isinstance(c,dict) and c.get('fx'): add({c['fx'].lower()},'placed',os.path.basename(f)[11:-5] or 'm02/m08','config '+k,'')
FILM=set(re.findall(r'scn\d{6}',open(DD+'film.json',encoding='utf8').read()))
for p in glob.glob(OT+'cinematics/**/*.c*',recursive=True):
    if p.endswith(('.cgpr','.cesm','.caws')):
        s=re.search(r'scn\d{6}',p.replace('\\','/')); s=s[0] if s else os.path.basename(os.path.dirname(p))
        add(scanfile(p),'film',s,os.path.basename(p),'played by the port (film.json)' if s in FILM else 'film not in film.json')
for n in UNW:
    if n not in TRIG: TRIG[n].append(('folder','-',CPRT[n][len(PART):].rsplit('/',2)[0],'no original file names it (READ: reference walk found none)'))
ORDER=['clip','prefab','character-sm','bullet','script','goods','magic-script','goods-script','weapon-script','armour-script','object','pickup','placed','world-script','level-prefab','film','global','folder']
HOOK={'clip':'clip line (fxmore format) via tools/fxwire_more.py','prefab':'gen/wear lines via tools/fxwire_more.py','character-sm':'foot/gen via the step names (DsField::Step plays footstep_<ground>_* configs by name)',
      'bullet':'kit named with its sfx number + ADsField::Named fallback (C++ change)','script':'kit named with its sfx number (DsWorldsKit finds it)','goods':'goods line','magic-script':'spell kit','goods-script':'goods kit',
      'weapon-script':'weapon kit','armour-script':'gen/wear (worn part)','object':'object kit','pickup':'object kit','placed':'fxp_<Level>.txt P line (level effects tool)','world-script':'level script kit',
      'level-prefab':'level prefab (fxp)','film':'fxg_scene / film tools','global':'global','folder':'none found'}
out={}
for n in sorted(UNW):
    t=sorted(TRIG[n],key=lambda x:ORDER.index(x[0])); kinds=sorted({x[0] for x in t},key=ORDER.index); grp=CPRT[n][len(PART):].split('/')[0]+'/'+CPRT[n][len(PART):].split('/')[1]
    out[n]=dict(file=CPRT[n][len(PART):],group=grp,kind=kinds[0],hook=HOOK[kinds[0]],triggers=[list(x) for x in t[:12]],n_triggers=len(t))
json.dump(out,open(HERE+'trig.json','w'),indent=1)
sim=[n for n,v in out.items() if v['kind']!='folder']
open(HERE+'sim_list.txt','w',newline='\n').write('\n'.join('%s\t%s'%(n,CPRT[n][len(PART):-5]) for n in sim)+'\n')
summ=dict(note='Original effects the port did not carry on 21 Dec, with what starts them in the original (tools/fxwire_scan.py). kind = first trigger kind found; READ = an original file names the effect on that path.',
          counts=dict(collections.Counter(v['kind'] for v in out.values())),effects={n:dict(group=v['group'],kind=v['kind'],hook=v['hook'],first=v['triggers'][0][:3]) for n,v in out.items()})
json.dump(summ,open(DD+'fxwire.json','w'),indent=1)
print('unwired',len(UNW),'with a trigger',len(sim)); print(summ['counts'])
