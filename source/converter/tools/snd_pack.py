import sys,os,re,json,glob,shutil,struct,wave,collections
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); import snd_build as S
HERE=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')+'/'; SRC=HERE+'export_bol/snd/'; DS=HERE+'NexusUE/Content/Ds/'
L=lambda n:json.load(open(SRC+n,encoding='utf-8')); J=L('snd.json'); MV=L('moves.json')['clips']; PL=L('places.json')['levels']
CLIP=re.compile(r'a(\d\d)_(\d{4})$'); have=collections.defaultdict(set); who={'player':'knight'}
for d in os.listdir(DS):
    for f in glob.glob(DS+d+'/**/*.uasset',recursive=True):
        m=CLIP.search(os.path.basename(f)[:-7])
        if m: have[d].add(m[0])
M={}
for w,C in MV.items():
    u=who.get(w,w)
    if u not in have: continue
    for k,ev in C.items():
        if k in have[u]: m=CLIP.match(k); M.setdefault(u,{})[int(m[1])*10000+int(m[2])]=ev
class Prop(S.Caws):
    def __init__(s,f):
        o=S.D; n=os.path.basename(f)[:-5]
        class P(str):
            def __add__(a,b): return f.replace('\\','/')
        S.D=P(o)
        try: super().__init__(n)
        finally: S.D=o
used={o['n'] for v in json.load(open(DS+'Data/ev.json',encoding='utf-8'))['levels'].values() for o in v['obj']}; told=[]
for f in sorted(glob.glob(S.D+'other/props/**/*.caws',recursive=True)):
    n=os.path.basename(f)[:-5]; o=n.split('_')[0]
    if o not in used: continue
    w=Prop(f); E=w.effects()
    for i in range(len(w.o)):
        t,d=w.ob(i)
        if t!='94f3662a': continue
        r=collections.defaultdict(list); rows=[]
        for h,g in w.ref[i]: r[h].append(w.G.get(g))
        cl=[x for x in r['bd96a5a8'] if x is not None]
        if not cl: continue
        for x in r['bdb6a3ab']:
            if x is None: continue
            q=w.ob(x)[1]; tm=struct.unpack('<f',q['04e4e4df'])[0] if len(q.get('04e4e4df',b''))==4 else 0.
            for h,g in w.ref[x]:
                if h=='d71b3a34': rows+=[[round(tm,4),a,b] for a,b in w.own(g)]
        c=re.search(rb'([a-z0-9_]+)\.cani',w.ob(cl[0])[1].get('726eaa19',b'')); c=c[1].decode() if c else '?'; m=CLIP.search(c); k=int(m[1])*10000+int(m[2]) if m else {'o2110_chainbreak':1}.get(c)
        told.append((o,c,k,len(rows)))
        if rows and k is not None: z=M.setdefault(o,{}); z[k]=sorted({tuple(q) for q in rows}|set(z.get(k,[])))
print('objects',told)
for k,ev in MV['crow'].items():
    m=CLIP.match(k); k=int(m[2]) if m else None
    if k is not None: M.setdefault('o5995',{}).setdefault(10 if k==200 else k-191 if k>200 else k,ev)
low={n.replace('_','').lower():n for n in reversed(list(J))}; alias={}; none=collections.Counter()
def real(n):
    if n in J or n[0]=='@': return n
    q=low.get(n.replace('_','').lower()) or {'mg_miracle_heal_cast':'mg_miracle_heal'}.get(n)
    if q: alias[n]=q; return q
    none[n]+=1; return None
want=set()
for C in M.values():
    for ev in C.values(): want|={real(q[1]) for q in ev}
want|={n for n in J if re.match(r'(wpn_\w+_(equip|unequip)|wpn_drop_\w+)$',n)}
want|={n for n in J if J[n]['group']=='hit' and re.match(r'hit_(enemy|character|shield|parry|back_stab|riposte)',n)}
want|={n for n in J if J[n]['group']=='hit' and re.match(r'((axe|club|club_great|hammer|sword_large|vls)_slash_hit|hammer_large_blunt_hit|dagger_hit_env_(slash|pierce)|hammer_pierce_hit|fist_hit)_(stone|wood|metal)$|hit_(stone|wood|iron)_(slash_light|slash_heavy|stab)$|axe_slash_hit_ringout_hard_surface$',n)}
want|={n for n in J if J[n]['group']=='menu' and n.startswith('sys_') and not re.search('logo|_amb_|loading|photomode|fine|foul|rated|online|ast_menu|title_(?!select)',n)}
want|={'m12_theme','m08_character_making','m12_outro','m13_theme','m13_outro','mus_Nexus','pl_fog_through','pl_parry_chance','boss_death_particle','enm_death_particle','pl_local_death_particle','sys_ps_studios_logo','sys_title_logo','sys_title_logo_lp','sys_startmenu_amb_lp'}
OFF={'nexus':480.}; NAME={'boletaria':'Boletaria','tutorial':'Tutorial','nexus':'Nexus'}; P={}; ue=lambda p,o=0.:[round(p[0]*100,1),round(p[2]*100,1),round((p[1]-o)*100,1)]
for l,E in PL.items():
    bed=[]; amb=[]; seen=set()
    for q in E:
        if q['kind']=='player' or q['sound'] not in J: continue
        k=(q['sound'],*[round(v) for v in q['pos']],q['kind'])
        if k in seen: continue
        seen.add(k); want.add(q['sound']); at=ue(q['pos'],OFF.get(l,0.))
        if q['kind']=='bed': r=q['rot']; bed.append([q['sound'],*at,*[round(v*50,1) for v in q['size']],*[round(v,4) for i in(0,3,6) for v in(r[i],r[i+2],r[i+1])]])
        else: amb.append([q['sound'],*at,round(q['radius']*100,1)])
    P[NAME[l]]=dict(bed=bed,amb=amb); print(l,'beds',len(bed),'ambients',len(amb))
ENTRIES_=0
SURF={'stone_gritty':'stone','stone_clean':'stone','stnflr':'stone','stone':'stone','hard_surface':'stone','wood_solid':'wood','wood':'wood','rotten_wood':'wood','wood_thin':'wood_thin','metal_solid':'metal','metal':'metal','iron':'metal','metal_grate':'metal_grate','dirty_carpet':'carpet','carpet_dirty':'carpet','water_puddle':'puddle','muddy_ground':'mud'}
SURF.update({q:q for q in 'dirt grass gravel mud sand water puddle tile nexus flesh cloth bone'.split()})
def surf(n,vs):
    R={}
    for v in vs:
        x=next((q for q in sorted(SURF,key=len,reverse=True) if v.split('@')[0].endswith('_'+q)),None)
        if x: R.setdefault(SURF[x],v)
    return R
ONE={'character_type':0.,'audio_armor_mask':0.,'audio_weapon_buff_value':0.}
C={}; files=set(); lost=set(); parts=collections.Counter()
def fac(n,kids):
    e=J[n]; vol=lambda x,f:(x.get('vols') or [x['vol']]*len(x['files']))[x['files'].index(f)]
    for c in kids:
        x=J.get(c) or {}
        for f in x.get('files',[]):
            if f in e.get('files',[]) and vol(x,f)>0: return round(vol(e,f)/vol(x,f),4)
    x=next((J[c] for c in kids if J.get(c,{}).get('vol')),None)
    return round(e['vol']/x['vol'],4) if x and e.get('vol') else None
def add(n):
    if n is None or n in C or n not in J: return
    e=J[n]; o=C[n]={}; at='@'+n.split('@')[1] if '@' in n else ''; near=lambda q:q+at if q+at in J else q; kids=[]
    for s in e.get('select',[])[:1]:
        row=[[None if c[0]=='else' else c[0],c[1],c[2] and near(c[2])] for c in s['cases'] if c[2] is None or near(c[2]) in J]
        if s['by'] in ONE: h=next((c for c in row if c[0] is None or c[0]<=ONE[s['by']]<=c[1]),None); row=[[None,None,h[2]]] if h else []
        if row: o['b']=[s['by'],row]; q={'armor_class':1.}.get(s['by'],0.); kids+=[c[2] for c in sorted(row,key=lambda c:not(c[0] is not None and c[0]<=q<=c[1])) if c[2]]
    if 'of' in e: o['a']=near(e['of']); kids.append(o['a'])
    v=[near(q) for q in e.get('one_of',[]) if near(q) in J]; sib=[q for q in J if q.startswith(n.split('@')[0]+'_') and re.sub(r'^_(surface_)?','',q[len(n):]) in SURF] if not v and re.search(r'_fs_|bodyfall|_walk$',n) and not at else []
    if v or sib:
        s=surf(n,v or sib); z={q.rsplit('_',1)[1]:q for q in v if re.search('whoosh_generic_(small|medium|large)$',q)}
        if z:
            z['sword']=next((q for q in v if q in('weap_sword_whoosh','weap_sword_thrust_whoosh')),z['medium']); o['g']=z; kids+=z.values()
        elif len(s)>1: o['s']=s; kids+=s.values()
        elif v: o['o']=v; kids+=v
    if e.get('layers'):
        hi=lambda q:next((i for i,w in enumerate((('bottom','low'),('mid',),('top','high'))) if q.split('_')[-1] in w),None); y=e['layers']
        if None in map(hi,y): o['a']=next((q for q in y if re.search('near|_base$',q)),y[0]); kids.append(o['a'])
        else: o['y']=sorted(y,key=hi); kids+=o['y']
    if kids:
        k=fac(n,kids+v+sib)
        if k is None: k=1.; lost.add(n)
        if k!=1: o['k']=k
    if e.get('files'):
        o['f']=[f[:-4] for f in e['files']]; files.update(e['files']); o['v']=e['vols'] if 'vols' in e else e['vol']; p=e.get('pitch',[1,1])
        if p[0]!=1 or p[1]!=1: o['p']=p
        if e.get('loop'): o['l']=1
        if 'far' in e: o['n'],o['r']=e['near'],e['far']
        for a,b in(('every','e'),('vol_db','d'),('max','m'),('chance','c'),('start','t'),('delay','q')):
            if b=='q' and e.get(a) and not isinstance(e[a],list): continue
            if e.get(a): o[b]=e[a]
        if 'bus' in e: o['x']=e['bus']
        if 'intro' in e: o['i']=e['intro'][:-4]; files.add(e['intro'])
    w=[near(q) for q in e.get('with',[]) if near(q) in J]
    if w: o['w']=w
    for q in kids+w: add(q)
want.discard(None); base=collections.defaultdict(list)
for n in J:
    if '@' in n: base[n.split('@')[0]].append(n)
for n in sorted(want):
    add(n)
for n in list(C):
    for q in base.get(n,[]): add(q)
WRITE_=0
nm=[]; bn=[]; ni={}; bi={}
def ix(L,D,x):
    if x not in D: D[x]=len(L); L.append(x)
    return D[x]
mo={w:{str(k):[v for q in ev if (q[1][0]=='@' or real(q[1])) for v in(q[0],ix(nm,ni,alias.get(q[1],q[1])),ix(bn,bi,q[2] or ''))] for k,ev in sorted(c.items())} for w,c in M.items()}
out={'snd.json':dict(c=C,alias=alias),'snd_moves.json':dict(names=nm,bones=bn,m=mo),'snd_places.json':P}
size=lambda f:os.path.getsize(SRC+f)
for f in files: parts[f.split('/')[0]]+=size(f)
print('names',len(C),'wavs',len(files),'MB',round(sum(map(size,files))/1e6),{k:round(v/1e6) for k,v in parts.most_common()}); print('same name written differently',len(alias),alias); print('in the clips but in no bank',len(none),sorted(none)); print('volume factor not found',len(lost),sorted(lost)[:20])
print('moves',{w:len(c) for w,c in mo.items()})
if sys.argv[1:]==['list']: sys.exit()
os.makedirs(DS+'snd2',exist_ok=True); new=0
for n,x in out.items():
    t=json.dumps(x,separators=(',',':'),ensure_ascii=False); f=DS+'Data/'+n
    if os.path.exists(f):
        if open(f,encoding='utf-8').read()!=t: sys.exit('not written over: '+f)
    else: open(f,'w',encoding='utf-8',newline='').write(t)
    print(f,len(t)//1024,'KB')
for f in sorted(files):
    d=DS+'snd2/'+f
    if os.path.exists(d):
        if os.path.getsize(d)!=size(f): sys.exit('not written over: '+d)
        continue
    os.makedirs(os.path.dirname(d),exist_ok=True); shutil.copyfile(SRC+f,d); new+=1
print('copied',new)
