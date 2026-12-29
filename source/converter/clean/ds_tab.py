import sys,os,re,json,struct,glob,hashlib
from ds_own import R,T,D,GD,J,P,tool
LV='m02_02 m02_03 m03_00 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split()
def part(name,a,b=None,new=''):
    s=open(T+name+'.py',encoding='utf8').read(); i=s.index(a); return s[i:] if b is None else s[i:s.index(b,i)],new
def ends(name,*cuts,**k):
    try: tool(name,*cuts,**k)
    except SystemExit as e:
        if e.code: raise
def vault():
    import cmsh, numpy as np
    o={}
    for f in sorted(glob.glob(GD+'models/levels/**/*mapactionlow*.cmsh',recursive=True)):
        r=cmsh.read(f); p=r['pos']
        for t in r['idx'].reshape(-1,3):
            q=p[t][:,[0,2,1]]*100; n=np.cross(p[t[1]]-p[t[0]],p[t[2]]-p[t[0]])[[0,2,1]]; l=np.linalg.norm(n)
            if l<1e-6: continue
            n/=l; xy=q[:,:2]; i,j=max(((0,1),(0,2),(1,2)),key=lambda k:np.linalg.norm(xy[k[0]]-xy[k[1]])); a,b=sorted([tuple(xy[i]),tuple(xy[j])])
            o['Tutorial' if 'm08' in f else 'Boletaria',*(round(float(v)) for v in(*a,*b,q[:,2].min(),q[:,2].max())),round(float(n[0]),3),round(float(n[1]),3)]=1
    open(D+'vault.txt','w',newline='\n').write('\n'.join(' '.join(map(str,x)) for x in o)+'\n'); print('vault rows',len(o))
def col(lv):
    if lv in('tut','bol','nex'): os.environ['COL_MAP']=lv; return tool('tut_col')
    if lv=='b12': return tool('b12_collision',part('b12_collision',"    sc=json.load(open(OUT+'scene.json'))"))
    os.environ['LV']=lv; cut=part('lv_collision',"    sc=json.load(open(OUT+'scene.json'))")
    if lv=='nexusdeep': import nd_scene; nd_scene.setup()
    tool('lv_collision',cut)
def masks():
    o={}
    for f in sorted(glob.glob(GD+'other/collision/materials/_cmn/*.ccmt')):
        b=open(f,'rb').read(); v=[struct.unpack_from('<Q',b,m.end())[0] for m in re.finditer(rb'\x44\x01\x97\xd8\x08',b)]
        if len(v)==2: o[os.path.basename(f)[:-5]]=v
    os.makedirs(R+'out',exist_ok=True); P(R+'out/ccmt_masks.json',o); print('collision materials',len(o))
EXPORT=lambda: sorted(dict(J(T+'lv_names.json'),tut='Tutorial',bol='Boletaria',b12='Boletaria12',nexusdeep='NexusDeep',**{'':'Nexus'}).items())
def short(d,n):
    k=160-len(d); l=(k-1)//2; return n if len(n)<k else n[:l]+'_'+n[len(n)-(k-1-l):]
def piece(folder,s,q): n=s+'__'+q; d='/Game/Ds/COLS/%s/%s/%s/StaticMeshes'%(folder,n,n); return '%s/%s.%s'%(d,short(d,n),short(d,n))
NOPIECE={'Valley52/m05_01_sec14_pimevaldemon_collision'}
PIECEX={('Valley51/m05_00_sec13_leechmonger_collision','ca')}
def split():
    masks(); os.environ['LIVE']='1'; tool('colsplit',argv=['export_'+k if k else 'export' for k,_ in EXPORT()])
def splits():
    L=[]
    for k,folder in EXPORT():
        E=R+('export_'+k if k else 'export')+'/'
        if not os.path.exists(E+'colsplit.json'): continue
        S=J(E+'colsplit.json')
        for s in sorted(S):
            if folder+'/'+s not in NOPIECE: L.append(' '.join([folder+'/'+s]+['n' if q=='n' else q+'='+piece(folder,s,q) for q,_ in sorted(S[s].items(),key=lambda x:-x[1])]))
    open(D+'colsplit.txt','w',newline='\n').write('\n'.join(L)+'\n'); print('rows',len(L)); os.environ['LIVE']='1'
    tool('hitfilter',("a=glob.glob(R+'NexusUE/Content/%s/COL/%s/**/*.uasset'%(part,m.lower()),recursive=True)","a=[R+'NexusUE/Content/%s/COL/%s/%s/StaticMeshes/%s.uasset'%(part,*[m.lower()]*3)]"))
def way(w):
    os.environ['NOSHUT']='1'; tool('blockers2',argv=(w,))
def shut():
    os.environ['LIVE']='1'; tool('shutcol'); X=J(R+'out/shutcut.json'); L=open(D+'colsplit.txt',encoding='utf8').read().split('\n')
    for i,l in enumerate(L):
        a=l.split()
        if a and a[0] in X: m,s=a[0].split('/'); L[i]=' '.join([a[0]]+[y if y=='n' or not X[a[0]]['pieces'][y.split('=')[0]][1] and (a[0],y.split('=')[0]) not in PIECEX else y.split('=')[0]+'='+piece(m,s,y.split('=')[0]+'x') for y in a[1:]])
    open(D+'colsplit.txt','w',encoding='utf8',newline='\n').write('\n'.join(L))
def chains():
    tool('chains_export',("for k,cm in sorted(props.items()): v=P.export(k,cm,NoClip(['-']),True); print(k,v['bones'],'bones',v['slots'])","")); open(D+'chains.txt','w',newline='\n').write(open(R+'export_chains/chains.txt').read())
def bodylod():
    ends('bodylod',("            if not os.path.exists(R+'NexusUE/Content/Ds/%s/%s_moves/%s_moves/SkeletalMeshes/%s_moves.uasset'%(c,c,c,c)): continue\n",""),argv=('make',)); tool('bodycost',argv=('write',))
    L=open(R+'export_lodb/bodylod.txt').read().split('\n')[:1]+['%s %s'%(k,' '.join('%.5f'%l['q'] for l in v['files'][0]['lods'])) for k,v in sorted(J(R+'export_lodb/lods.json').items())]; open(D+'bodylod.txt','w',newline='\n').write('\n'.join(L)+'\n')
    for f in glob.glob(R+'export_lodb/*/*.glb'): os.remove(f)
def worn():
    base=part('armor_all',"b=open(X.OUT+'char_knight.glb'","\ndef put(","from char_view import KNIGHT,BODY; base=[X.N[i] for i in X.keepset([X.parts(KNIGHT),X.parts(BODY)])]")
    import char_mesh as C; own=C.slots
    for n in('armor_all','hair_all','hair_01','teeth_all'): C.slots=own; tool(n,base,part(n,'import item_tex as T',new='for r in rep: print(*r)\n'))
    C.slots=own; tool('armor_all',base,part('armor_all','import item_tex as T',new='for r in rep: print(*r)\n'),("SETS=[(g,n,'%s_%s'%(g,s))","SETS0=[(g,n,'%s_%s'%(g,s))"),("SETS+=[('m',7100,","SETS=[('m',9909,'m_imperialspy')]; SETS1=[('m',7100,"),
        ("sl='helm' if q[:3]=='hd_' or 'hatrim' in q","sl='helm' if q[:3]=='hd_' or 'hatrim' in q or 'imperialspy_hood' in q"),("for g in 'mf': put('%s_naked'","for g in '': put('%s_naked'"))
    C.slots=own; import head_shapes as H; os.makedirs(R+'export_bol/face',exist_ok=True); N={n:i for i,n in enumerate(H.shape_names())}
    for x in 'mf': m,S=H.shapes(H.HD+'fc_%s_0000_head.cmsh'%x); H.glb(R+'export_bol/face/%s_face.glb'%x,H.rig('fc_%s_0000_head'%x),H.bake(m,S,N,{}),m['uv0'])
def faceride():
    import head_shapes as H, face_heads as F
    g=H.G(); N=H.shape_names(); ix={n:i for i,n in enumerate(N)}; T_={k:g.section(k,{H.SH(n):n for n in N}) for k in H.FEAT+['FeatureSliders','Age']}
    use=sorted(({o.get('blendshape') for L in T_.values() for o in L}|{a['shape'] for L in T_.values() for o in L for a in o.get('adjustments',[])})&set(ix),key=ix.get)+[N[c] for c in F.used_channels()]; print('shapes',len(use))
    tool('face_ride',part('face_ride',"names=set(json.load","for x in 'mf':\n    hp=",'used=%r\n'%(use,)))
def cloth():
    import char_export as X; from char_view import KNIGHT,BODY
    keep={X.N[i] for i in X.keepset([X.parts(KNIGHT),X.parts(BODY)])}|{'char_moves'}; tool('cloth_sim',("body=glb_nodes(ROOT+'export_bol/char/char_moves.glb')",'body=%r'%keep))
class Shapes:
    SL=re.compile(r'^(occluder|shadow_caster|default)(_2sided)?(_[0-9a-f]{8})?$')
    def __init__(s,ex):
        import bol_scene as S, b12_scene as B, tut_scene as TS
        s.ex=ex; s.S,s.B=S,B; s.J=J(R+ex+'/scene.json'); s.mat={d['cmat']:q for q,d in s.J['mats'].items()}; s.lv=re.fullmatch(r'export_(b12|m\d\d_\d\d)',ex); s.model=TS.model if ex=='export_tut' or ex.startswith('export_void') else B.model if s.lv else S.model; s.at={}; s.file={}
        if ex!='export_bol' and s.lv: s.bol={d['cmat']:q for q,d in J(R+'export_bol/scene.json')['mats'].items()}
    def paths(s,want=None):
        import bol_convert as C
        need={}
        for i in s.J['inst']:
            if i['m'] not in s.at and (i['m'] in want if want is not None else 'x' not in i): need.setdefault(i['r'],{}).setdefault((i['n'],tuple(round(v,3) for v in i['t'])),[]).append(i['m'])
        for r,L in need.items():
            W=s.S.W; s.S.W=GD+'other/scripts/worlds/'+r[:6]+'_00_00/'; bare=lambda n: re.sub(r'_[0-9a-f]{8}$','',n)
            for x in C.objlist_room(r):
                if not x[0] or x[1] is None: continue
                k=C.nm(x[0]); h=k+'_'+hashlib.md5(x[0].encode()).hexdigest()[:8]; Q=[m for m in L.get((x[4],tuple(round(float(v),3) for v in x[1])),()) if m not in s.at]
                m=next((m for m in Q if m==h),None) or next((m for m in Q if m==k),None) or next((m for m in Q if bare(m)==bare(k)),None)
                if m: s.at[m]=x[0]
            s.S.W=W
        return s.at
    def get(s,m):
        if m in s.file: return s.file[m]
        r=None; p=s.at.get(m)
        if p:
            g,mt,al=s.model(s.S.res(p,'models')); g=g or (al[0] if al and 'collision' in p and not s.lv else None)
            if g:
                import struct as _s
                try: a,_=s.B.mesh(s.S.res(g,'models')); r=(a,{k:s.mat.get(c,c.split('/')[-1][:-5]) for k,c in mt.items()})
                except (ValueError,OSError,_s.error): r=None
            if r and s.lv:
                out=[q for q in r[0]['subs'] if s.SL.match(r[1].get(q[0],'m_default'))]
                if out and len(out)<len(r[0]['subs']): r[0]['subs']=[q for q in r[0]['subs'] if q not in out]
        s.file[m]=r; return r
    def tris(s,m):
        import numpy as np
        r=s.get(m); by={}
        if not r: return []
        for n,a,c,_ in r[0]['subs']: by.setdefault(r[1].get(n,'m_default'),[]).append(r[0]['idx'][a:a+c])
        return [(k,r[0]['pos'].astype('<f4'),np.concatenate(v).astype('<u4').reshape(-1,3).astype(int)) for k,v in by.items()]
    def glb(s,m,path):
        import bol_convert as C
        r=s.get(m); os.makedirs(os.path.dirname(path),exist_ok=True); C.glb(r[0],r[1],path)
def rain():
    sh={}
    def glb(ex,m):
        S=sh.get(ex) or sh.setdefault(ex,Shapes(ex)); S.paths({i['m'] for i in S.J['inst'] if re.search('rain_?blocker',i['m'])}); return [(k,v.astype(float),t) for k,v,t in S.tris(m)]
    import look; look.glb=glb; tool('rain_block',argv=('--live',))
PROPS=r'(c_hang_lady01_clothsim_display|banner_01_(allantcrest|zigzag)_cloth_display|allant_banners_palace_clothshort_display|banner_drape_\w_display)(_[0-9a-f]{8})?'
PAINT={'allant_banners_palace_clothshort_display_51f7fc96'}
def paint(src,f,m):
    import numpy as np
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); bn=bytearray(b[28+n:]); c=open(src,'rb').read(); i=c.find(b'0SOP')
    at=next(struct.unpack_from('<QQ',c,i+24*k+8) for k in range(struct.unpack_from('<H',c,i-8)[0]) if c[i+24*k:i+24*k+4]==b'1LOC')
    for name,d,ct,ty in(('TEXCOORD_1',m['uv1'].astype('<f4').tobytes(),5126,'VEC2'),('COLOR_0',c[i-8+at[0]:i-8+at[0]+at[1]],5121,'VEC4')):
        j['bufferViews'].append(dict(buffer=0,byteOffset=len(bn),byteLength=len(d),target=34962)); bn+=d+b'\0'*(-len(d)%4); j['accessors'].append(dict(bufferView=len(j['bufferViews'])-1,componentType=ct,count=len(m['pos']),type=ty,**({'normalized':True} if ct==5121 else {})))
        for q in j['meshes'][0]['primitives']: q['attributes'][name]=len(j['accessors'])-1
    j['buffers'][0]['byteLength']=len(bn); s=json.dumps(j).encode(); s+=b' '*(-len(s)%4); open(f,'wb').write(struct.pack('<III',0x46546C67,2,28+len(s)+len(bn))+struct.pack('<II',len(s),0x4E4F534A)+s+struct.pack('<II',len(bn),0x004E4942)+bytes(bn))
def mcloth(a='index',b=''):
    M='out/tabmesh/'
    if a=='props':
        for f in(R+'out/hkphys/mcloth_glbindex.json',*glob.glob(R+'out/hkphys/mcloth_parts/*.json')):
            if os.path.exists(f): os.remove(f)
        import mcloth_sim; print('models',sum(map(len,mcloth_sim.glb_index().values())))
        for f in sorted(glob.glob(R+'export*/scene.json')):
            ex=f.replace('\\','/').split('/')[-2]; S=Shapes(ex); w={i['m'] for i in S.J['inst'] if re.fullmatch(PROPS,i['m']) and not i.get('bol')}
            if not w: continue
            S.paths(w)
            for m in sorted(w):
                g=R+M+('export_lyr' if m in PAINT else ex)+'/mesh/%s.glb'%m; S.glb(m,g); print(ex,m)
                if m in PAINT: q,_,_=S.model(S.S.res(S.at[m],'models')); paint(S.S.res(q,'models'),g,S.get(m)[0])
                if os.path.exists(R+'export_propanim/'+m): S.glb(m,R+M+'export_propanim/%s/SK_%s.glb'%(m,m))
        return
    ends('mcloth_sim',("glob.glob(ROOT+'export_*/mesh/%s*.glb'%k)+glob.glob(ROOT+'export_propanim/%s/*.glb'%k)","glob.glob(ROOT+'%sexport_*/mesh/%%s*.glb'%%k)+glob.glob(ROOT+'%sexport_propanim/%%s/*.glb'%%k)"%(M,M)),("glb=os.path.relpath(g,ROOT).replace('\\\\','/')","glb=os.path.relpath(g,ROOT).replace('\\\\','/').replace('%s','')"%M),argv=(a,)+((b,) if b else ()))
def scenes():
    import ds_own as O, linkraw as K; from lt_dump import nm,comp
    m='t2_stone_blocks_03_c'; C=R+'NexusUE/Content/Boletaria/'; d=C+'SM/%s/%s/'%(m,m); mk=lambda p:(os.makedirs(os.path.dirname(p),exist_ok=True),open(p,'w').close()); mk(d+'StaticMeshes/%s.uasset'%m)
    for x in J(R+'export_bol/slots.json')[m]: mk(d+'Materials/%s.uasset'%x); mk(C+'MI/%s.uasset'%x)
    os.makedirs(R+'out/tabcandles',exist_ok=True); O.scene_txt(); BN=[]; g=lambda v:(v[0],v[2],v[1])
    for p in sorted(glob.glob(GD+'other/scripts/worlds/m0[28]*/**/*.cgpr',recursive=True)):
        if 'legacy_inst' in p or b'burn_controller_banner' not in open(p,'rb').read(): continue
        for x in K.B.tree(p):
            q={nm(c.sub):comp(c)[2] for c in x.c}
            if x.n!='banner' or 'DamageListener' not in q or 'Procedural' not in q: continue
            t=q['BaseGameProperties']['#f7642d1d']['Transform']; t=struct.unpack('<12f',bytes.fromhex(t[4:])) if isinstance(t,str) else t; BN.append((t,q['Procedural']['Instance']['Model'].split('/')[-1][:-5],os.path.basename(p)[:-5]))
    row=lambda at,b: ' '.join(['N',at]+['%.4f'%(v+0.) for v in(*g(b[0][0:3]),*g(b[0][6:9]),*g(b[0][3:6]))]+['scene_burn_cloth_'+re.sub(r'(_cloth)?_display_[0-9a-f]{8}$','',b[1])])
    for w in('Boletaria','Tutorial'):
        L=open(D+'scene_%s.txt'%w).read().rstrip('\n').split('\n'); n=lost=0
        for i,l in enumerate(L):
            if l[:2]!='N ': continue
            at=[float(v) for v in l.split()[1:4]]; far=lambda b: max(abs(100*u-v) for u,v in zip(g(b[0][9:12]),at)); b=min(BN,key=far)
            if far(b)>5: lost+=1; continue
            L[i]=row(' '.join(l.split()[1:4]),b); n+=1
        if w=='Boletaria':
            have=[[float(v) for v in l.split()[1:4]] for l in L if l[:2]=='N ']; new=[b for b in BN if b[2][:3]=='m02' and not any(max(abs(100*u-v) for u,v in zip(g(b[0][9:12]),q))<5 for q in have)]
            L+=[row('%.1f %.1f %.1f'%tuple(100*v for v in g(b[0][9:12])),b) for b in new]; n+=len(new)
        print(w,'banners',n,'not found',lost); open(D+'scene_%s.txt'%w,'w',newline='\n').write('\n'.join(L)+'\n')
    tool('fx_place_lv',("if b'.cprt' not in open(p, 'rb').read(): continue","if b'candle_flame01' not in open(p, 'rb').read(): continue"),("                if not fx: continue","                if not fx or 'candle_flame01' not in fx: continue"),("export_fx2/placements_lv_%s.json'","out/tabcandles/placements_lv_%s.json'"),argv=LV)
    tool('lv_candles',("export_fx2/placements_lv_%s.json","out/tabcandles/placements_lv_%s.json")); L=[]
    for q in J(R+'export_b12/others.json')['fx']:
        if q['fx'].endswith('/candle_flame01.cprt') and not(q['fl']&1 and not q['fl']&4): t=q['t']; L.append('V %.1f %.1f %.1f %g'%(t[9]*100,t[11]*100,t[10]*100,round(sum(q['s'])/3,3)))
    s=open(D+'scene_Boletaria.txt').read().rstrip('\n')+'\n# >>> candles 1-2\n'+'\n'.join(dict.fromkeys(L))+'\n# <<< candles 1-2\n'; open(D+'scene_Boletaria.txt','w',newline='\n').write(s)
def gibox(w):
    b=J(R+'out/gi/%s_gi2.json'%w)
    if w=='Nexus' and b['origin_cm'][2]>20000: b['origin_cm'][2]-=48000
    return b
def objmat():
    NONE={'obj_o0300_archstone','obj_o0400_archsword','obj_o1450_nx_portal','nx_sigil_a','nx_sigil_b','nx_sigil_c','nx_sigil_d','invisible','cmn_tol_wood_planks_a'}; HAS={'lg_m_8010_fluted_charred'}
    N=J(T+'lv_names.json'); HOME=dict({'export_tut':'Tutorial','export_bol':'Boletaria','export_b12':'Boletaria12','export_nexusdeep':'NexusDeep'},**{'export_'+k:v for k,v in N.items()})
    BOX=dict(Tutorial='Tutorial',TutorialDragon='TutorialDragon',NexusDeep='Nexus',Boletaria='Boletaria',Boletaria12='Boletaria',Boletaria13='Boletaria13',Boletaria14='Boletaria13'); box=lambda ex:BOX.get(HOME[ex]) or {'Sto':'Storms41' if HOME[ex][3]=='r' else 'Stonefang21','Lat':'Latria31','Val':'Valley51'}[HOME[ex][:3]]
    o={}; cm={}
    for f in sorted(glob.glob(R+'export_*/obj/*/materials.json')+glob.glob(R+'export_*/game/obj/*/materials.json')):
        ex,q=f.replace('\\','/')[len(R):].split('/')[0],f.replace('\\','/').split('/')[-2]; M=J(f)
        for k,v in M.get('materials',M).items():
            if isinstance(v,dict) and v.get('cmat'): cm.setdefault(k,(v['cmat'].lower(),(v.get('use') or {}).get('mode'))); ex in HOME and o.setdefault(k,set()).add((box(ex),q))
    L=['# model surface world asset origin(3) size(3) in cm: clean/ds_tab.py objmat; read by DsData.cpp (Dress)']; g={}
    for k,(c,mode) in sorted(cm.items()):
        if k in NONE or ':' in k or mode=='hair' or re.search('dead_bod|/characters/|/hair|corpse',c) or re.search(r'hair|beard|_dead\b|underbody|head_\d',k) or c.split('/')[1] in('parts','weapons') and k not in HAS: continue
        for w,q in sorted(o.get(k,())): b=g.get(w) or g.setdefault(w,gibox(w)); L.append(' '.join([q,re.sub(r'[^0-9A-Za-z_]','_',k),w,'/Game/Ds/obj/MI_%s/%s'%(w,k)]+['%.1f'%x for x in b['origin_cm']+b['size_cm']]))
    open(D+'objmat.txt','w',newline='\n').write('\n'.join(L)+'\n'); print('rows',len(L)-1)
def program(csdr,n=7):
    for v in('_trinity',''):
        p=GD+'shaders/'+csdr[2:].replace('/****/','/_ps5/')[:-5]+v+'.csdr'
        if not os.path.exists(p): continue
        d=open(p,'rb').read()
        if struct.unpack_from('<I',d,4)[0]<=n: continue
        o=8+20*n; _,_,c,h,at=struct.unpack_from('<5I',d,o); a=o+16+at; return d[a:a+c],d[a+c:a+c+h]
def reads(csdr):
    import sh_trace as S, lyr_gen as G, shaderconv as SC, zlib
    x=program(csdr)
    if not x: return set()
    n='%08x'%zlib.crc32(x[0]); b=R+'out/psx/'+n; H='E:/DemonsSouls/cache/hlsl/'
    if not os.path.exists(H+n+'.hlsl'):
        os.makedirs(R+'out/psx',exist_ok=True); os.makedirs(H,exist_ok=True); open(b+'.bin','wb').write(x[0]); open(b+'.hdr','wb').write(x[1]); t,_=SC.convert_file(b+'.bin'); open(H+n+'.hlsl','w',newline='\n').write(t); os.remove(b+'.bin'); os.remove(b+'.hdr')
    O,bad,first=S.run(n,collapse=True); o=set()
    def f(y):
        k=G.inst_offset(y)
        if k is not None and k>=112: o.add(k)
    for L in O.values():
        for y in L:
            if G.isE(y): G.walk(y,f)
    return o
def inst():
    sys.path.append(os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/gcn'); sys.setrecursionlimit(200000); import lv_mats6 as M6
    tool('inst_pieces'); os.makedirs(R+'export_lyr',exist_ok=True)
    tool('inst_def',("L=json.load(open(R+'export_lyr/layers.json',encoding='utf8'))",'L={}'),part('inst_def',"P=json.load(open(R+'out/inst_progs.json'))")); DEF=J(R+'out/inst_def.json'); PC=J(R+'out/inst_pieces.json'); N=J(T+'lv_names.json')
    MAP={'export':'Nexus','export_bol':'Boletaria','export_b12':'Boletaria12','export_tut':'Tutorial','export_nexusdeep':'NexusDeep','export_void/tut/m08_02':'TutorialDragon',**{'export_'+k:v for k,v in N.items()}}; use={}; prog={}; n=0; L=[]
    def used(c):
        if c not in use:
            try: q=M6.cmat(c)['csdr']; prog[q]=prog[q] if q in prog else reads(q); use[c]=prog[q]
            except Exception as e: use[c]=set(); print('not read',c,repr(e)[:120])
        return use[c]
    BO=(J(R+'export_bol/slots.json'),{q:d['cmat'] for q,d in J(R+'export_bol/scene.json')['mats'].items()})
    for ex,V in PC.items():
        if ex not in MAP: continue
        s=J(R+ex+'/scene.json'); SL=J(R+ex+'/slots.json') if os.path.exists(R+ex+'/slots.json') else None; mt={q:d['cmat'] for q,d in s['mats'].items()}; off=480.0 if ex=='export' else 0.0; k=0
        if SL is None: S=Shapes(ex); S.paths()
        for j,i in enumerate(s['inst']):
            if 'x' in i: continue
            v=[round(x,6)+0.0 for x in V.get(str(j),(1,1,1,1))]
            q=[mt.get(x) for x in SL[i['m']]] if SL and i['m'] in SL else [mt.get(x[0]) for x in S.tris(i['m'])] if SL is None else [BO[1].get(x) for x in BO[0].get(i['m'],())]
            if any(c and c.lower() in DEF and any(abs(v[a]-DEF[c.lower()]['def'][a])>.004 for a in range(4)) and any(abs(v[(b-112)//4]-DEF[c.lower()]['def'][(b-112)//4])>.004 for b in used(c)) for c in q): t=i['t']; k+=1; L.append(' '.join([MAP[ex],i['m']]+['%g'%x for x in [round(t[9]*100,2),round(t[11]*100,2),round((t[10]-off)*100,2)]+v]))
        print(MAP[ex],k,flush=True); n+=k
    open(D+'inst.txt','w',newline='\n').write('# map mesh x y z (cm) and the four numbers of a placed piece, where they differ from the usual ones of its surface (tools/inst_cpd.py; READ from property 2196abb4 of the room files)\n'+'\n'.join(L)+'\n'); print('rows',n,'programs',len(prog))
def lampnear(w,i='0',n='1'):
    import numpy as np, look as K
    K.EX.setdefault('TutorialDragon',['export_void/tut/m08_02']); C={}; SH={ex:Shapes(ex) for ex in K.EX[w]}; [x.paths() for x in SH.values()]
    def load(ex,m):
        if (ex,m) in C: return C[ex,m]
        r=[]
        for e in [ex]+[x for x in K.EX[w] if x!=ex]:
            r=SH[e].tris(m)
            if r: break
        o=[]
        for n,v,t in r: q=v[t]; o.append((n,v.astype(float),t,q.min(1),q.max(1)))
        C[ex,m]=o; return o
    def bounds(ex,m,memo={}):
        L=load(ex,m); return (L[0][1].min(0),L[0][1].max(0)) if L else None
    K.bounds=bounds; B={}; now=[None]*3
    def near(S,C_,Q,P):
        if not B:
            B['I']=np.linalg.inv(np.stack([x[2] for x in S])); B['s']=np.stack([x[4] for x in S]); B['t']=np.stack([x[3] for x in S]); b=[bounds(x[0],x[1]) for x in S]; B['lo'],B['hi']=np.stack([x[0] for x in b]),np.stack([x[1] for x in b]); B['h']=np.abs(B['I']).sum(1)*1.001/np.abs(B['s'])+1e-4
        for j in np.where(np.linalg.norm(C_-P,axis=1)<Q+1.)[0]:
            c=((P-B['t'][j])@B['I'][j])/B['s'][j]; h=B['h'][j]
            if (B['lo'][j]<=c+h).all() and (B['hi'][j]>=c-h).all(): now[:]=c-h,c+h,None; yield j
    def glb(ex,m):
        a,b,_=now
        for n,v,T_,lo,hi in load(ex,m):
            k=np.where((lo[:,0]<=b[0])&(hi[:,0]>=a[0])&(lo[:,1]<=b[1])&(hi[:,1]>=a[1])&(lo[:,2]<=b[2])&(hi[:,2]>=a[2]))[0]
            if len(k): u,j=np.unique(T_[k],return_inverse=True); yield n,v[u],j.reshape(-1,3)
    K.glb=glb; s=open(T+'lampfall.py',encoding='utf8').read(); s=s[:s.index("if __name__=='__main__':")]; a="    for j in np.where(np.linalg.norm(C-P,axis=1)<Q+1.)[0]:"; assert a in s
    g={'__name__':'lampfall','NEAR':near}; exec(compile(s.replace(a,"    for j in NEAR(S,C,Q,P):"),'lampfall','exec'),g); g['init'](w); o=[]; c=[0,0,0]
    for a in list(g['lamps'](w))[int(i)::int(n)]:
        s,b=g['near'](a); q=list(map(float,a[6:9])); KP=g['KEEP']; kp=w in KP and abs(q[2]-KP[w][2])<3000 and sum((q[i]-KP[w][i])**2 for i in range(3))**.5<KP[w][3]; k=2 if kp else 1 if s>.01 or a[4]=='1' else 0; c[k]+=1
        o.append('N %s %s %s %s %s %d %.2f %.0f'%(w,a[23],a[6],a[7],a[8],k,s,min(b,9)*100))
    os.makedirs(R+'out/lampfall',exist_ok=True); open(R+'out/lampfall/%s_%s_%s.txt'%(w,i,n),'w',newline='\n').write(''.join(x+'\n' for x in o)); print(w,len(o),'lamps: free %d, parts %d, kept %d'%tuple(c))
def lampfit(i='0',n='1'):
    s=open(T+'lampfall.py',encoding='utf8').read(); s=s[:s.index("if __name__=='__main__':")]; g={'__name__':'lampfall'}; exec(compile(s,'lampfall','exec'),g); O=R+'out/lampfall/'
    if i=='join':
        def rows(w):
            f=sorted(glob.glob(O+w+'_*_*.txt'),key=lambda f:int(f.split('_')[-2])); n=int(f[0][:-4].split('_')[-1]); assert len(f)==n,(w,f); X=[list(open(x)) for x in f]; return [X[k%n][k//n] for k in range(sum(map(len,X)))]
        X=sorted((float(l.split()[1]),l) for f in glob.glob(O+'fit_*.txt') for l in open(f)); L=[l for _,l in X]+['K %s %g %g %g %g\n'%(w,*v) for w,v in g['KEEP'].items()]+[l for w in g['WORLDS'] for l in rows(w)]
        L=g['away'](L); open(D+'lampfall.txt','w',newline='\n').write(''.join(L)); return print('reaches',len(X),'rows',len(L))
    import math, fallfit; S={round(max(1.,float(a[16])/100),3) for w in g['WORLDS'] for a in g['lamps'](w)}; r=1.; os.makedirs(O,exist_ok=True)
    while r<160:
        if not any(abs(math.log(r/x))<.05 for x in S): S.add(round(r,3))
        r*=1.09
    with open(O+'fit_%s.txt'%i,'w',newline='\n') as f:
        for x in sorted(S)[int(i)::int(n)]: q,_,_=fallfit.fit(x,1 if x<=1.25 else 2 if x<=11 else 3 if x<=31 else 4,5); h,_=fallfit.fog(x,q); f.write('R %.5g %d '%(x,len(q))+' '.join('%.4g %.4g %.4g %.4g'%(a,e,k,y) for (a,e,k),y in zip(q,h))+'\n')
def selftest(ex):
    import numpy as np, look
    S=Shapes(ex); names=sorted({i['m'] for i in S.J['inst'] if 'x' not in i}); S.paths(); no=[m for m in names if m not in S.at]; bad=[]
    for m in names:
        a,b=look.glb(ex,m),S.tris(m)
        if len(a)!=len(b) or any(x[0]!=y[0] or x[1].shape!=y[1].shape or not (x[1]==y[1]).all() or x[2].shape!=y[2].shape or not (x[2]==y[2]).all() for x,y in zip(a,b)): bad.append((m,[(x[0],len(x[2])) for x in a][:3],[(x[0],len(x[2])) for x in b][:3]))
    print(ex,'names',len(names),'without a path',len(no),no[:5],'different',len(bad)); [print('  ',x) for x in bad[:12]]
def gobos():
    from PIL import Image
    v=Image.Image.save; v=dict(zip(v.__code__.co_freevars,(c.cell_contents for c in v.__closure__ or ()))).get('small')
    if v: Image.Image.save=v
    for f in glob.glob(R+'export_light/gobo/*.png'):
        with open(f,'rb') as q: grey=Image.open(q).mode=='L'
        if grey: os.remove(f); print('was black',f[len(R):])
    s=open(T+'gobo_lum.py',encoding='utf8').read(); g={'__name__':'gobo_lum'}; exec(compile(s[:s.index("out=b''")],'gobo_lum','exec'),g); open(R+'out/gn.txt','w').write('\n'.join(sorted(g['want']))); os.makedirs(R+'export_light/gobo',exist_ok=True)
    tool('gobo_more',("for k in open(R+'out/gn.txt')","FL=glob.glob('E:/DemonsSouls/data/textures_dds/**/*gobo.dds',recursive=True)\nfor k in open(R+'out/gn.txt')"),("glob.glob('E:/DemonsSouls/data/textures_dds/**/'+k+'.dds',recursive=True)","FL if x.replace('\\\\','/').endswith('/'+k+'.dds')")); tool('gobo_cube22'); tool('gobo_lum',argv=('--live',))
def steps(step):
    w=lambda n,a,q: step(n,'ds_tab',a,q); S1='scene_nexus scene_bol scene_tut scene_drg'; S2='w_s_m02_01 '+' '.join('w_s_'+l for l in LV)+' w_dups'; ALL=S1+' '+S2; BODY='rest w_12body w_body_m02_02 w_body_m03 w_body_m04 w_body_m05 w_body_m06 w_body_x'
    w('t_vault','vault','ours'); step('looknumbers','ds_own','looknumbers')
    C=['tut','bol','nex','b12','nexusdeep']+LV; [w('t_col_'+x,'col '+x,{'tut':'scene_tut','bol':'scene_bol','nex':'scene_nexus'}.get(x,'')) for x in C]; CL=' '.join('t_col_'+x for x in C)
    step('t_brkbody','brkbody','',' '.join('t_col_'+x for x in LV)); w('t_split','split',CL); w('t_splits','splits','t_split'); W=('Boletaria','Stonefang','Latria','Storms','Valley'); [w('t_way_'+x,'way '+x,'t_splits partstxt nav w_nav') for x in W]; w('t_shut','shut',' '.join('t_way_'+x for x in W))
    w('t_bodylod','bodylod',BODY); step('t_dmyhang','dmy_hang','','w_body_m05'); w('t_worn','worn',''); w('t_faceride','faceride','t_worn face'); w('t_cloth','cloth','t_worn cloth')
    step('propanim','propanim_export','','help '+ALL); w('chains','chains','help '+ALL); w('t_mcloth','mcloth props','propanim cloth t_worn '+BODY+' '+ALL); M=[(0,30),(30,60),(60,90),(90,120),(120,150),(150,400)]; [w('t_mcloth%d'%a,'mcloth %d %d'%(a,b),'t_mcloth') for a,b in M]; w('t_mclothix','mcloth',' '.join('t_mcloth%d'%a for a,_ in M))
    w('scenetxt','scenes','help scall brkfx smmarks '+S1+' w_s_m02_01')
    w('gobo','gobos','caustic bshadow gobopic film80200j')
    w('t_rain','rain',S2+' scene_bol'); w('t_inst','inst',ALL); w('t_objmat','objmat','obj w_12obj w_ndobj giNexus '+' '.join('w_o_'+l for l in LV if l!='m03_00'))
    P=[('Latria',3),('Boletaria',2),('Valley',2),('Stonefang',1),('Storms',1),('Tutorial',1),('TutorialDragon',1)]; L=['t_lamp%s%d'%(x,i) for x,n in P for i in range(n)]; [w('t_lamp%s%d'%(x,i),'lampnear %s %d %d'%(x,i,n),'caustic '+ALL) for x,n in P for i in range(n)]
    F=['t_lampfit%d'%i for i in range(4)]; [w(f,'lampfit %d 4'%i,'caustic') for i,f in enumerate(F)]; w('t_lampfall','lampfit join',' '.join(L+F))
if __name__=='__main__':
    a=sys.argv; globals()[a[1]](*a[2:])
