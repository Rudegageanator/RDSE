import sys,os,re,json,glob,shutil,collections,importlib.util
B='E:/DemonsSouls/source/nexus_ue/'; O=B+'out/'; H=O+'fxwire/'; DD=B+'NexusUE/Content/Ds/Data/'; OD=DD if os.environ.get('FXWIRE_LIVE')=='1' else B+'out/fxtrig_stage/NexusUE/Content/Ds/Data/'; os.makedirs(OD,exist_ok=True); sys.path[:0]=[O,B+'tools']; os.chdir(O)
spec=importlib.util.spec_from_file_location('fxaudit_write_all',O+'fxaudit/write_all.py'); WA=importlib.util.module_from_spec(spec); spec.loader.exec_module(WA)
import fx2_eff as EF
T=json.load(open(H+'trig.json',encoding='utf8'))
NEW=json.load(open(H+'fx_new.json',encoding='utf8')) if os.path.exists(H+'fx_new.json') else {}
OLD=json.load(open(B+'export_fx2/gameplay_fx.json',encoding='utf8'))['effects']; OLD.update(json.load(open(O+'fxaudit/all_fx.json',encoding='utf8')))
def helpers(cap):
    import ast
    ns=WA.helpers(cap); exec('import fnmatch',ns); ns['B']=B
    for nd in ast.parse(open(B+'tools/fxg_export.py',encoding='utf8').read()).body:
        if isinstance(nd,ast.FunctionDef) and nd.name=='drawn' or isinstance(nd,ast.Assign) and isinstance(nd.targets[0],ast.Name) and nd.targets[0].id=='DRAWN': exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
    return ns
ns=helpers(20000); L=['# effect layers (tools/fxwire_write.py: fxg_export.py layer(), cap 20000) of original effects the port did not carry; triggers: Data/fxwire.json']
skip=[]; made=set(); nospace=[]
for e,v in sorted(T.items()):
    if v['kind']=='folder': continue
    if ' ' in e: nospace.append(e); continue
    f=NEW.get(e) or OLD.get(e)
    if not f or not f.get('emitters'): skip.append(e+' (not measured: %s)'%((f or {}).get('error') or 'no emitters' if f else 'not run')); continue
    x=WA.effect(ns,e,json.loads(json.dumps(f)),skip=skip)
    if x: L+=x; made.add(e)
named=set(int(m) for m in re.findall(r'case (\d+): return TEXT',open(B+'NexusUE/Source/NexusUE/DsField.cpp',encoding='utf8',errors='replace').read()))
def nr_in(name):
    for p in reversed(name.split('_')):
        p=p[1:] if p.startswith('f') else p
        if len(p)>=5 and p.isdigit(): return int(p)
    return None
have_nr=set()
for f in glob.glob(DD+'fxg*.txt')+[DD+'fxmore.txt']:
    _in=False
    for l in open(f,encoding='utf8',errors='replace'):
        if l.startswith('# >>> fxwire'): _in=True
        elif l.startswith('# <<< fxwire'): _in=False; continue
        if _in: continue
        if l.startswith(('K ','C g:')):
            n=nr_in(l.split()[1][2:] if l.startswith('C g:') else l.split()[1])
            if n is not None: have_nr.add(n)
K=['# number kits (sfx numbers of bullets / world scripts -> effects; found by DsWorldsKit and, after the C++ change, ADsField::Named)']; kits=0
sfx=collections.defaultdict(set)
for e,v in T.items():
    for t in v['triggers']:
        m=re.search(r'sfx (\d+)',t[2]+' '+t[3]) if t[0] in('bullet','script') else None
        if m: sfx[int(m[1])].add(e)
for z,es in sorted(sfx.items()):
    es=sorted(x for x in es if x in made)
    if not es or z in named or z in have_nr: continue
    if len(es)==1 and nr_in(es[0])==z: continue
    K.append('K %s_%05d'%(es[0],z)); K+=['F g:%s 0 0 0'%x for x in es]; kits+=1
M=[l for l in open(H+'more_wire.txt',encoding='utf8').read().splitlines()] if os.path.exists(H+'more_wire.txt') else []
for _f in sorted(glob.glob(H+'trig_*.txt')): M+=[l for l in open(_f,encoding='utf8').read().splitlines() if l.strip()]
block=['# >>> fxwire (tools/fxwire_write.py; do not edit by hand, rerun the fxwire tools)']+K+L+M+['# <<< fxwire']
P=DD+'fxg_all.txt'; s=open(P,encoding='utf8',newline='').read()
bak=O+'bak_fight/fxg_all_pre_fxwire.txt'
if not os.path.exists(bak): os.makedirs(O+'bak_fight',exist_ok=True); shutil.copyfile(P,bak)
a=s.find('# >>> fxwire'); b=s.find('# <<< fxwire')
if a>=0 and b>a: s=s[:a]+s[s.index('\n',b)+1:]
if not s.endswith('\n'): s+='\n'
Q=OD+'fxg_all.txt'; open(Q+'.tmp','w',encoding='utf8',newline='\n').write(s+'\n'.join(block)+'\n'); os.replace(Q+'.tmp',Q)
tex=sorted(ns['tex']); have=lambda t: os.path.exists(B+'NexusUE/Content/Ds/fxp/T_%s.uasset'%t)
need=[t for t in tex if not have(t)]; os.makedirs(H+'tex',exist_ok=True)
import fx2_png as PN
W={}
for r,_,fs in os.walk('E:/DemonsSouls/data/textures_dds/particles'):
    for f in fs:
        if f.endswith('.dds') and f[:-4] in need: W.setdefault(f[:-4],[]).append(os.path.join(r,f).replace('\\','/'))
for r,_,fs in os.walk('E:/DemonsSouls/data/textures_dds/textures/vfx'):
    for f in fs:
        if f.endswith('.dds') and f[:-4] in need and f[:-4] not in W: W.setdefault(f[:-4],[]).append(os.path.join(r,f).replace('\\','/'))
bad=[]; ok=[]
for t in need:
    src=B+'export_fx2/'+t+'.png'
    if os.path.exists(src): ok.append(t); continue
    if t not in W: bad.append((t,'no dds')); continue
    try:
        if not os.path.exists(H+'tex/'+t+'.png'): PN.dds(W[t][0],H+'tex/'+t+'.png')
        ok.append(t)
    except Exception as x: bad.append((t,repr(x)[:60]))
open(H+'tex_new.txt','w',newline='\n').write('\n'.join(ok)+'\n')
open(H+'write_notes.txt','w',newline='\n').write('\n'.join(['left out: '+x for x in skip]+['name has a space (Data lines are split on spaces): '+x for x in nospace]+['picture not made: %s %s'%b_ for b_ in bad])+'\n')
S=json.load(open((OD if os.path.exists(OD+'fxwire.json') else DD)+'fxwire.json',encoding='utf8')); txt='\n'.join(K+M)
inkit=set(re.findall(r'F g:(\S+)',txt)); KM=collections.defaultdict(list); cur=None
for l in K+M:
    w=l.split()
    if not w: continue
    if w[0]=='K': cur=w[1]
    elif w[0]=='F' and cur: KM[w[1][2:]].append(cur)
    else: cur=None
ByNr={}
for _f in ('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt'):
    _src=(s+'\n'.join(block)) if _f=='fxg_all.txt' else (open(DD+_f,encoding='utf8',errors='replace').read() if os.path.exists(DD+_f) else '')
    for l in _src.split('\n'):
        if l.startswith('K '): nm=l[2:].split(' ')[0]
        elif l.startswith('C g:'): nm=l[4:].split(' ')[0]
        else: continue
        n=nr_in(nm)
        if n is not None and n not in ByNr: ByNr[n]=nm
KITF=collections.defaultdict(set); cur=None
for _f in glob.glob(DD+'fx*.txt'):
    if os.path.getsize(_f)>100e6 or _f.endswith('fxg_all.txt'): continue
    for l in open(_f,encoding='utf8',errors='replace'):
        if l.startswith('K '): cur=l[2:].split()[0]
        elif l.startswith('F ') and cur: KITF[cur].add(l.split()[1][2:])
        elif not l.startswith(('L ','I ','P ')): cur=None
for l in s.split('\n')+block:
    if l.startswith('K '): cur=l[2:].split()[0]
    elif l.startswith('F ') and cur: KITF[cur].add(l.split()[1][2:])
    elif not l.startswith(('L ','I ','P ')): cur=None
def by_number(e):
    for t in T.get(e,{}).get('triggers',[]):
        m=re.search(r'sfx (\d+)',t[2]+' '+t[3]) if t[0] in('bullet','script') else None
        if not m: continue
        z=int(m[1]); k=named_kit.get(z) or ByNr.get(z)
        if k and (k==e or e in KITF.get(k,())): return k
    return None
named_kit={int(a):b for a,b in re.findall(r'case (\d+):(?: case \d+:)* return TEXT\("([^"]+)"\)',open(B+'NexusUE/Source/NexusUE/DsField.cpp',encoding='utf8',errors='replace').read())}
PLACED=set(json.load(open(O+'fxtrig/placed_fx.json'))) if os.path.exists(O+'fxtrig/placed_fx.json') else set()
for e,v in S['effects'].items():
    v['layers']=e in made
    ks=set(KM.get(e,[]))|{e}
    v['started_by']=sorted({' '.join(l.split()[:4]) for l in M if l.startswith(('clip ','gen ','V ','H ')) and (set(l.split())&ks)})[:6]
    v['number_kit']=sorted(k for k in KM.get(e,[]) if re.search(r'_\d{5}$',k))
    v['by_number']=by_number(e) if v['layers'] else None
    v['status']=('wired (placed: per-level pack fxp_<Level>.txt, tools/fxtrig_place.py)' if v['layers'] and e in PLACED and not v['started_by'] else
                 'wired (DsWorldsKit number: %s)'%v['by_number'] if v['layers'] and v['by_number'] and not v['started_by'] else
                 'wired after the C++ change (ADsField::Named number fallback)' if v['layers'] and v['kind']=='bullet' and not v['started_by'] else 'wired' if v['layers'] and (v['started_by'] or v['number_kit'] or (v['kind'] in('script','bullet') and nr_in(e) is not None)) else
                 'layers only (trigger path owned elsewhere: '+v['hook']+')' if v['layers'] else 'not wired: '+('no trigger found' if v['kind']=='folder' else 'not measured or nothing drawable (out/fxwire/write_notes.txt)'))
S['counts_status']=dict(collections.Counter(v['status'].split(' (')[0].split(':')[0] for v in S['effects'].values()))
json.dump(S,open(OD+'fxwire.json','w'),indent=1)
print(S['counts_status'])
print('configs',len(made),'layers',sum(l.startswith('E ') for l in L),'number kits',kits,'trigger lines',len(M),'left out',len(skip),'spaces',len(nospace),'pictures to import',len(ok),'bad',len(bad))
