import sys,os,re,json,struct,glob
R='E:/DemonsSouls/source/nexus_ue/'; T=R+'tools/'; D=R+'NexusUE/Content/Ds/Data/'; GD='E:/DemonsSouls/data/'
J=lambda p: json.load(open(p,encoding='utf8'))
def P(p,v): 
    with open(p,'w',encoding='utf8',newline='\n') as f: json.dump(v,f,separators=(',',':'),ensure_ascii=False)
ALL=os.environ.get('DS_DEMO')!='1'; WORLDS=('Tutorial','TutorialDragon','Nexus','Boletaria')+(('Stonefang','Latria','Storms','Valley') if ALL else ()); LIT=tuple(w for w in WORLDS if w!='Nexus')
def tool(name,*cuts,main=True,argv=()):
    s=open(T+name+'.py',encoding='utf8').read()
    for a,b in cuts:
        assert a in s,(name,a[:80]); s=s.replace(a,b)
    g={'__name__':'__main__' if main else name,'__file__':T+name+'.py'}; sys.argv=[T+name+'.py',*argv]; exec(compile(s,name+'.py','exec'),g); return g
def names():
    import ui_atlas as A
    def h(s):
        x=0x811c9dc5
        for c in s.upper(): x=((x^c)*0x1000193)&0xffffffff
        return x
    want={hs for k in A.A for hs,_,_ in A.ctal(A.A[k][0])}; out={}
    for f in [GD+'other/eboot.bin']+sorted(glob.glob(GD+'other/ui/**/*.*',recursive=True)):
        if f.endswith(('.ctxr','.bk2','.ctal','.dds')): continue
        for w in set(re.findall(rb'Tex_[A-Za-z0-9_]{2,}',open(f,'rb').read())):
            x=h(w)
            if x in want: out.setdefault('%08x'%x,w.decode())
    os.makedirs(R+'export_bol/ui',exist_ok=True); json.dump(dict(sorted(out.items())),open(R+'export_bol/ui/names_raw.json','w')); print('names',len(out))
def scene(which):
    g=tool({'Nexus':'convert','Boletaria':'bol_convert','Tutorial':'tut_convert'}[which],('glb(m,slots,f);',"SL_[k]=list(dict.fromkeys(slots.get(a,'m_default') for a,*_ in m['subs']));"),("if __name__=='__main__':","SL_={}\nif __name__=='__main__':")); P(g['OUT']+'slots.json',g['SL_'])
def scenelv(lv):
    os.environ['LV']=lv; os.makedirs(R+'export_bol/mesh_fix',exist_ok=True)
    if not os.path.exists(R+'export_bol/mesh_fix/list.json'): P(R+'export_bol/mesh_fix/list.json',[])
    tool('b12_convert' if lv=='m02_01' else 'lv_convert',('used=C.glb(m,slots,f) if not os.path.exists(f) else list(','used=list('),('with Pool(2,B.low) as pool: r=pool.map(one,new,4)','r=[one(x) for x in new]'),("json.dump(bad,open(OUT+'left_out.json','w'),indent=0)","json.dump(bad,open(OUT+'left_out.json','w'),indent=0); json.dump(models,open(OUT+'names.json','w'))"))
    if lv=='m02_01': tool('b12_bodies')
def scenedeep():
    os.environ['LV']='nexusdeep'; os.makedirs(R+'export_bol/mesh_fix',exist_ok=True); os.makedirs(R+'export_nexusdeep',exist_ok=True)
    if not os.path.exists(R+'export_bol/mesh_fix/list.json'): P(R+'export_bol/mesh_fix/list.json',[])
    import nd_scene as N; N.setup(); tool('lv_convert',('used=C.glb(m,slots,f) if not os.path.exists(f) else list(','used=list('),('with Pool(2,B.low) as pool: r=pool.map(one,new,4)','r=[one(x) for x in new]'),("json.dump(bad,open(OUT+'left_out.json','w'),indent=0)","json.dump(bad,open(OUT+'left_out.json','w'),indent=0); json.dump(models,open(OUT+'names.json','w'))")); os.makedirs(R+'out',exist_ok=True); N.step('decals')
def rest(*who):
    import shutil
    g=tool('enemy_export',('L,skip=clips(ch,folder)','L,skip=[],[]'),('for x in (map(tex,[(t,out) for t in sorted(T)])):','for x in [(t,os.path.basename(t)[:-5],None,None) for t in T]:'),main=False)
    for c in who: g['run'](c); shutil.copyfile(R+'export_bol/enemy/%s/mesh.glb'%c,R+'export_bol/enemy/%s/%s_moves.glb'%(c,c))
def restlv(w):
    import shutil,types
    s=open(T+'enemy_export.py',encoding='utf8').read()
    for a,b in(('L,skip=clips(ch,folder)','L,skip=[],[]'),('for x in (map(tex,[(t,out) for t in sorted(T)])):','for x in [(t,os.path.basename(t)[:-5],None,None) for t in T]:')): assert a in s,a[:60]; s=s.replace(a,b)
    E=types.ModuleType('enemy_export'); E.__file__=T+'enemy_export.py'; sys.modules['enemy_export']=E; exec(compile(s,'enemy_export.py','exec'),E.__dict__)
    if w=='extra':
        E.CH['c6031']=dict(s='c6031_oldmonknorobe')
        for lv,c in(('nexusdeep','c4000'),('m04_02','c6031')): o=R+'export_%s/game/enemy/'%lv; os.makedirs(o,exist_ok=True); E.OUT=o; E.run(c); shutil.copyfile(o+c+'/mesh.glb',o+c+'/%s_moves.glb'%c)
        return print('c4000 c6031')
    n='g12_enemy.py' if w=='b12' else 'gw_%s_enemy.py'%w; h=open(T+n,encoding='utf8').read(); h=h[:min(h.index(x) for x in('\ndef one(','\ndef merge(','\nif __name__') if x in h)]+'\n'; sys.argv=['x']; g={'__name__':'h'}; exec(compile(h,n,'exec'),g)
    for lv,L in({'b12':['c2080','c3010','c5010']} if w=='b12' else g.get('PART') or g['WHERE']).items():
        for c in L: o=R+'export_%s/game/enemy/'%lv; os.makedirs(o,exist_ok=True); E.OUT=o; E.run(c); shutil.copyfile(o+c+'/mesh.glb',o+c+'/%s_moves.glb'%c)
        print(lv,L,flush=True)
def empty():
    os.makedirs(R+'NexusUE/Content/Ds/obj',exist_ok=True); os.makedirs(R+'NexusUE/Source/NexusUE',exist_ok=True)
    os.makedirs(R+'export_bol/mesh_fix',exist_ok=True); P(R+'export_bol/mesh_fix/list.json',[])
    os.makedirs(R+'export_lyr',exist_ok=True); P(R+'export_lyr/fade.json',dict(a=-0.33333334,b=5.0))
    os.makedirs(R+'out/fxtrig',exist_ok=True); P(R+'out/fxtrig/place_lv.json',{}); os.makedirs(R+'export_b12/game',exist_ok=True); P(R+'export_b12/game/corpses.json',[])
def marks(src,dst):
    os.makedirs(R+dst,exist_ok=True)
    for f in glob.glob(R+src+'/*.glb'): open(R+dst+'/'+os.path.basename(f)[:-4]+'.uasset','w').close()
def parts():
    o={}
    for f in sorted(glob.glob(R+'export_bol/enemy/*/parts.json')): o[f.replace('\\','/').split('/')[-2]]=[dict(file=q['file'][:-4],skin=q['skinned'],bone=q.get('bone') or '',mask=-1 if q['mask'] is None else q['mask']) for q in J(f)['parts'] if q['file']!='mesh.glb' and (q['skinned'] or q.get('bone')) and q.get('entity')!='alt_body']
    P(D+'parts.json',o)
def film0(): 
    if not os.path.exists(D+'film.json'): P(D+'film.json',{})
def merge(f,*src):
    o=J(R+f) if os.path.exists(R+f) else {}
    for x in src: o.update(J(R+x))
    P(R+f,o)
def elf():
    b=open(GD+'other/eboot.bin','rb').read()
    if b[:4]!=b'\x7fELF':
        n=struct.unpack_from('<H',b,0x18)[0]; h=0x20+32*n
        if b[h:h+4]!=b'\x7fELF': raise SystemExit('eboot.bin is still encrypted: it cannot be read')
        po,pn=struct.unpack_from('<Q',b,h+32)[0],struct.unpack_from('<H',b,h+56)[0]; o=bytearray(b[h:h+po+56*pn])
        for i in range(n):
            f,at,z,m=struct.unpack_from('<4Q',b,0x20+32*i)
            if not f&0x800: continue
            if f&10: raise SystemExit('part %d of eboot.bin is encrypted or packed: it stays shut'%i)
            to=struct.unpack_from('<Q',b,h+po+56*(f>>20)+8)[0]; o+=bytes(max(0,to+z-len(o))); o[to:to+z]=b[at:at+z]
        b=bytes(o)
    os.makedirs('E:/DemonsSouls/source/out',exist_ok=True); open('E:/DemonsSouls/source/out/eboot.elf','wb').write(b)
def caws(*who):
    import caws_events as CE, pickle
    os.makedirs(R+'out/caws',exist_ok=True)
    for p in sorted(glob.glob(GD+'other/characters/*/_cmn/*.caws')):
        n=os.path.basename(p)[:-5]
        if n=='c0000_main' and 'knight' in who: pickle.dump(CE.events(n)[2],open(R+'out/caws_player.pkl','wb'))
        elif n.split('_')[0] in who and n==p.replace('\\','/').split('/')[-3]: pickle.dump(CE.events(n)[2],open(R+'out/caws/%s.pkl'%n,'wb'))
def nexstub():
    PP=J(R+'export_bol/talk/people.json')['Nexus']; os.makedirs(R+'export_void/nexus/face',exist_ok=True); P(R+'export_void/nexus/face/heads.json',{e:{} for e,p in PP.items() if e not in('821','613','694','615') and p['face'].get('own_face')}); P(R+'export_void/nexus/creature_clips.json',[]); P(R+'export_void/nexus/nexus_moves.json',[])
    os.makedirs(R+'NexusUE/Source/NexusUE',exist_ok=True); [open(R+'NexusUE/Source/NexusUE/%s.cpp'%x,'w').close() for x in('DsEventVerbs','DsEvents')]
def fxstub():
    os.makedirs(R+'export_fx2',exist_ok=True)
    if not os.path.exists(R+'export_fx2/gameplay_fx.json'): P(R+'export_fx2/gameplay_fx.json',{'effects':{}})
def evbol():
    sys.argv=['x']; import tut_events as TE; open(D+'ev_Boletaria.lua','w',encoding='utf8',newline='\n').write(re.sub(r'(?m)^warp_list *=','warp_list =',TE.script('m02_00_00_00')))
    clear()
def clear():
    import events_build as E; s=E.read('global_event.lua'); F,_=E.funcs(s)
    def call(verb,word,f=None):
        return ' '+next(l.strip() for l in (F[f] if f else s).split('\n') if re.search(r'proxy *: *%s *\('%verb,l) and re.search(r'\b%s\b'%word,l))
    boss=' '+next(l.strip() for l in F['BlockClear2'].split('\n') if re.match(r' *\t*ClearBossId *=.*param',l)); alone=[l for l in F['BlockClear2_1'].split('\n') if re.search(r'OnKeyTime2 *\(.*"SoloBlockClear"',l)]; assert len(alone)==2,alone
    L=['function ClearListen(proxy)',call('CustomLuaCall','BlockClear2'),'end','function BlockClear2(proxy,param)',boss,call('SetClearBonus','ClearBossId','BlockClear2'),call('OnKeyTime2','BlockClear2_1','BlockClear2'),'end',
       'function BlockClear2_1(proxy,param)',' if proxy:IsLivePlayer() == true then',' '+alone[0].strip(),' elseif proxy:IsGreyGhost() == true then',' if proxy:IsAlive( 10000 ) == true then',' proxy:RevivePlayer();',' end',' '+alone[1].strip(),' end','end','function SoloBlockClear(proxy,param)',call('GetSoloClearBonus','ClearBossId','SoloBlockClear'),'end']
    open(D+'ev_clear.lua','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
def words80000():
    T={int(a):b for a,b in re.findall(r'(?m)^TALK_MSG_(\d+):[0-9A-F]+=(.*)$',open(GD+'text/text/ds/_cmn/talk_msg.en.ctxt',encoding='utf-8-sig').read().replace('\r',''))}
    P(R+'export_void/film/sub.json',[[a,b,T[c].strip()] for a,b,c in J(R+'export_void/film/film.json')['films']['80000']['subtitles']])
def scene_txt():
    s=open(T+'scene_export.py',encoding='utf8').read(); a=s.index('G=rd(EX+'); b=s.index('PLACES_=0')
    g={'__name__':'__main__','__file__':T+'scene_export.py'}; exec(compile(s[:a]+'note=[]; E={}; G={}; fx=[]; cp=lambda x:json.loads(json.dumps(x))\n'+s[b:],'scene_export','exec'),g)
def decals():
    s=open(T+'drg_decals.py',encoding='utf8').read(); g={'__name__':'d','__file__':T+'drg_decals.py'}; exec(compile(s[:s.index("if '--check'")],'drg_decals','exec'),g); import math; O={}
    for k,e,w in(('castle','export_bol',['m02_00_00_00']),('tutorial','export_tut',['m08_00_00_00','m08_01_00_00'])):
        rows=g['read'](w); L=O[k]=[]
        for o in J(R+e+'/others.json')['decals']:
            t=o['t']; z=o['s']; c=[t[9+i]-0.5*z[2]*t[6+i] for i in range(3)]; r=g['pick'](rows,o['n'],c); L.append(dict(r,centre=[round(float(v),4) for v in r['centre']],room=o['room'],m=o.get('m')) if r else None)
        print(k,len(L),'without',sum(x is None for x in L))
    os.makedirs(R+'export_decal',exist_ok=True); json.dump(O,open(R+'export_decal/placements.json','w'),indent=0)
GI={'Nexus':['m01_00'],'Tutorial':['m08_00','m08_01'],'TutorialDragon':['m08_02'],'Boletaria':['m02_00']}
if ALL: GI.update({'Boletaria':['m02_00','m02_01'],'Boletaria13':['m02_02','m02_03'],'Stonefang21':['m06_00','m06_01','m06_02'],'Latria31':['m04_00','m04_01','m04_02'],'Storms41':['m03_01','m03_02','m03_03'],'Valley51':['m05_00','m05_01','m05_02']})
def giread(lv):
    import gi_read, runpy
    os.makedirs(R+'out/gi',exist_ok=True); sys.argv=['gi_read.py',*[f.replace('\\','/') for f in sorted(glob.glob(GD+'lighting/globalillumination/worlds/%s_00_00/**/*.cgpd'%lv,recursive=True))],'--npz',R+'out/gi/%s_all.npz'%lv,'--quiet']; gi_read.main()
def gibox(only=''):
    import numpy as np
    for w,L in GI.items():
        if only and w!=only: continue
        P_=[]; S_=[]
        for l in L: z=np.load(R+'out/gi/%s_all.npz'%l,allow_pickle=True); f=[str(x) for x in z['files']]; k=~z['reserved']&np.array(['void' not in f[i] for i in z['file_index']]); P_.append(z['pos_m'][k]); S_.append(z['spacing_m'][k])
        p=np.concatenate(P_).astype(float)[:,[0,2,1]]; s=np.concatenate(S_); q=p[s<=2] if (s<=2).sum()>100 else p; lo=np.floor((np.percentile(q,.5,0)-8)/2)*2; hi=np.ceil((np.percentile(q,99.5,0)+8)/2)*2
        if w=='Boletaria':
            for a in range(3):
                if (q[:,a]<lo[a]).sum()>=100: lo[a]=np.floor((q[:,a].min()-4)/2)*2
                if (q[:,a]>hi[a]).sum()>=100: hi[a]=np.ceil((q[:,a].max()+4)/2)*2
        d=((hi-lo)/2).astype(int)+1; g=2.
        if w in('Tutorial','Boletaria','Boletaria13','Stonefang21','Latria31','Storms41','Valley51'): g=1.; lo=lo-.5; d=d*2
        json.dump(dict(origin_cm=(lo*100-g*50).tolist(),size_cm=(d*g*100).tolist(),dims=d.tolist(),units='1000 cd/m2; light = A * max(0, 1 + (2D-1).n)'),open(R+'out/gi/%s_gi2.json'%w,'w'),indent=1); print(w,d,lo)
def gibin(w):
    b=bytearray(open(R+'out/gi/%s_gi.bin'%w,'rb').read())
    if w=='Nexus': struct.pack_into('<f',b,24,struct.unpack_from('<f',b,24)[0]-48000)
    open(D+'gi_%s.bin'%{'Boletaria13':'Boletaria_2','Stonefang21':'Stonefang','Latria31':'Latria','Storms41':'Storms','Valley51':'Valley'}.get(w,w),'wb').write(b)
def fogbox():
    if ALL: return tool('fog_boxes',argv=('--live',))
    tool('fog_boxes',(",('light_m02_01.json','m02_01'),('light_m02_02.json','m02_02'),('light_m02_03.json','m02_03')",""),('    for w in SRC:',"    for w in('Tutorial','TutorialDragon','Boletaria'):"),argv=('--live',))
def rooms():
    if ALL: os.chdir(R); return tool('rooms',argv=('--live',*(w for w in WORLDS if w!='TutorialDragon')))
    import zones as Z; Z.W['Boletaria']=(*Z.W['Boletaria'][:2],['export_bol']); os.chdir(R)
    tool('rooms',(",('light_m02_01.json','m02_01'),('light_m02_02.json','m02_02'),('light_m02_03.json','m02_03')",""),argv=('--live','Tutorial','Nexus','Boletaria'))
def smmarks():
    C=R+'NexusUE/Content/'; mk=lambda p:(os.makedirs(os.path.dirname(p),exist_ok=True),open(p,'w').close())
    for e,m in(('export_tut','Tutorial'),('export_bol','Boletaria')):
        for n,L in J(R+e+'/slots.json').items():
            if not re.match('t2_torch|t1_brazier|candle_|firewood|cauldron|chandelier|lantern',n): continue
            mk(C+'%s/SM/%s/%s/StaticMeshes/%s.uasset'%(m,n,n,n)); [mk(C+'%s/SM/%s/%s/Materials/%s.uasset'%(m,n,n,x)) for x in L]
        for x in J(R+e+'/scene.json')['mats']: mk(C+'%s/MI/%s.uasset'%(m,x))
def drglook(): tool('drg_look')
def vignette(): tool('vignette',argv=('--live',)) if ALL else tool('vignette',('for w in sorted(set(W.values())):',"for w in('Tutorial','TutorialDragon','Boletaria'):"),argv=('--live',))
def moviesnd():
    sys.argv=['x','x']; import runpy, numpy as np, wave, film_export as F
    s=open(T+'movie_ue.py',encoding='utf8').read(); g={'__name__':'m','__file__':T+'movie_ue.py'}; exec(compile(s[:s.index('if __name__')] if 'if __name__' in s else s,'movie_ue','exec'),g); O=R+'NexusUE/Content/Ds/snd/'; os.makedirs(O,exist_ok=True); real=g['loud']
    for n in('the_monumental','history_of_the_world','demons_souls_intro'):
        g['NAME']=n; g['loud']=real if n=='the_monumental' else (lambda o:o/2.5)
        if n=='demons_souls_intro':
            import snd_build as SB; vol=lambda b,k:(lambda q:SB.run(q,q.N['pr_%s_%s'%(n,k)])[0][0]['v'][0][3])(SB.Bank(SB.B+b+'.bnk')); s_,m_,v_=vol('cutscene_sfx/cutscene_sfx','sfx'),vol('cutscene_music/cutscene_music','music'),vol('cutscene_vo/en/cutscene_vo','vo'); f8=[(1,0),(0,1),(.7071,.7071),(0,0),(.7071,0),(0,.7071),(.7071,0),(0,.7071)]
            g['SFX']=[(a*s_,b*s_) for a,b in f8]; g['VO']=[(a*v_,b*v_) for a,b in f8]; g['MUS']=[(m_,0),(0,m_),(.7071*m_,0),(0,.7071*m_)]; g['loud']=lambda o:real(o/2.5)
        if os.path.exists(GD+'sound/sound/streams/06_cutscene_vo/en/pr_%s_vo.at9'%n): g['sound'](O+n+'.wav')
        else: print('LEFT OUT',n,'no voice stream')
    F.sound(GD+'sound/sound/streams/03_ambience/title_logo_loop_v1.at9',O+'title_loop.wav')
def intro():
    import clip_links as CL; M=CL.Rooms('../../ui/scripts/_cmn/uifrontend.cgpr'); X=[x for v in M.T.values() for x in v]; at=lambda n:next(x for x in X if x.n==n); L=[]
    b=at('FE_LogoBluepoint'); v=next(v for _,k,v in M.comp(b) if k=='Scene'); d=sorted(l[5] for l in M.out(b)); L.append('still %g %g %g %g'%(v['#59512c7b'],v['#c7fa84a8'],d[-2],d[-1]))
    L.append('press %g'%max(l[5] for x in X if x.n=='LogoMovie' for l in M.out(x))); m=next(v for x in X for _,k,v in M.comp(x) if k=='SetUIToGameValue' and 'TimeToAttractMovie' in str(v)); L.append('attract %g'%m['#06a78b0a']['Value'])
    os.makedirs(D,exist_ok=True); open(D+'intro.txt','w',newline='\n').write('\n'.join(L)+'\n'); print(L)
def looknumbers():
    import ds_surf as S; L=[]; n=lambda p:S.read('$/'+p+'.cmat')['num']; put=lambda m,k,*v: L.append(' '.join([m,k]+['%.6g'%x for x in v]))
    a=n('parts/augite_of_souls/materials/****/obj_augite_of_souls'); s=n('props/deco/o0300_archstone/materials/****/obj_o0300_archstone'); w=n('props/deco/o0400_archsword/materials/****/obj_o0400_archsword'); g=lambda k,i:n('particles/magic/decals/materials/****/vfx_impact_decal_'+k)[i:i+3]
    put('gone','GoneUv',*a[15:17])
    put('char_augite','AugGlow',a[22],a[21],a[20])
    put('char_archstone','StoneB',*s[22:24],*s[20:22]); put('char_archstone','StoneA',*s[27:29],s[25],s[16]*s[24]); put('char_archstone','StoneGlow',s[32])
    put('char_archsword','SwordGlow',w[16],w[17])
    put('char_wpglow','GlowK',a[76]); put('char_wpglow','GlowSx',a[78]); put('char_wpglow','GlowSy',a[79])
    put('char_wpglow','BloodCol',*a[44:47],a[51]); put('char_wpglow','ScorchCol',*a[60:63]); put('char_wpglow','WebCol',*a[84:87],a[91])
    put('soulform','Col',*a[104:107]); put('soulform','Fre',*a[108:111]); put('soulform','Ctl',*a[112:115]); put('soulform','Drift',*a[120:122])
    import lt_names as LN; LN.names=lambda: {LN.fnv(w):w for w in 'RenderSetting Settings TonemapSettingProperties OperationMode MinEV MaxEV Priority CameraProperties EV Light Point Spot ExcludeWater Color Brightness BrightnessUnits Radius RadiusEval ConeAngle PenumbraAngle CastShadow LightFlags GlobalIllumination ColorEvaluator BrightnessEvaluator Value Offset Scale Input Operator'.split()}
    import lt_vol as VO; put('nexus','MinEV',next(r for r in VO.volumes('m01_00') if r['name']=='RENDER_SETTINGS_MAIN')['set']['TonemapSettingProperties']['MinEV'])
    import lt_lights as Q
    for w,lv in(('Boletaria',('m02_01',)),('Storms',('m03_01','m03_02')),('Valley',('m05_00','m05_01','m05_02'))):
        P=[]
        for l in lv:
            Q.G.setdefault(l,'worlds/%s_00_00/**/*.cgpr'%l)
            for r in Q.rows(l):
                if not r['disabled'] and not r['cut'] and r['t'] and (r['d'].get('#fd4b7b3d') or {}).get('ExcludeWater')==0: P+=[r['t'][k]*100 for k in(9,11,10)]
        if P: put('water',w,*P)
    import phantomforms as PF; B='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'
    for who,f,I in(('player','c0000_main_localplayer',{1:1,2:2,3:3}),('people','c0000_main',{1:1,2:2,3:3,4:4,5:5}),('creature','c2000_dregling_v01',{1:3})):
        T=PF.forms(B+f+'.cgpr')
        for i,o in I.items(): put('form_%s%d'%(who,o),'Col',*T[i]['col']); put('form_%s%d'%(who,o),'Fre',*T[i]['fre']); put('form_%s%d'%(who,o),'Ctl',*T[i]['nrm'])
    for k in('char_01','char_02'): put('mark_'+k,'Tint',*g(k,4))
    for k in('glow_01','glow_02'): put('mark_'+k,'Tint',*g(k,4)); put('mark_'+k,'Glow',*g(k,8))
    put('skycard','Col',*n('materials/lighting/****/white_emissive_phalanx_intro_cin')[8:11])
    put('cut_var','VarTile',n('props/foliage/vines/vine_boletaria_ivy/materials/****/vine_boletaria_ivy')[21])
    open(D+'look_numbers.txt','w',newline='\n').write('\n'.join(L)+'\n'); print('\n'.join(L))
def subtitles():
    s=open(T+'movie_ue.py',encoding='utf8').read(); g={'__name__':'m','__file__':T+'movie_ue.py'}; exec(compile(s[:s.index('if __name__')],'movie_ue','exec'),g); L=g['lines']
    open(D+'subtitles.txt','w',encoding='utf8',newline='').write('\n'.join(L('attract_movie','attract_movie')+L('history_of_the_world','history_of_the_world')+L('monumental','the_monumental'))+'\n')
def ours():
    os.makedirs(D,exist_ok=True); T_=dict(re.findall(r'(?m)^BLOOD_MSG_(\d+):[0-9A-F]+=(.*)$',open(GD+'text/text/ds/_cmn/blood_msg.en.ctxt',encoding='utf-8-sig').read().replace('\r',''))); L=[]
    for n,K in J(R+'clean/rules/keys.json').items():
        if n=='note': continue
        k=iter(K); t=re.sub(r'(?:#x\d+:[^#]*#)?(?:<\?\w+\?>|#e\d+#)',lambda m:next(k),T_[n]); assert next(k,None) is None and '#' not in t,(n,t); L.append(n+'='+t)
    open(D+'messages.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
def dups():
    A=J(R+'export_bol/scene.json')['inst']; S_=J(R+'export_b12/scene.json'); near={}
    for i in A:
        if 'x' not in i: near.setdefault(i['m'],[]).append(i)
    n=0
    for i in S_['inst']:
        if any(max(abs(a-b) for a,b in zip(i['t'],j['t']))<.02 and max(abs(a-b) for a,b in zip(i['s'],j['s']))<.01 for j in near.get(i['m'],())): i['in11']=1; n+=1
    P(R+'export_b12/scene.json',S_); print('1-2 shares with 1-1',n)
    for l in 'm02_02 m02_03 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split(): os.environ['LV']=l; tool('lv_dups')
def partstxt():
    if ALL: os.environ['LIVE']='1'; return tool('parts')
    b=open(D+'nav_Boletaria.bin','rb').read(8); open(D+'parts.txt','w',newline='\n').write('# one part only\nN Boletaria Boletaria 0 %d\n'%struct.unpack('<ii',b)[1])
def navlinks(): tool('nav_links') if ALL else tool('nav_links',("W={'Boletaria':('m02',4,0),'Latria':('m04',3,0),'Nexus':('m01',1,480),'Stonefang':('m06',3,0),'Storms':('m03',4,0),'Tutorial':('m08',2,0),'Valley':('m05',3,0)}","W={'Boletaria':('m02',1,0),'Nexus':('m01',1,480),'Tutorial':('m08',2,0)}"))
def veg():
    if ALL:
        return tool('veg_export',('_W={}\n','_W={}; import json as _j; _PL=_j.load(open(R+"clean/rules/plants.json",encoding="utf8"))\n'),('        r=None\n        for d in dirs(Map):\n',"        r=next(('NexusUE/Content/%s/SM/%s/%s/StaticMeshes/%s.uasset'%(d,n,n,n) for d in dirs(Map) if d in _PL['where'].get(n,())),None) if n in _PL['keep'].get(Map,(n,)) else None\n        for d in ():\n"),
            ("ALLD=sorted(d for d in os.listdir(R+'NexusUE/Content') if os.path.isdir(R+'NexusUE/Content/%s/SM'%d))","ALLD=sorted({'Boletaria','Boletaria12','Boletaria13','Boletaria14','Latria31','Latria32','Latria33','Nexus','NexusDeep','Stonefang21','Stonefang22','Stonefang23','Storms40','Storms41','Storms42','Storms43','Tutorial','TutorialDragon','Valley51','Valley52','Valley53','Veg'})"),
            argv=('Tutorial','TutorialDragon','Boletaria','Boletaria12','Boletaria13','Boletaria14','Stonefang21','Stonefang22','Stonefang23','Latria31','Latria32','Storms40','Storms42','Storms43','Valley51','Valley52','Valley53'))
    tool('veg_export',('        r=None\n        for d in dirs(Map):',"        r='NexusUE/Content/%s/SM/%s/%s/StaticMeshes/%s.uasset'%(Map,n,n,n)\n        for d in ():"),("ALLD=sorted(d for d in os.listdir(R+'NexusUE/Content') if os.path.isdir(R+'NexusUE/Content/%s/SM'%d))","ALLD=[]"),argv=('Tutorial','TutorialDragon','Boletaria')+(('Boletaria12','Boletaria13','Boletaria14','Stonefang21','Stonefang22','Stonefang23','Latria31','Latria32','Latria33','Storms41','Storms42','Storms43','Valley51','Valley52','Valley53') if ALL else ()))
def signs():
    from PIL import Image
    X='E:/DemonsSouls/data/textures_dds/ui/textures/'; U=R+'NexusUE/Content/Ds/ui/'; os.makedirs(U+'menu',exist_ok=True); os.makedirs(U+'buttonicons',exist_ok=True)
    for n in('bp_logo_screen','sie_logo_screen'): Image.open(X+'frontend/_ps5/%s.dds'%n).convert('RGB').save(U+'menu/Tex_%s.png'%n)
    L=['ps4_'+x for x in 'button_circle button_cross button_square button_triangle dpad_d dpad_l dpad_lr dpad_r dpad_u dpad_ud l1 l2 l3 options r1 r2 r3 share stick_l stick_r touchpad touchpad_left touchpad_right touchpad_swipe'.split()]
    for n in L: Image.open(X+'buttonicons/_ps5/%s.dds'%n).convert('RGBA').save(U+'buttonicons/%s.png'%n)
    import ui_atlas as A
    P_,Q=A.sprites('cc')
    for i,(r,_) in enumerate(sorted(Q.items())): pg,a,b,c,d=r; Image.fromarray(P_[pg][int(b):int(d+.99),int(a):int(c+.99)].copy(),'RGBA').save(U+'menu/Tex_cc_%d.png'%i)
    print('logos 2, button signs',len(L),'creator pictures',len(Q))
def decalslv():
    os.chdir(R+'out'); tool('lv_decals'); os.chdir(R+'out')
    tool('lv_decals',("f=R+'export_'+lv+","f=R+'export_b12'+"),("open(R+'export_'+lv+","open(R+'export_b12'+"),argv=('m02_01',))
def arrows():
    os.chdir(R); tool('proj_make'); os.chdir(R); tool('bow_make',('export_proj/make.py','tools/proj_make.py'))
def levels0():
    import conv_level as C; print('\n'.join(C.convert(os.environ['DS_GAME'],R+'NexusUE/Content/Clean/').values()))
def brksnd():
    import shutil; O=R+'NexusUE/Content/Ds/snd/brk/'; os.makedirs(O,exist_ok=True); n={}
    for d in('export*/brk/snd/','export*/game/brk/snd/','export_void/*/*/brk/snd/'):
        for f in sorted(glob.glob(R+d+'*.wav')):
            b=os.path.basename(f)
            if b not in n and not b.startswith('_'): shutil.copyfile(f,O+b); n[b]=f
    J_={t[0] for f in glob.glob(R+'NexusUE/Content/Ds/Data/brk_*.json') for g in json.load(open(f,encoding='utf8')).get('sounds',{}).values() for l in g for t in l}
    miss=sorted(x for x in J_ if x+'.wav' not in n); print('sounds',len(n),'named in the tables',len(J_),'without a file',len(miss),miss[:10])
    if not n: sys.exit('no sound of breaking things was found')
def bodies0(*only):
    import conv_body as C; r=C.convert(os.environ['DS_GAME'],R+'NexusUE/Content/Clean/',only=list(only) or None); bad=[(x['name'],y) for x in r for y in x['faults']]; print('files',len(r),'bodies',sum(x['meshes'] for x in r),'moves',sum(x['moves'] for x in r),'faults',len(bad),bad[:6])
    if not only and (sum(x['meshes'] for x in r)<100 or sum(x['moves'] for x in r)<1000): sys.exit('hardly any body or move was made: %d, %d'%(sum(x['meshes'] for x in r),sum(x['moves'] for x in r)))
def launchart():
    from PIL import Image
    X='E:/DemonsSouls/data/textures_dds/ui/textures/gallery/'; O=R+'export_bol/launch/'; os.makedirs(O+'cards',exist_ok=True)
    for f,o,w in [('loading_env/_ps5/nexus','bg',2400)]+[('loading_character/_ps5/loading_'+n,'cards/'+n,900) for n in('monumental','patches','maiden','sagefeke')]:
        im=Image.open(X+f+'.dds').convert('RGB'); im.resize((w,int(im.height*w/im.width)),Image.LANCZOS).save(O+o+'.png',optimize=True)
    print('launcher pictures 5')
def nokeys():
    tool('menu_art',('ramp(); keys(); art()','ramp(); art()'))
def lookend():
    for w in LIT:
        p=D+'look_%s.txt'%w; s=open(p,encoding='utf8').read(); open(p,'w',encoding='utf8',newline='\n').write(s.replace(' | fh 0 | fa 0',''))
def arch():
    tool('snd_arch',argv=('--live',)) if ALL else tool('snd_arch',("(('bol',5),('sto',4),('lat',4),('shr',4),('val',4))","(('bol',1),)"),argv=('--live',))
def _live(src,skip=()):
    import shutil
    for f in sorted(glob.glob(R+src+'/*')):
        n=os.path.basename(f)
        if not n.startswith(tuple(skip) or ('\0',)) and os.path.isfile(f): shutil.copyfile(f,D+n)
    for pat,to in(('export_*/game/voice/*.wav','voice'),('export_*/game/film/sound/*.wav','film_snd')):
        os.makedirs(R+'NexusUE/Content/Ds/'+to,exist_ok=True)
        for f in glob.glob(R+pat):
            g=R+'NexusUE/Content/Ds/%s/%s'%(to,os.path.basename(f))
            if not os.path.exists(g): shutil.copyfile(f,g)
def looknew():
    import shutil; tool('b1314_look'); [shutil.copyfile(f,D+os.path.basename(f)) for f in glob.glob(R+'out/look_new/look_*.txt')]
def join12(): tool('g12_merge',("shutil.copy(R+'export_b12/nav_Boletaria_joined.bin',O+'nav_Boletaria.bin')",'pass')); _live('export_b12/game/merged')
def joinall(): tool('lv_merge'); _live('out/merged_worlds')
def joindeep():
    os.makedirs(R+'NexusUE/Content/Ds/film_snd',exist_ok=True); tool('nd_merge')
    g=J(D+'game.json'); g['maps']['Nexus']['dummies']=[{k:x[k] for k in('part','model','ent','pos','yaw')} for x in J(R+'export_nexusdeep/game/game_add.json')['dummies']['parts']]; P(D+'game.json',g); print('bodies that never fight',len(g['maps']['Nexus']['dummies'])); sprows()
    os.makedirs(R+'out',exist_ok=True); tool('gaps22_o3600'); o=J(D+'objects.json'); [o.setdefault(k,v) for k,v in J(R+'out/gaps22_o3600_marks.json').items()]; P(D+'objects.json',o)
def sprows():
    G=J(D+'game.json'); S={x['id']:x for x in J(R+'export_bol/data/SpEffectParam.json')}; new=[]
    for s in sorted({s for v in G['npc'].values() for s in v.get('sp',[])}):
        if str(s) not in G['sp'] and s in S: G['sp'][str(s)]=dict(fire=S[s]['fireAttackPower'],mag=S[s]['magicAttackPower'],phys=S[s]['physicsAttackPower'],fx=S[s]['bpFXType'],info=S[s]['stateInfo']); new.append(s)
    print('lasting effects added',new); P(D+'game.json',G)
def sndworlds():
    os.environ['LVF_COPY']='1'
    tool('lvf_snd_pack',('"size=lambda f:os.path.getsize(FROM(f))")','"size=lambda f:os.path.getsize(FROM(f)) if os.path.exists(FROM(f)) else 0"); sub("M={}\\nfor w,C in MV.items():","for w_,C_ in MV.items(): have[who.get(w_,w_)]|={k for k in C_ if CLIP.match(k)}\\nM={}\\nfor w,C in MV.items():"); sub("        if os.path.getsize(d)!=size(f): sys.exit(\'not written over: \'+d)\\n","")'),
      ('"shutil.copyfile(FROM(f),d)")','"os.path.exists(FROM(f)) and shutil.copyfile(FROM(f),d)")'))
    tool('lvf_snd_join',argv=('--live',))
def joinbrk(): tool('lvb_brk',argv=('merge',)); _live('out/merged_worlds_brk',('brk_tag_','summary'))
def joinbodies():
    tool('lvc_corpse_data'); _live('out/merged_worlds_bodies',('report',))
    import math; B=J(D+'bodies.json'); gone={}
    def model(m): n=re.sub(r'^(SM_|body_)','',m.split('/')[-1].split('.')[0]); return re.sub(r'^o05\d\d_','',re.sub(r'(_a\d\d_\d{4}|_\d{4})$','',n))
    for k,m in B['maps'].items():
        kept=[(model(t['mesh']),t['pos']) for t in m.get('treasure',[]) if t.get('mesh')]; o=[]
        for p in m.get('place',[]):
            q=model(p['mesh'])
            if any(q==w and math.dist(p['pos'],x)<15 for w,x in kept): gone[k]=gone.get(k,0)+1; continue
            kept.append((q,p['pos'])); o.append(p)
        m['place']=o
    print('bodies that lay there twice',gone); P(D+'bodies.json',B)
def scope():
    G=J(D+'game.json'); X=J(D+'ppl.json'); w={}; o={}
    for m,v in G['maps'].items():
        for q in v.get('enemies',[]): w.setdefault(str(q['ent']),[]).append(m)
    for k,v in X['people'].items():
        for m in sorted(set(w.get(k,[]))) or [None]: o[m+'/'+k if m else k]=v
    X['people']={k:v for k,v in o.items() if '/' in k}; print('nowhere',[k for k in o if '/' not in k])
    C={r['id']:r.get('npcPlayerDrawType',0) for r in J(R+'export_bol/data/CharaInitParam.json')}; at={}
    for m,v in G['maps'].items():
        for q in v.get('enemies',[]): at.setdefault((re.sub(r'\d+$','',m),str(q['ent'])),[]).append(q)
    for k,v in X['people'].items():
        L=at.get(tuple(k.split('/')),[]); L=[q for q in L if q['npc']==v['npc']] or L; d=C.get(L[0].get('chara'),0) if L else 0; v.pop('draw',None); v.update(dict(draw=d) if d else {})
    print('drawn as',{k:v['draw'] for k,v in X['people'].items() if 'draw' in v}); P(D+'ppl.json',X); eyes()
def eyes():
    L=[]
    for w,V in J(R+'export_bol/talk/people.json').items():
        for e,p in V.items() if isinstance(V,dict) else ():
            f=p.get('face') if isinstance(p,dict) else None
            if not f or not f.get('own_face') or not os.path.exists(GD+f['script']): continue
            b=open(GD+f['script'],'rb').read(4000); v=[]
            for k,d in(('3cd294a2',None),('687f135d',None),('e05a3c3e',(1.,1.,1.))): i=b.find(bytes.fromhex(k)+b'\x10'); v.append(struct.unpack_from('<3f',b,i+5) if i>0 else d)
            if v[0] and v[1]: L.append(' '.join(['npc_'+e]+['%.5g'%x for q in v for x in q]))
    open(D+'eyes.txt','w',newline='\n').write('\n'.join(sorted(set(L)))+'\n'); print('eyes of their own',len(L))
def at(src,dst): 
    import shutil; os.makedirs(os.path.dirname(R+dst),exist_ok=True); shutil.copyfile(R+src,R+dst)
if __name__=='__main__':
    a=sys.argv; globals()[a[1]](*a[2:])
