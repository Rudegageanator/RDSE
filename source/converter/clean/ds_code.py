import sys,os,re,json,struct,glob
from ds_own import R,T,D,GD,J
def put(name,L):
    os.makedirs(D,exist_ok=True); open(D+name,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print(name,len(L),'rows')
num=lambda x:'%.6g'%x
class Program:
    def __init__(s):
        b=s.b=open(GD+'other/eboot.bin','rb').read(); plain=b[:4]==b'\x7fELF'; n=0 if plain else struct.unpack_from('<H',b,0x18)[0]; e=0 if plain else 0x20+n*0x20
        if b[e:e+4]!=b'\x7fELF': raise SystemExit('eboot.bin is still encrypted: it cannot be read')
        po=struct.unpack_from('<Q',b,e+0x20)[0]; ps,pn=struct.unpack_from('<HH',b,e+0x36); H=[struct.unpack_from('<IIQQQQQQ',b,e+po+i*ps) for i in range(pn)]; s.seg=[(h[3],h[2],h[5],h[1]) for h in H if plain and h[0]==1 and h[5]]
        for i in range(n):
            f,o,z,_=struct.unpack_from('<QQQQ',b,0x20+i*0x20); k=f>>20&0xfff
            if f&0x800 and k<pn and H[k][0]==1 and H[k][5]==z: s.seg.append((H[k][3],o,z,H[k][1]))
        s.cv,s.co,s.cz,_=next(x for x in s.seg if x[3]&1); s.code=b[s.co:s.co+s.cz]
    def at(s,v):
        for a,o,z,_ in s.seg:
            if a<=v<a+z: return v-a+o
    def word(s,v): o=s.at(v); return s.b[o:s.b.index(b'\0',o)].decode('latin1')
    def named(s):
        G={}; q=lambda m,k: struct.unpack('<i',m[k])[0]
        for m in re.finditer(rb'\x48\x8d\x3d(....)\x89\x05....\xe8....(?=\x48\x8d\x3d....\x89\x05(....)|\x89\x05(....))',s.code,re.S):
            p=s.cv+m.start(); e=s.cv+m.end(); G[e+13+q(m,2) if m[2] is not None else e+6+q(m,3)]=p+7+q(m,1)
        return G
def ranges():
    P=Program(); G=P.named(); O={}
    for m in re.finditer(rb'\xc5\xfc\x10\x05(....)(.{0,140}?)\xe8....',P.code,re.S):
        p=P.cv+m.start(); o=P.at(p+8+struct.unpack('<i',m[1])[0]); N=[]
        if o is None or m[0].count(b'\x8b')<2: continue
        for k in re.finditer(rb'\x8b[\x05\x0d\x15\x35](....)',m[0],re.S):
            g=G.get(p+k.end()+struct.unpack('<i',k[1])[0])
            if g is not None and P.at(g): N.append(P.word(g))
        if len(N)==2 and N[0].startswith('CharacterCreator_') and N[1]==N[0]+'_Initial': O.setdefault(N[0][17:],[float('%.6g'%x) for x in struct.unpack_from('<6f',P.b,o)])
    assert len(O)>50,('sliders of the creator',len(O)); return O
ROWS='''1 SKIN_AGE Skin_Age AGE 1|1 SKIN_WEIGHT Skin_Weight WEIGHT 1|2 FACE_ADJUST_X Face_Offset_X MOVEFACE_X 1|2 FACE_ADJUST_Y Face_Offset_Y MOVEFACE_Y 1|2 FACE_ADJUST_Z Face_Offset_Z MOVEFACE_Z 1|3 BROW_CONTROL_X Brow_Offset_X MOVEBROW_X 1
3 BROW_CONTROL_Y Brow_Offset_Y MOVEBROW_Y 1|3 BROW_CONTROL_Z Brow_Offset_Z MOVEBROW_Z 0|4 EYE_POSITION_X Eyes_Offset_X MOVEEYES_X 1|4 EYE_POSITION_Y Eyes_Offset_Y MOVEEYES_Y 1|4 EYE_POSITION_Z Eyes_Offset_Z MOVEEYES_Z 1|5 EAR_POSITION_X Ears_Offset_X MOVEEARS_X 1
5 EAR_POSITION_Y Ears_Offset_Y MOVEEARS_Y 1|5 EAR_POSITION_Z Ears_Offset_Z MOVEEARS_Z 1|6 NOSE_POSITION_X Nose_Offset_X MOVENOSE_X 1|6 NOSE_POSITION_Y Nose_Offset_Y MOVENOSE_Y 1|6 NOSE_POSITION_Z Nose_Offset_Z MOVENOSE_Z 1|6 NOSE_BONE Nose_BoneDepth NASALBONE 1
7 MOUTH_POSITION_X Mouth_Offset_X MOVEMOUTH_X 1|7 MOUTH_POSITION_Y Mouth_Offset_Y MOVEMOUTH_Y 1|7 MOUTH_POSITION_Z Mouth_Offset_Z MOVEMOUTH_Z 1|2 CHEEKS_POSITION_X Cheeks_Offset_X MOVECHEEKS_X 1|2 CHEEKS_POSITION_Y Cheeks_Offset_Y MOVECHEEKS_Y 0
2 CHEEKS_POSITION_Z Cheeks_Offset_Z MOVECHEEKS_Z 0|8 JAW_POSITION_X Jaw_Offset_X MOVEJAW_X 1|8 JAW_POSITION_Y Jaw_Offset_Y MOVEJAW_Y,MOVEJAW_Y_NEG 1|8 JAW_POSITION_Z Jaw_Offset_Z MOVEJAW_Z,MOVEJAW_Z_NEG 1|8 JAW_CLEFT Face_CleftChin_Depth CLEFTCHIN 1'''
COLOURS='Iris_Primary Iris_Secondary Hair_Head Hair_Sideburns Hair_Mustache Hair_Goatee Hair_Eyebrows Teeth_Tint Skin_Tint'.split()
def looks(): creator(False)
def creator(pics=True):
    import head_shapes as H, ui_atlas as A, ds_words
    N={H.SH(n):n for n in H.shape_names()}; g=H.G(); H.icon=lambda t,i: None; O={k:g.section(k,N) for k in H.FEAT+['Skin','Iris','FeatureSliders','Age']+H.OVL+H.ATT}
    for k in H.IFMT:
        for o in O[k]: o['icon']=None
    _,Q=A.sprites('cc'); I={int(n,16):i for i,(_,v) in enumerate(sorted(Q.items())) for n,_ in v}; pic=lambda t: I.get(H.U(t),-1)
    P=H.presets(O); W={n:w for n,w in ds_words.texts(GD+'text/text').values()}; V=ranges(); L=[]
    row=lambda k,*v: L.append('\t'.join([k]+[x if isinstance(x,str) else str(x) if isinstance(x,int) else num(x) for x in v]))
    tex=lambda x: re.split(r'[/.]',x['path'])[-2] if x and x['files'] else ''
    for c,f in enumerate(H.FEAT):
        for o in O[f]: a=(o.get('adjustments') or [{}])[0]; row('part',c,pic(H.IFMT[f]%o['index']),o['blendshape'] or '',a.get('shape',''),float(a.get('factor',0)))
    S=[r.split() for r in ROWS.replace('\n','|').split('|')]; add={o['blendshape']:o['adjustments'][0] for o in O['FeatureSliders'] if o.get('adjustments')}; shape=lambda n: next(o for o in O['Age' if n=='AGE' else 'FeatureSliders'] if o['name']==n)['blendshape']
    for c,t,v,n,m in S: s=[shape(x) for x in n.split(',')]; a=add.get(s[0],{}); d0,d1,_,st,v0,v1=V[v]; row('slide',int(c),s[0],s[1] if len(s)>1 else '',v0,v1,d0,d1,st,int(m),a.get('shape',''),float(a.get('factor',0)),W['UI_CHARCREATOR_'+t])
    for i,k in enumerate(COLOURS): row('colour',i,*V[k+'_S'][4:6],*V[k+'_V'][4:6])
    tone=lambda i: I.get(H.fnv(str(i),0xa126979b),-1) if i<14 else -1
    for i in range(len(O['Skin'])//2): a,b=O['Skin'][2*i:2*i+2]; row('tone',tone(i),*(int(re.search(r'head_(\d+)',x['AlbedoMap']['path'])[1]) for x in(a,b)),*map(float,a['Tint'][:3]))
    for c,k in enumerate(('Hair','Sideburns','Mustache','Goatee','Teeth')):
        for o in O[k]:
            m=sorted({os.path.basename(q)[:-5] for q in (o.get('Asset') or {}).get('models') or []},key=lambda x:(len(x),x)); m=m[:1] if k=='Sideburns' else m; f=lambda e: next((x for x in m if x.endswith(e)),''); v=o.get('overlay') if o.get('EnableOverlay') else None
            row('hair',c,pic(H.IFMT[k]%o['index']),m[0] if m else '',f('_hat'),f('_helm'),tex(v.get('AlphaMask')) if v else '',float(v['AlphaMaskFloat']*v['AlbedoBlendAlpha'] if v else 0))
    for o in O['Eyebrows']: v=o.get('overlay') or {}; row('brow',pic(H.IFMT['Eyebrows']%o['index']),tex(v.get('AlphaMask')),tex(v.get('NormalMap')),float(o.get('Scale',1)),float((o.get('Translate') or [0,0])[1]),float(v.get('AlphaMaskFloat',0)))
    for o in O['Iris']: row('iris',pic(H.IFMT['Iris']%o['index']),tex(o['ParamMap']),tex(o['NormalMap']),float(o['Scale']),*map(float,(o.get('IrisUnknownColour') or [1,1,1])[:3]))
    none=max(enumerate(v for _,v in sorted(Q.items())),key=lambda x:len(x[1]))[0]
    row('decal',-1,none,'','','','',.5,.25,0.,0.,1.,1.,1.); DI={}
    for c,k in enumerate(('Makeup','Tattoos','Scars')):
        for o in O[k]: v=o.get('overlay') or {}; DI[k,o['index']]=len(DI)+1; row('decal',c,pic(H.IFMT[k]%o['index']),*(tex(v.get(x)) for x in('AlbedoMap','NormalMap','RoughnessMap','AlphaMask')),float(o.get('Scale',.5)),float((o.get('Translate') or [0,0])[1]),float(v.get('AlphaMaskFloat',0)*v.get('AlbedoBlendAlpha',0)),float(v.get('NormalBlendAlpha',0)),*map(float,v.get('OverlayTint',[1,1,1,1])[:3]))
    for i,p in enumerate(P):
        a=p['attachments']; w=p['sliders']; sl=[]; X=('Hair','Sideburns','Mustache','Goatee','Eyebrows','Teeth')
        for r in S: n=r[3].split(','); sl.append(float(p['age'] if n[0]=='AGE' else w.get(n[0],0)-(w.get(n[1],0) if len(n)>1 else 0)))
        dc=[(DI[d['group'],d['index']],d) for d in p['decals']][:4]; dc+=[(0,None)]*(4-len(dc)); ti=[float(x/y if y else 1) for x,y in zip(p['skin']['tint'],p['skin']['option_tint'])]
        row('look',pic('Tex_Preset_Icon_%d'%i),*(p['features'][f]['index'] for f in H.FEAT),*sl,p['skin']['index']//2,p['iris']['index'],*map(float,p['iris']['color1'][:3]),*map(float,p['iris']['color2'][:3]),*(a[k]['index'] if k in a else 0 for k in X),
            *(float(q) for k in X for q in(a[k]['tint'][:3] if k in a else (1,1,1))),*ti[:3],*(k for k,_ in dc),*(float(q) for _,d in dc for q in((d['position'][0],d['position'][1],d['scale']) if d else (0,.25,.5))),int(p['voice']),int(p['anim_type']))
    put('creator.txt',L)
    if pics: facepics(O)
def facepics(O):
    import io,numpy as np,head_shapes as H,ds_ownpics as P; from PIL import Image
    N={}; no=[]
    def walk(x,k=''):
        if isinstance(x,dict):
            if str(x.get('path','')).endswith('.ctxr'):
                if k in('AlbedoMap','NormalMap','RoughnessMap','AlphaMask','ParamMap','BodyAlbedoMap','ArmsAlbedoMap','LegsAlbedoMap'): n=re.split(r'[/.]',x['path'])[-2].lower(); N[n]=x['path'] if x['files'] else no.append(n) or x['path']
            else: [walk(v,q) for q,v in x.items()]
        elif isinstance(x,(list,tuple)): [walk(v,k) for v in x]
    walk(O); [print('LEFT OUT creator picture',n) for n in no]; N={n:p for n,p in N.items() if n not in no}; F=R+'export_bol/face/'; os.makedirs(F+'tex',exist_ok=True); json.dump(N,open(F+'pics.json','w'),indent=0,sort_keys=True)
    def mask(o):
        b=bytearray(open(GD+next(q for q in o['overlay']['AlphaMask']['files'] if q.endswith('.dds')),'rb').read()); c,=struct.unpack_from('<I',b,128); struct.pack_into('<I',b,128,{99:98,72:71,78:77,29:28}.get(c,c)); return Image.open(io.BytesIO(bytes(b))).convert('L')
    M=[mask(O[f][1]) for f in H.FEAT]
    for i,n in enumerate(('face_parts_a','face_parts_b')):
        im=Image.merge('RGBA',M[i*3:i*3+3]+[Image.new('L',M[0].size,255)]); w,h=im.size; b=[]; x,y=w,h
        while min(x,y)>=4: b.append(P.bc7(np.asarray(im if (x,y)==(w,h) else im.resize((x,y),Image.BOX)))); x//=2; y//=2
        P.keep(F+'tex/%s.dst'%n,w,h,98,len(b),1,b''.join(b))
    print('creator pictures',len(N),'parts of the face',M[0].size)
n7=lambda v: '%.7g'%(v+0.)
def stage():
    import brk_props as P; from cgpr import varint
    W=GD+'other/scripts/cp11/characters/_cmn/c0000_main_localplayer.cgpr'; M=GD+'other/ui/scripts/_cmn/uistartmenu.cgpr'; LAMP=0x8ad2f8cf; L=[]
    COL,LUM,REACH,EV,EX,PIC,SHADOW,CONE,EDGE=(0xfd4b7b3d,0xe5b43cf8),0xf884324a,0x3a8111d3,0x0a4d37a9,(0xfda8fc66,0x7259c1bb),0xef90bb07,0x8c52f6ee,0xd44da0bb,0xf9f7656a
    fl=lambda b: struct.unpack('<%df'%(len(b)//4),b); const=lambda b: [struct.unpack_from('<f',b,m.end())[0] for m in re.finditer(re.escape(bytes.fromhex('01006af947d104')),b)]
    lamp=lambda T,n: next((x,c) for x in T for c in x.c if x.n==n and c.cls==LAMP)
    def tint(c): b=c.get(*COL); return [round(v,6) for v in fl(b)[:3]] if b else [1.,1.,1.]
    T=P.tree(W)
    for n in('point_env','Point_character_front','Point_character_back','Point_character_face'):
        x,c=lamp(T,n); t=P.xform(x)[0]; k=max(const(c.get(*EX) or b'') or [1.]); lum=k if k>100 else k*c.flt(LUM)
        L.append(' '.join(['own']+[n7(v) for v in(round(t[9]*100,3),round(t[11]*100,3),round(t[10]*100,3),lum,round(c.flt(REACH)*100,3),c.flt(EV,0xe56bac20),c.flt(EV,0x417ae2c6))]+['1' if c.get(PIC) else '0','1' if c.get(PIC) and t[0]<0 else '0']+[n7(v) for v in tint(c)]))
    T=P.tree(M); at=lambda v: (v[2],-v[0],v[1])
    for n in['Spot_character_rim_01']+['Spot_character_fill%d'%i for i in(1,2,3,4,5,6,7,8,9)]+['Spot_character_top_01','Spot_character_ffill_front_01']:
        x,c=lamp(T,n); t=P.xform(x)[0]; cone=const(c.get(CONE))[0]; full=c.flt(0x443bd289,d=cone); edge=const(c.get(EDGE))[0]
        L.append(' '.join(['spot']+[n7(round(v*100,2)) for v in at(t[9:12])]+[n7(round(-v,4)) for v in at(t[6:9])]+[n7(round(v,4)) for v in at(t[0:3])]+[n7(v) for v in(c.flt(LUM)*const(c.get(*EX))[0],c.flt(REACH)*100,*tint(c),full/2,(full-edge)/2)]+['1' if c.bit(SHADOW) else '0']))
    c=next(c for x in T for c in x.c if 0x7a4d0dde in(c.cls,c.sub)); b=next(c.b[p:p+z] for p,z in c.f.values() if b'CCMainMenu' in c.b[p:p+z]); o=2; V={}
    for _ in range(struct.unpack_from('<H',b,0)[0]):
        m,=struct.unpack_from('<H',b,o); o+=2; r={}
        for _ in range(m): h,=struct.unpack_from('<I',b,o); z,p=varint(b,o+4); r[h]=b[p:p+z]; o=p+z
        V[r[0x0fe07306][1:].decode('latin1')]=r
    for n in('CCMainMenu','CCDefault','CCBodyType','CCAnimation'): r=V[n]; f=lambda h: fl(r[h]); L.append(' '.join(['view']+[n7(round(v,5)) for v in(*f(0x221930b3),*f(0x7a1a929d),*f(0x6678c200),*f(0x4c216752),f(0x31d8b0d2)[1],f(0xbc0b8881)[1])]))
    put('stage.txt',L)
PLACES='m02_00:1 m02_00:6 m02_01:1 m02_02:3 m02_03:0 m06_00:0 m06_00:2 m06_01:1 m06_02:0 m04_00:0 m04_00:1 m04_01:1 m04_02:1 m03_01:1 m03_01:0 m03_02:1 m03_03:1 m05_00:0 m05_00:1 m05_01:1 m05_02:2'.split()
OTHERS=dict(m08_00_start='m08_00:0',m08_01_start='m08_01:0',nexus_statue='m01_00:1',nexus_1006='m01_00:3',nexus_1007='m01_00:4',nexus_1008='m01_00:7',nexus_1009='m01_00:2',nexus_1010='m01_00:5')
def arrive():
    from map_data import sections,nm
    E={}; L=[]
    for n,w in[('place_%d'%i,w) for i,w in enumerate(PLACES)]+list(OTHERS.items()):
        m,k=w.split(':')
        if m not in E:
            try: b,S=sections(m+'_00_00')
            except (FileNotFoundError,OSError) as x: print('no map file',m,x); E[m]={}; continue
            E[m]={nm(b,e,struct.unpack_from('<Q',b,e)[0]):struct.unpack_from('<6f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==4}
        v=E[m].get('c0000_%04d'%int(k))
        if v: L.append(' '.join([n]+[n7(x) for x in(round(-v[0]*100,1),round(v[2]*100,1),round(v[1]*100-(48000 if m=='m01_00' else 0),1),round((v[4]-90+180)%360-180,1))]))
    put('arrive.txt',L)
AREA=dict(c5001=200,c5010=201,c5020=202,c7230=203,c4000=100,c5040=301,c6020=302,c5030=303,c5060=400,c3040=401,c5090=500,c5080=501,c6040=502,c5100=600,c4050=601,c6050=602,c1030=801,Latria=402)
def souls():
    G={r['id']:r for r in J(R+'export_bol/data/GameAreaParam.json')}; put('areasouls.txt',['%s %d'%(k,next(x for f,x in G[i].items() if f.endswith('_single'))) for k,i in AREA.items() if i in G])
ROOMS=dict(c5001='m02_00_sec11_phalanx',c5010='m02_01_sec06_towerknight',c5020='m02_02_sec17_penetrator',c7230='m02_03_sec10_allant',c5040='m03_01_adjudicator',c6020='m03_02_sec06_oldhero',c5030='m03_03_sec02_runes',c3040='m04_01_sec11_maneater',c5090='m05_00_sec13_leechmonger',
    c5080='m05_01_sec18_dirtycolossus',c6040='m05_02_sec02_pit',c5100='m06_00_sec16_spider',c4050='m06_01_sec14_flamelurker',c6050='m06_02_sec02_main',c1030='m08_01_sec04_vanguard')
def funnels():
    import brk_props as P; from cgpr import varint
    def late(c):
        b=c.b; z,o=varint(b,c.e); end=o+z
        for part in(0,1):
            if o+4>end: return
            n,=struct.unpack_from('<I',b,o); o+=4
            for _ in range(n): yield b[o+4:o+20],struct.unpack_from('<f',b,o+20)[0]; z,p=varint(b,o+37); o=p+z
    L=[]
    for who,room in ROOMS.items():
        T=P.tree(GD+'other/scripts/worlds/%s_00_00/%s/_cmn/%s.cgpr'%(room[:6],room,room)); x=next(x for x in T if x.n=='boss_soul_to_archstone_generator'); y=next(y for y in T if y.n=='boss_soul_to_archstone'); to={y.g}|{c.g for c in y.c}; t=P.xform(x)[0]; d=[s for c in x.c for g,s in late(c) if g in to]
        lum=max(struct.unpack_from('<f',v,m.end())[0] for z in T if z.n=='boss_soul_light' for c in z.c if c.cls==0x8ad2f8cf for q,n in c.f.values() for v in [c.b[q:q+n]] for m in re.finditer(re.escape(bytes.fromhex('01006af947d104')),v) if len(v)>=m.end()+4)
        L.append(' '.join([who,'boss_soul_to_stone'+('_250' if lum==250000 else '_vanguard' if lum==100000 else '')]+[n7(round(max(d) if d else 0,3))]+[n7(round(v*100,1)) for v in(t[9],t[11],t[10])]+[n7(round(v,4)) for v in(t[0],t[2],t[1],t[6],t[8],t[7])]))
    put('funnels.txt',L)
def headgear():
    import cgpr
    A=GD+'other/scripts/cp11/parts/_cmn/'; A=A if os.path.isdir(A) else GD+'scripts/cp11/parts/_cmn/'; L=[]; NR=dict(boletariaknight_red=9905,boletariaknight_blue=9906,penetrator=9907,imperialspy=9909,bindedcross=8120,fatofficial=9020)
    HAIR={0x0d594619:0,0xfc76583d:1,0x7d4c9f9d:2,0x70336bf4:3}; BEARD={0xa36da58b:0,0xfdc4b38a:1}; put_=lambda *v: L.append(' '.join(map(str,v)))
    for f in sorted(glob.glob(A+'hd_[amf]_*.cgpr')):
        n=os.path.basename(f)[:-5]
        if n.endswith(('_ui','_bossfight')): continue
        m=re.match(r'hd_([amf])_(\d*)_?(.*)',n); nr=int(m[2]) if m[2] else NR.get(m[3]); b=open(f,'rb').read(); a=b.find(bytes.fromhex('8addee6c'))
        if nr is None or a<0: print('LEFT OUT the headgear',n); continue
        z,o=cgpr.varint(b,a+4); k,=struct.unpack_from('<H',b,o); o+=2; V={}
        for _ in range(k):
            q,=struct.unpack_from('<I',b,o); z,p=cgpr.varint(b,o+4); V[q]=b[p:p+z]; o=p+z
        g=lambda q,T: T.get(struct.unpack('<I',V[q])[0],3 if T is HAIR else 0) if q in V else (4 if T is HAIR else 2)
        put_('gear',nr,m[1],g(0x54e455d9,HAIR),g(0xc8887d35,BEARD))
    for f in sorted(glob.glob(A+'hairstyle_*.cgpr')+glob.glob(A+'goatee_*.cgpr')+glob.glob(A+'mustache_*.cgpr')+glob.glob(A+'sideburns_*.cgpr')):
        b=open(f,'rb').read(); c,e,_=cgpr.entities(b); W={}
        for n,_,ix,_ in e:
            s=[x.decode('latin1') for k in ix for x in re.findall(rb'/([A-Za-z0-9_]+)\.cmdl',b[c[k][1]:c[k][1]+c[k][2]])]
            if s: W[n]=s[0]
        if 'full_model' in W: put_('under',W['full_model'],*(W.get(k,'-') for k in('official_hat_model','raggedyrobes_hat_model','helm_model')))
    put('headgear.txt',L)
def steps(step): step('headgear','ds_code','headgear'); step('creator','ds_code','creator','ui'); step('stage','ds_code','stage'); step('arrive','ds_code','arrive'); step('souls','ds_code','souls','params'); step('funnels','ds_code','funnels')
if __name__=='__main__': globals()[sys.argv[1]](*sys.argv[2:])
