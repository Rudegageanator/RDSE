import os,re,json,glob,collections
import conv_lib as L
R=L.R; key=lambda x: re.sub(r'[^a-z0-9_]','_',x.lower())
def index(tops,ext):
    o=collections.defaultdict(list)
    for t in tops:
        for d,_,f in os.walk(L.G+t):
            for x in f:
                if x.endswith(ext): o[key(x[:-len(ext)])].append((d.replace('\\','/')+'/'+x)[len(L.G):])
    return o
def path(rel): return '$/'+re.sub(r'/_(cmn|ps5|en)/','/****/',rel)
def mark(p):
    import ds_surf as SU
    c=SU.read(p); n=c['num']; glow='_glow_' in p; k=dict(Tint=[*n[4:7],1.]); k.update(dict(Glow=[v/1024 for v in n[8:11]]+[1.]) if glow else {})
    return dict(master='M_mark_glow' if glow else 'M_mark_char',pictures=dict(TA=c['tex'][0]),numbers={},colours=k,cut=False,two_sided=False,glow=False,paint=False,uv1=False,own4=False,cubes=[],known=True,why='')
def flat(name,v,srgb):
    import ds_ownpics as P
    c=lambda x: 0. if x<=0 else 1. if x>=1 else (x*12.92 if x<=.0031308 else 1.055*x**(1/2.4)-.055) if srgb else x
    f=R+'export_fxm/tex/%s.dst'%name; P.keep(f,4,4,29 if srgb else 28,3,1,bytes([*(int(c(x)*255+.5) for x in v),255])*21); return f
def fxsurf(p):
    import ds_surf as SU
    r=SU.recipe(p); b=re.sub(r'_[0-9a-f]{8}$','',p.split('/')[-1][:-5])
    if r['known']: return r
    c=SU.read(p); n=c['num']; pl=lambda **k: dict(r,master='M_plain',cut=False,pictures={**{a:v for a,v in r['pictures'].items() if a=='Nml'},**k})
    if b=='c5031_stormbeast_projectile': return pl(Col=flat('c5031_projectile_col',n[4:7],True),Rgh=flat('c5031_projectile_rgh',[n[9],1,0],False))
    if b=='vfx_water_spray_instance_color':
        q=next((L.res(p).rsplit('/',1)[0]+'/'+f for f in sorted(os.listdir(L.res(p).rsplit('/',1)[0])) if re.match(r'vfx_water_spray_test_mesh01(_[0-9a-f]{8})?\.cmat$',f)),None)
        if q: return SU.recipe(path(q[len(L.G):]))
    if b in('vfx_shiny_instance_color','vfx_emissive_instance_color'):
        f=R+'export_fxm/tex/%s_col.dst'%b; shiny='shiny' in b; return pl(Col=f if os.path.exists(f) else flat(b+'_none',n[4:7] if shiny else [1,1,1],True),Rgh=flat(b+'_rgh',[n[9] if shiny else .8,1,n[8] if shiny else 0],False))
    if b=='vfx_lava_particle_mesh01' and c['tex']: return pl(Col=c['tex'][0])
    return r
def card(p):
    import ds_surf as SU
    return dict(SU.recipe(p),two_sided=True)
def things(packs,jobs):
    N=json.load(open(R+'clean/rules/things.json')); T=('levels','props','parts','characters','weapons','cp11demonssouls/model','test','particles','sky','models','virtualgeo','textures','ui'); cm=index(T,'.cmdl'); tx=index(T+('cinematics','coredata/enginesupport'),'.ctxr'); mt=index(T+('materials','cinematics'),'.cmat')
    gb={}
    for p in ['export_bol/corpse/*.glb','export_corpse_worlds/*.glb','export_corpse_worlds/body/*.glb','export_b12/mesh/body_*.glb','export_bol/body/body_*.glb','export_bol/enemy/*/wp_*.glb','export_void/*/*/wp_*.glb','export_*/game/enemy/*/wp_*.glb','export_bol/obj/*/*.glb','export_*/game/obj/*/*.glb','export_*/obj/*/*.glb','export_fxm/*.glb','export_proj/*.glb','export_bol/weapon/*.glb','export_bol/augite/*.glb']:
        for f in sorted(glob.glob(R+p)): gb.setdefault(key(os.path.basename(f)[:-4]),f.replace('\\','/'))
    for f in sorted(glob.glob(R+'export_bol/obj/*/mesh.glb')+glob.glob(R+'export_*/game/obj/*/mesh.glb')+glob.glob(R+'export_void/*/obj/*/mesh.glb')): gb.setdefault(key('SM_'+os.path.basename(os.path.dirname(f))),f.replace('\\','/'))
    ali=[]; want={}; no=collections.defaultdict(list)
    def add(full,src): want.setdefault(src,full.split('/')[-1].split('.')[0]); ali.append((full,src))
    for n,f in gb.items():
        if '/corpse' in f or 'export_corpse' in f or '/body_' in f: b=os.path.basename(f)[:-4]; add('/Game/Ds/corpse/%s.%s'%(b,b),('glb',f))
    for n in sorted({l.split()[4] for l in open(R+'NexusUE/Content/Ds/Data/shade.txt',encoding='utf8') if l.startswith('S ')}):
        if os.path.exists(R+'export_shade/mesh/%s.glb'%n): add('/Game/Ds/shade/%s.%s'%(n,n),('glb',R+'export_shade/mesh/%s.glb'%n))
        else: no['light blocker'].append(n)
    bare={}; [bare.setdefault(re.sub(r'_[0-9a-f]{8}$','',k),[]).extend(v) for k,v in sorted(cm.items())]; fx={n[3:] for n in N['shape'].get('Ds/fxm',())}
    for f in sorted(glob.glob(R+'NexusUE/Content/Ds/Data/fx*.txt')):
        if os.path.getsize(f)<40e6: fx|={l.split()[1].split('@')[1] for l in open(f,encoding='utf8',errors='replace') if l[:2]=='E ' and '@' in l.split()[1][:3]}
    fx.discard('vfx_axis_xyz'); two={}
    for n in sorted(fx):
        c=sorted(set(cm.get(key(n)) or bare.get(key(n)) or ()),key=lambda q:(len(q),q))
        if len(c)>1: two[n]=c
        elif c: add('/Game/Ds/fxm/SM_%s.SM_%s'%(n,n),('cmdl',path(c[0]),'fx'))
        else: no['shape of an effect'].append(n)
    if two:
        t=[open(os.path.join(d,f),'rb').read() for d,_,Q in os.walk(L.G+'particles') for f in Q if f.endswith('.cprt')]
        for n,c in two.items(): q=next((x for x in c if any(os.path.basename(x).encode() in b for b in t)),c[0]); add('/Game/Ds/fxm/SM_%s.SM_%s'%(n,n),('cmdl',path(q),'fx'))
    c=mt.get('white_emissive_phalanx_intro_cin')
    if c: add('/Game/Ds/film/SM_skycard.SM_skycard',('plane',path(sorted(c,key=len)[0])))
    done={a for a,_ in ali}
    for d,names in N['shape'].items():
        if d=='Ds/corpse' or d.startswith('Ds/fxm/'): continue
        for n in names:
            full='/Game/%s/%s.%s'%(d,n,n); a=key(n); b=re.sub('^sm_','',a)
            if full in done: continue
            c=cm.get(a) or cm.get(b); g=gb.get(a) or gb.get(b)
            if g and not(c and d.startswith('Ds/wp')): add(full,('glb',g))
            elif c: add(full,('cmdl',path(sorted(c,key=lambda q:('weapons' not in q,len(q)))[0])))
            else: no['shape '+d].append(n)
    for n in('o0301_archstone_neutral','o0400_archsword'):
        if n in cm: add('/Game/Boletaria/SM/%s/%s/StaticMeshes/%s.%s'%(n,n,n,n),('cmdl',path(sorted(cm[n],key=len)[0]),'travel'))
        else: no['shape of the travel page'].append(n)
    pics=[]
    for full,f in [('/Game/Ds/fxp/T_loading_fog_loop.T_loading_fog_loop','export_fx2/loading_fog_loop.dst')]+[('/Game/Ds/T/cc_env_%s.cc_env_%s'%(n,n),'export_bol/ibl/cc_env_%s.dst'%n) for n in('default','shrine','stonefang')]:
        if os.path.exists(R+f): pics.append((full,R+f))
        else: no['made picture'].append(full)
    for full,f in(('/Game/Ds/fxp/T_soulform_clouds','soulform_clouds_01_nml'),('/Game/Ds/dcl/T_cmn_bol_organic_slime_a_col_2f07ebb9','cmn_bol_organic_slime_a_col_2f07ebb9'),('/Game/Ds/dcl/T_cmn_bol_organic_slime_a_nml_6b600b71','cmn_bol_organic_slime_a_nml_6b600b71')):
        full+='.'+full.split('/')[-1]
        if f in tx: pics.append((full,path(sorted(tx[f],key=len)[0])))
        else: no['picture by name'].append(full)
    f=R+'export_bol/face/pics.json'
    if os.path.exists(f):
        for n,p in sorted(json.load(open(f)).items()): pics.append(('/Game/Ds/T/%s.%s'%(n,n),p))
    else: print('LEFT OUT the pictures of the character creator:',f,'is not there (step creator)')
    have={a for a,_ in pics}
    for d,names in N['pic'].items():
        for n in names:
            a=re.sub('^t_','',key(n)); full='/Game/%s/%s.%s'%(d,n,n); a={'caustic':'causticflipbook_2dgobo','fx_glyphs':'blood_glyphs01_pfx','cloud_soft':'gobo_cloud_shadow_msk_soft_02_2dgobo','cloud_hard':'cloud_shadow_msk_2dgobo','sky_bol':'sky_boletarian_01_col','sky_tut':'sky_tut_boletarian_01_col','fx_l5_core':'loot_core_v5_nocore_8x8_pfx','fx_l5_glow':'loot_glow_v5_pfx','fx_l5_det':'loot_core_glow_details_v5_01_pfx','fx_l5_fire':'fire_small01_blue_4x4_v2_pfx','fx_l5_soul1':'loot_trail_glow_v5_2x2_01_pfx','fx_l5_soul2':'loot_trail_glow_v5_2x2_02_pfx','fx_l5_out1':'loot_trail_glow_outer_v5_01_pfx','fx_l5_out2':'loot_trail_glow_outer_v5_02_pfx','fx_l5_tail':'loot_trail_tail_v5_1x8_01_pfx','fx_l5_dot':'default_pfx','fx_sp_flash':'sparks_core_flash_01_pfx','fx_sp_mist':'mist01_2x2_pfx','fx_gradient':'gradient_circle_pfx'}.get(a,a)
            if d=='Ds/gobo':
                f=R+'export_light/gobo/%s.png'%re.sub('^T_','',n)
                if os.path.exists(f): pics.append((full,f)); continue
            if full in have: continue
            q=next((tx[x] for x in(a,re.sub(r'^(fx|sky|cloud)_','',a),a+'_col') if x in tx),None)
            if q: pics.append((full,path(sorted(q,key=len)[0])))
            elif os.path.exists(R+'out/fxmiss/tex/%s.png'%re.sub('^T_','',n)): pics.append((full,R+'out/fxmiss/tex/%s.png'%re.sub('^T_','',n)))
            else: no['picture '+d].append(n)
    want_={'default_pfx'}
    for f in sorted(glob.glob(R+'NexusUE/Content/Ds/Data/fx*.txt')):
        if os.path.getsize(f)>40e6: continue
        for l in open(f,encoding='utf8',errors='replace'):
            q=l.split()
            if len(q)>2 and q[0]=='E': want_.add(q[1].lstrip('%&'))
            elif len(q)>2 and q[0]=='W' and f.endswith('fxtwo.txt'): want_.add(q[2].lstrip('%&'))
    there={a for a,_ in pics}; ks=sorted(tx)
    import bisect
    def like(a): i=bisect.bisect_left(ks,a); return tx[ks[i]] if i<len(ks) and ks[i].startswith(a) else None
    for n in sorted(want_):
        full='/Game/Ds/fxp/T_%s.T_%s'%(n,n); own=R+'out/fxmiss/tex/%s.png'%n
        if full in there or n in('-','none') or n[:1]=='@': continue
        q=tx.get(key(n))
        if q: pics.append((full,path(sorted(q,key=len)[0])))
        elif os.path.exists(own): pics.append((full,own))
        else: no['effect picture'].append(n)
    for a,v in tx.items():
        if a.endswith('_baked2dshadow'): n='T_'+a[:-14]; pics.append(('/Game/Ds/bshadow/%s.%s'%(n,n),path(v[0])))
    bare={}; [bare.setdefault(re.sub(r'_[0-9a-f]{8}$','',k),v) for k,v in sorted(cm.items())]
    for f in sorted(glob.glob(R+'NexusUE/Content/Ds/veg/*.bin')):
        for full in sorted({x.decode() for x in re.findall(rb'/Game/[A-Za-z0-9_/]+\.[A-Za-z0-9_]+',open(f,'rb').read())}):
            if full in {a for a,_ in ali}: continue
            b=key(full.split('.')[-1]); c=cm.get(b) or cm.get(re.sub(r'_[0-9a-f]{8}$','',b)) or bare.get(b)
            if c: add(full,('cmdl',path(sorted(c,key=lambda q:('virtualgeo' not in q and 'levels' not in q,len(q)))[0])))
            else: no['plant'].append(full.split('.')[-1])
    import struct; slots=set(); wall=set()
    for f in sorted(glob.glob(L.OUT+'*.dsb')):
        b=open(f,'rb').read(1<<22); nb,nm=struct.unpack_from('<2I',b,4); o=24
        for _ in range(nb): o+=2+struct.unpack_from('<H',b,o)[0]+44
        def word():
            nonlocal o; k=struct.unpack_from('<H',b,o)[0]; x=b[o+2:o+2+k].decode(); o+=2+k; return x
        def num():
            nonlocal o; o+=4; return struct.unpack_from('<I',b,o-4)[0]
        for _ in range(nm):
            word(); k=num(); (wall if re.match(r'(brk__|prop__|o\d)',os.path.basename(f)) else slots).update({word() for _ in range(k)}); k=num(); o+=2*k+24; k=num(); o+=4*k
            for _ in range(num()): word()
            o+=16
    slots.add('c2000_dregling_merchant_head')
    base=lambda c: c.split('/')[-1].split('.')[0].lower().replace("'",''); by={}
    for L_ in mt.values():
        for c in L_: by.setdefault(base(c),path(c))
    raw={}
    for L_ in mt.values():
        for c in L_: raw.setdefault('@'+c.split('/')[-1].split('.')[0].lower(),path(c))
    for f in sorted(glob.glob(R+'export*/obj/*/materials.json')+glob.glob(R+'export*/game/obj/*/materials.json')):
        q=json.load(open(f)); [raw.setdefault('@'+k.lower(),v['cmat']) for k,v in q.get('materials',q).items() if isinstance(v,dict) and v.get('cmat') and v.get('found') is not False]
        for k in q.get('materials',q):
            w='@'+re.sub(r'_mat\d+$','',k.lower().split(':')[-1])
            if w in raw: raw.setdefault('@'+k.lower(),raw[w])
    for f in('proj.json','proj_bow.json'):
        if os.path.exists(R+'export_proj/'+f): raw.update({'@'+k:v['cmat'] for k,v in json.load(open(R+'export_proj/'+f)).items() if v.get('cmat')})
    import ds_surf as SU; rl={}
    for f in sorted(glob.glob(R+'export*/scene.json')+glob.glob(R+'export_void/tut/*/scene.json')):
        for q,m in json.load(open(f)).get('mats',{}).items(): rl.setdefault(q,m['cmat'])
    wall-=slots; surfs=[('/Game/Ds/MI/%s.%s'%(n,n),by[n] if n in by else rl[n],SU.body) for n in sorted(slots) if n in rl or n in by]+[('/Game/Ds/MI/%s.%s'%(n,n),rl[n] if n in rl else by[n],None) for n in sorted(wall) if n in rl or n in by]; no['surface'] =[n for n in sorted(slots|wall) if n not in by and n not in rl]
    short=collections.defaultdict(list)
    for n,c,how in surfs:
        m=re.fullmatch(r'/Game/Ds/MI/(.+)_[0-9a-f]{8}\.\S+',n)
        if m: short[m[1]].append((c,how))
    there_={n for n,_,_ in surfs}; surfs+=[('/Game/Ds/MI/%s.%s'%(n,n),*v[0]) for n,v in sorted(short.items()) if len(v)==1 and '/Game/Ds/MI/%s.%s'%(n,n) not in there_]
    dc={}
    for f in sorted(glob.glob(R+'export*/scene.json')+glob.glob(R+'export_void/tut/*/scene.json')):
        for q,m in json.load(open(f)).get('mats',{}).items():
            if '/projecteddecal/' in (SU.read(m['cmat'])['csdr'] if os.path.exists(L.res(m['cmat'])) else ''): dc.setdefault(q,m['cmat'])
    for q,c in sorted(dc.items()):
        if SU.decal(c): surfs.append(('/Game/Ds/dcl/MI_%s.MI_%s'%(q,q),c,SU.decal))
    for n in('char_01','char_02','glow_01','glow_02'):
        q=mt.get('vfx_impact_decal_'+n)
        if q: surfs.append(('/Game/Ds/dcl/MI_mark_%s.MI_mark_%s'%(n,n),path(sorted(q,key=len)[0]),mark))
        else: no['mark'].append(n)
    L.build('Things',ali,want,{**raw,**{'@'+k:v for k,v in by.items()},'@shade':'!M_shadow1','@shade2':'!M_shadow2',**({'@augite':path(sorted(mt['obj_augite_of_souls'],key=len)[0])} if 'obj_augite_of_souls' in mt else {})},packs,jobs,pics,surfs,lambda x: fxsurf if x[2:]==('fx',) else card if x[0]=='plane' else SU.body if re.search('/(characters|parts|weapons)/|/corpse|/enemy/|/weapon/|/body_',str(x[1])) else None); print('asked for: shapes %d, pictures %d, surfaces of bodies %d | without a file:'%(len(ali),len(pics),len(surfs)),{k:(len(v),v[:8]) for k,v in no.items() if v})
FILM={'/Game/Ds/void/SM_portal':'$/cinematics/scn080000_voidwalk/geo/****/scn080000_voidwalk_portal_loop.cmdl','/Game/Ds/void/SM_plane':'$/coredata/enginesupport/models/****/plane_xz_2m_a3c2a7c3.cmdl'}
class There(dict):
    def __init__(s,by): s.by=by; s.no=set()
    def look(s,p):
        if dict.__contains__(s,p): return True
        r=s.by.get(L.nm(p)) if isinstance(p,str) and p[:2]=='$/' else None
        if not r or p in s.no: return False
        dict.__setitem__(s,p,r); return True
    def __contains__(s,p): return s.look(p)
    def __missing__(s,p):
        if s.look(p): return dict.__getitem__(s,p)
        raise KeyError(p)
def there():
    import struct
    by={}; twice=set()
    for f in sorted(glob.glob(L.OUT+'*.dsr')):
        if os.path.basename(f)!='Things.dsr': continue
        with open(f,'rb') as h: b=h.read(16<<20)
        if b[:4]!=b'DSR4': continue
        nk,nt=struct.unpack_from('<2I',b,4); q=24; K=[]
        def w():
            nonlocal q
            n=struct.unpack_from('<H',b,q)[0]; q+=2+n; return b[q-n:q].decode('utf8','replace')
        for _ in range(nk): K.append(w())
        for _ in range(nt):
            n=w(); a,c,d,m,x,o,k=struct.unpack_from('<5IQI',b,q); q+=32
            if not os.path.exists(L.OUT+K[k]+'.dsp'): continue
            r=(K[k],[a,c,d,m&255,x,o,m>>8 or 1])
            if n in by and by[n]!=r: twice.add(n)
            by[n]=r
    return There({n:r for n,r in by.items() if n not in twice})
def exact(x):
    import ds_surf as SU
    try: return x[0],x[1],SU.body(x[1])['master'][:4]=='ops_' or bool(re.match(r'c500[01]_slimescroll',x[0]))
    except Exception: return x[0],x[1],False
def stand_ins(jobs=6):
    import struct,ds_surf as SU,numpy as np
    o={}; mt=None; T=[]
    for f in sorted(glob.glob(L.OUT+'*.dsr')):
        if os.path.basename(f)=='More.dsr': continue
        h=open(f,'rb'); b=h.read(16<<20)
        if b[:4]!=b'DSR4': h.close(); continue
        nk,nt,nm,ns,nn=struct.unpack_from('<5I',b,4); q=24; M=[]
        def w():
            nonlocal q
            n=struct.unpack_from('<H',b,q)[0]; q+=2+n; return b[q-n:q].decode('utf8','replace')
        for _ in range(nk): w()
        for _ in range(nt): w(); q+=32
        for _ in range(nm):
            n=w(); m=w(); q+=1; M.append(n)
            for z in(4,4,16):
                k=struct.unpack_from('<H',b,q)[0]; q+=2
                for _ in range(k): w(); q+=z
            if m in('M_cut','M_plain') or (n[:3]=='wp_' or re.match(r'c\d{4}',n)) and m[:6]=='M_char': o[n]=m
        th=os.path.basename(f)=='Things.dsr'
        if th or any(m in o for m in M):
            S=[]
            for _ in range(ns):
                n=w(); k=struct.unpack_from('<I',b,q)[0]; q+=4; sl=struct.unpack_from('<%di'%k,b,q); q+=4*k; k=struct.unpack_from('<I',b,q)[0]; q+=4+4*k; box=struct.unpack_from('<6f',b,q); at,size=struct.unpack_from('<QQ',b,q+24); q+=40; S.append(([M[x] for x in sl if 0<=x<len(M)],box,at,size))
            for _ in range(nn):
                n=w(); k=struct.unpack_from('<I',b,q)[0]; q+=4; g=re.fullmatch(r'/Game/Ds/obj/(o\d+)/SM_\1\.SM_\1',n) if th else re.fullmatch(r'[^/]+/(.+)',n) if any(x in o for x in S[k][0]) else None
                if g and S[k][3]: h.seek(S[k][2]); T.append((n,g[1],S[k][0],S[k][1],struct.unpack('<4I',h.read(16))[3],th))
        h.close()
    mt=index(('levels','props','parts','characters','weapons','cp11demonssouls/model','test','particles','sky','models','virtualgeo','textures','materials','cinematics','tiling','objects'),'.cmat'); r={}; F={}
    def rec(n):
        if n not in F:
            F[n]=None
            for c in sorted(mt.get(n,()),key=len):
                c=path(c)
                try: x=SU.recipe(c)
                except Exception: continue
                if x['known'] and x['master'][:4]=='ops_': F[n]=(c,x); break
        return F[n]
    ch=[(n,path(sorted(mt[n],key=len)[0])) for n in sorted(o) if o[n][:6]=='M_char' and mt.get(n)]
    from multiprocessing import Pool
    with Pool(jobs) as P: own={n:c for n,c,y in P.imap_unordered(exact,ch,4) if y}
    for n in sorted(o):
        if o[n][:6]=='M_char':
            if n in own: r[n]=('/Game/Ds/inst/%s.%s'%(n,n),own[n],SU.body)
        elif rec(n): r[n]=('/Game/Ds/inst/%s.%s'%(n,n),rec(n)[0],None)
    A=[]; cm=None
    for n,ob,sl,box,fl,th in T:
        w=[rec(x)[1] for x in sl if rec(x) and (o.get(x,'')[:6]!='M_char' or x in r)]
        if not(any(x['paint'] for x in w) and not fl&1 or any(x['uv1'] for x in w) and not fl&2): continue
        if cm is None: cm=index(('props','cp11demonssouls/model','levels'),'.cmdl')
        for c in sorted((x for k,v in cm.items() if (re.match(ob+r'(_|$)',k) and not re.search('collision|havok',k) if th else k==ob) for x in v),key=len):
            try: g,ma=L.model(L.res(path(c))); m,_=L.read(L.res(g))
            except Exception: continue
            p=m['pos'][:,L.SW]*100
            if set(sl)<={L.nm(x) for x in ma.values()} and np.abs(np.array([*p.min(0),*p.max(0)])-np.array(box)).max()<(1 if th else 5): A.append((n,('cmdl',path(c)))); break
        else: print('LEFT OUT the painted shape of',ob,sl[:3])
    print('surfaces that were stand-ins',len(o),'read now',sorted(r),'| objects with their paint',[a.split('/')[-2] for a,_ in A]); return list(r.values()),A
def more(jobs):
    ali=[]; want={}; no=[]; D=R+'NexusUE/Content/Ds/Data/'; J=json.load(open(D+'film.json')); inn={x[0] for f in J.values() for x in f.get('body',[])}
    try: T=L.OUT+'Things.dsr'; T=open(T,'rb').read(64<<20) if os.path.exists(T) else b''
    except OSError: T=b''
    for n in sorted(inn):
        full=n+'.'+n.split('/')[-1]; p=FILM.get(n)
        if p and os.path.exists(L.res(p)): x=('cmdl',p); want[x]=n.split('/')[-1]; ali.append((full,x))
        elif p or full.encode() not in T: no.append(n)
    mark={b[0] for f in J.values() for x in f.get('fx',[]) if x[1][:6]=='decal:' for b in x[15]}; mark|={b[0] for l in json.load(open(D+'fxdecal.json')).values() for b in l}; mt=index(('particles','cinematics','materials'),'.cmat'); surfs=[]
    import ds_surf as SU
    for n in sorted(mark):
        q=mt.get(key(n)); q=q and path(sorted(q,key=len)[0]); a='/Game/Ds/dcl/MI_%s.MI_%s'%(n,n)
        if q and SU.decal(q): surfs.append((a,q,SU.decal))
        elif a.encode() not in T: no.append('mark '+n)
    hot=0
    for q in sorted({path(f) for v in index(('characters',),'.cmat').values() for f in v}):
        try:
            if SU.body(q)['master']!='M_char' or not SU.ember(q): continue
        except Exception: continue
        n=q.split('/')[-1].split('.')[0].lower().replace("'",'')+'_ember'; surfs.append(('/Game/Ds/MI/%s.%s'%(n,n),q,SU.ember)); hot+=1
    red=0; seen=set()
    for q in sorted({path(f) for v in index(('characters','parts'),'.cmat').values() for f in v}):
        n=q.split('/')[-1].split('.')[0].lower().replace("'",'')+'_blood'
        if n in seen: continue
        try:
            if not SU.bloody(q): continue
        except Exception: continue
        seen.add(n); surfs.append(('/Game/Ds/MI/%s.%s'%(n,n),q,SU.bloody)); red+=1
    print('surfaces that can be bloody',red); assert red>200,'the blood masks could not be read'
    feet=0
    for n,v in sorted(index(('parts',),'.cmat').items()):
        if n.startswith('dcl_ft_'): surfs.append(('/Game/Ds/dcl/MI_%s.MI_%s'%(n,n),path(sorted(v,key=len)[0]),SU.decal)); feet+=1
    print('surfaces of footprints',feet); assert feet>=28,'the footprints could not be read'
    fly=0
    for k,q in((22612,'$/weapons/projectiles/proj_arrows/****/knife_throwing_000022612_06e12f00.cmdl'),(22613,'$/weapons/projectiles/proj_arrows/****/knife_throwingpoison_000022613_e7dc0bbb.cmdl'),(22626,'$/weapons/projectiles/proj_arrows/****/knife_throwingafrican_000022626_9383c42f.cmdl'),(93003,'$/props/lever/o3602_arrowhead/****/o3602_arrowhead_8a624e65.cmdl')):
        if not os.path.exists(L.res(q)): no.append('projectile %d'%k); continue
        x=('cmdl',q); n='SM_fly%d'%k; want[x]=n; ali.append(('/Game/Ds/things/%s.%s'%(n,n),x)); fly+=1
    print('thrown knives and trap arrows',fly)
    tree='$/props/foliage/trees/tree_sos_01/****/tree_sos_01_bottom_af403cef.cmdl'; x=('burnt',tree); want[x]='tree_sos_01_bottom_burnt'; ali.append(('/Game/Ds/things/tree_sos_01_bottom_burnt.tree_sos_01_bottom_burnt',x))
    for n in('tree_sos_01_ed82c759','tree_barewood_01_97350dbd','tree_stump_rotten_a_4b160221'):
        q=mt.get(key(n)) or index(('props','tiling','objects'),'.cmat').get(key(n)); q=q and path(sorted(q,key=len)[0])
        if q and SU.slider(q) is not None: surfs.append(('/Game/Ds/MI/%s_burnt.%s_burnt'%(n,n),q,SU.burnt))
        else: no.append('burning surface '+n)
    s_,a_=stand_ins(jobs); surfs+=s_
    for n,x in a_: want.setdefault(x,n.split('/')[-1].split('.')[0]); ali.append((n,x))
    print('surfaces that glow from fire',hot); assert hot>100,'the glow of burning bodies could not be read'
    pics=[('/Game/Ds/gobo/T_%s.T_%s'%(n,n),path(sorted(v,key=len)[0])) for n,v in index(('textures',),'.ctxr').items() if n=='burn_gobo_anim_2dgobo']; assert pics
    L.build('More',ali,want,{},there(),jobs,pics,surfs,lambda x: SU.burnt if x[0]=='burnt' else card)
    for x in no: print('LEFT OUT',x,'of a film or an effect: no file for it')
