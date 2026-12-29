import sys,os,json,time,subprocess,threading
HERE=os.path.dirname(os.path.abspath(__file__)); WD='NexusUE/Content/Ds/Data/'; LD='E:/DemonsSouls/source/nexus_ue/'+WD
S={}; MANY={'fxages','fxblue','fx_blue','bodies0','surf0','surf1','surf2','surf3','surf4','surf5','surf6','surf7','lib_TutorialDragon','lib_Tutorial','lib_Nexus','lib_Latria','lib_Storms','lib_Valley','lib_Stonefang','lib_Boletaria','lib_Things','snd','shade0','giTutorial','giTutorialDragon','giBoletaria','giBoletaria13','giStonefang21','giLatria31','giStorms41','giValley51'}; OUT={'light','sky2','scall','caustic0','fogcommon','boxsnd','brkfx'}; PIC={'gamepics','fx_rain','fx_dragon','fx_items','fx_impact','fx_doors','arrows','gear','fxmodels','augite','launchart','surf','surflist','lib_Things','lib_TutorialDragon','lib_Tutorial','lib_Nexus','lib_Latria','lib_Storms','lib_Valley','lib_Stonefang','lib_Boletaria','signs','ui','gobopic','menuart','menuart2','statusicons','creator'}
def step(n,tool=None,args='',needs=''): S[n]=(tool or n,args,needs.split())
step('params','game_data')
step('names','ds_own','names'); step('looknumbers','ds_own','looknumbers')
step('ui','ui_export','','params names')
step('scene_nexus','ds_own','scene Nexus'); step('scene_bol','ds_own','scene Boletaria'); step('scene_tut','ds_own','scene Tutorial')
step('game','game_build','','params ui')
step('ngp','ngp_data',LD+'game.json','game')
step('rest','ds_own','rest c1030 c2000 c2010 c2020 c3110 c5000 c5001 c5120 c5130 c7130 c7150 c7080')
step('dmy','dmy_build','x','ngp rest')
step('dmy2','scene_data','','dmy')
step('scene_drg','tut_export','scene')
step('parts','ds_own','parts','rest')
step('idles','tut_export','idles','rest')
step('empty','ds_own','empty')
step('obj','obj_export')
step('bodies','bodies11','','scene_bol scene_tut')
step('corpse','corpse_export','','params dmy2 empty obj')
step('events','events_build','','obj')
step('corpse2','corpse_data','','corpse bodies events')
step('tutev','tut_events','--join --11','corpse2 dmy2 idles parts')
step('marks','ds_own','marks export_bol/corpse NexusUE/Content/Ds/corpse','corpse')
step('drgbody','drg_bodies','','tutev marks')
step('brk','brk_export','','scene_bol')
step('brks','brk_sound','','brk')
step('brkp','brk_port','','brks')
step('tbrk','tut_brk','','scene_tut')
step('dbrk','drg_brk','','scene_drg')
step('talk','talk_build','','params elf')
step('people','people_build','','talk game')
step('ppl','people_port','','people tutev')
step('f20000','film_export','','rest')
step('f15','film_new','','rest')
step('f10','wake_film','','rest')
step('nexppl','nexus_people','data','ppl nexstub')
step('nexstub','ds_own','nexstub','people')
step('evbol','ds_own','evbol','tutev')
step('tilt','obj_tilt','','nexjoin')
step('film0','ds_own','film0')
step('nexjoin','nexus_join','','nexppl f10 drgbody film0')
step('f80000','void_film','','rest')
step('words80000','ds_own','words80000','f80000')
step('snd80000vo','ds_own','at export_void/film/sound/scn080000_vo.wav NexusUE/Content/Ds/film_snd/scn080000_vo.wav','f80000')
step('snd80000lfe','ds_own','at export_void/film/sound/scn080000_lfe.wav NexusUE/Content/Ds/film_snd/scn080000_lfe.wav','f80000')
step('snd800003oa','ds_own','at export_void/film/sound/scn080000_3oa.wav NexusUE/Content/Ds/film_snd/scn080000_3oa.wav','f80000')
step('film80000','void_film2','','words80000 nexjoin')
step('fxstub','ds_own','fxstub')
step('films0','film_all','','f20000 f15 f10 fxstub film0')
step('films','film_all','--join','films0 film80000')
step('drgbeast','tut_export','dragon')
step('f80200','tut_export','film','drgbeast')
step('film80200','drg_film','','f80200 fxstub film0')
step('film80200j','drg_film','--join','film80200 films')
step('filmfx','film_scripts','','film80200j film0 film80000')
step('scope','ds_own','scope','nexjoin')
step('think','people_ai','','scope')
step('pages','pages_export','','think')
step('pages2','pages_info','','pages')
step('elf','ds_own','elf')
step('help','help_build','','elf')
step('caws','ds_own','caws knight c1030 c2000 c2010 c2020 c3110 c5000 c5001 c5120 c5130 c6050 c7130 c7150 c7080 bp')
step('snd','ds_sound','','nexjoin tutev boxsnd')
step('spells','spells_build','','params snd')
step('evbeh','evbeh_data','','nexjoin')
step('gen','gen_data')
step('blocks','ai_blocks','','nexjoin')
step('aiwin','ai_window')
step('thinkx','think_extra','','think')
step('fightx','fight_extra','','think')
step('routes','routes_build','','params')
step('blades','blade_edges')
step('deadat','deadat','','caws')
step('objdmy','objdmy','live','nexjoin')
step('bossnames','bossnames','','nexjoin')
step('texts','texts_en','--write '+LD[:-1],'pages2 help film80200j bossnames think subs ours spells')
step('light','lt_export')
step('look','look_export','','light')
step('scall','sc_all','','scene_nexus scene_bol scene_tut')
step('brkfx','sc_brkfx','','brk')
step('smmarks','ds_own','smmarks','scene_tut scene_bol')
step('scenetxt','ds_own','scene_txt','scall brkfx smmarks')
step('nav','nav_build','','game')
step('navt','nav_tut','1')
step('rooms','ds_own','rooms','scene_nexus scene_bol scene_tut decals empty light')
step('pillar','pillar_export')
step('camvol','camvol_build')
step('lockon','lockon_build','','game')
step('bossfade','bossfade_export')
step('chains','chains_export','','scene_nexus scene_bol scene_tut')
step('scan','hkphys_scan')
step('ragdoll','hkphys_ragdoll','','scan')
step('cloth','hkphys_cloth','','scan')
step('addhit','addhit','--out '+LD+'addhit.json','ragdoll')
step('reverb','reverb_build')
step('sndmix','snd_mix','','reverb nexjoin')
step('views','views','LIVE=1','scene_nexus scene_bol scene_tut')
step('sndfall','snd_fall',LD+'snd_moves.json','snd')
step('sndbow','snd_bow',LD+'snd_moves.json','sndfall')
step('sndchains','snd_chains',LD+'snd.json','snd')
step('sndarch','ds_own','arch','sndchains')
step('boxsnd','boxsnd2')
step('sndmagic','snd_magic','','spells sndarch texts')
step('sndwalk','snd_walk','--live','boxsnd sndmagic')
step('decals','ds_own','decals')
step('fogcommon','fogcommon')
for _l in('m01_00','m08_00','m08_01','m08_02','m02_00'): step('gi_'+_l,'ds_own','giread '+_l)
step('gibox','ds_own','gibox','gi_m01_00 gi_m08_00 gi_m08_01 gi_m08_02 gi_m02_00')
step('giTutorial','gi_bake3','Tutorial 1 m08_00 m08_01','gibox'); step('giTutorialDragon','gi_bake3','TutorialDragon 1 m08_02','gibox'); step('giBoletaria','gi_bake3','Boletaria 1 m02_00','gibox'); step('giNexus','gi_bake2','Nexus --files nexus_ out/gi/m01_00_all.npz','gibox')
for _w in('Tutorial','TutorialDragon','Boletaria','Nexus'): step('bin'+_w,'ds_own','gibin '+_w,'gi'+_w)
step('drglook','ds_own','drglook','scene_drg look')
step('fogbox','ds_own','fogbox','drglook look fogcommon gi_m08_00 gi_m08_01 gi_m08_02 gi_m02_00')
step('vign','ds_own','vignette','fogbox')
step('caustic0','caustic_export','','vign'); step('caustic','ds_own','lookend','caustic0')
step('moviesnd','ds_own','moviesnd'); step('intro','ds_own','intro','help'); step('menuart','ds_own','nokeys','ui'); step('menuart2','menu_art2','','menuart'); step('signs','ds_own','signs','menuart2'); step('launchart','ds_own','launchart'); step('statusicons','status_icons','','menuart2 params names')
step('lampk','lampk','','caustic'); step('lampx','lampx','','caustic')
step('shade0','shade_export','m01_00 m02_00 m08_00 m08_01 m08_02','empty'); step('shade','shade_data','--live','shade0')
step('ours','ds_own','ours'); step('partstxt','ds_own','partstxt','nav'); step('links','ds_own','navlinks','nav navt'); step('face','face_export','','texts'); step('gobopic','gobo_export','','light drglook'); step('gobo','gobo_lum','--live','caustic bshadow gobopic film80200j'); step('bshadow','bshadow_export'); step('propanim','propanim_export','','scene_nexus scene_bol scene_tut')
step('filmvo','film_vo','','film80200j'); step('musphase','mus_phase'); step('subs','ds_own','subtitles'); step('veg','ds_own','veg','scene_tut scene_bol scene_drg rooms navt nav partstxt')
step('vfield','vfield_pack')
def worlds():
    LV='m02_02 m02_03 m03_00 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split(); base=list(S); w=lambda n,t,a='',needs='': step('w_'+n,t,a,needs); J=' '.join
    w('12data','g12_data','','nexjoin evbol nexstub empty'); w('12obj','g12_obj','','nexjoin obj'); w('12ev','g12_events','','w_12obj w_12data'); w('12ppl','g12_people','','w_12data talk people')
    w('12body','ds_own','restlv b12','empty'); w('12parts','g12_parts','','w_12body w_12data'); w('12film','g12_film','','w_12body rest'); w('12fv','lvf_film','vo b12','w_12film'); w('s_m02_01','ds_own','scenelv m02_01','scene_bol'); w('12brk','g12_brk','','w_s_m02_01 brkp')
    w('12join','ds_own','join12','w_12ev w_12ppl w_12parts w_12film w_12fv w_12brk'); w('data','lv_game_data','','w_12join'); last=['w_data']
    for x in('m02_02','m03','m04','m05','m06'): w('body_'+x,'ds_own','restlv '+x,'empty')
    bodies=J('w_body_'+x for x in('m02_02','m03','m04','m05','m06','x')); O={'m02':'gw_m02_02_obj','m03':'gw_m03_obj','m04':'gw_m04_obj','m05':'gw_m05_obj','m06':'gw_m06_obj'}; E=dict(O,**{k:v[:-3]+'events' for k,v in O.items()}); before={}
    for l in LV:
        k=l[:3]
        if l!='m03_00': w('o_'+l,O[k],l,'w_12join obj'+(' w_12obj w_s_'+l+('' if l=='m05_00' else ' w_o_m05_00') if k=='m05' else ''))
        if k not in('m04','m05'): w('e_'+l,E[k],l,J(['w_data']+(['w_o_'+l] if l!='m03_00' else [])+before.get(k,[]))); before[k]=['w_e_'+l]; last.append('w_e_'+l)
        if k!='m01' and l not in('m03_00',): w('s_'+l,'ds_own','scenelv '+l,'scene_bol')
    w('e_m04','gw_m04_events','','w_data w_o_m04_00 w_o_m04_01 w_o_m04_02'); w('i_m04','gw_m04_items','','w_e_m04'); w('e_m05','gw_m05_events','','w_data w_o_m05_00 w_o_m05_01 w_o_m05_02'); last+=['w_e_m04','w_i_m04','w_e_m05']
    for k in('m03','m04','m06'): w('t_'+k,'gw_%s_talk'%k,'','talk')
    w('p_m02_02','gw_m02_02_people','m02_02','w_data w_12ppl'); w('p_m02_03','gw_m02_02_people','m02_03','w_p_m02_02'); w('p_m03','gw_m03_people','','w_data w_t_m03 people'); w('p_m04','gw_m04_people','','w_data w_t_m04 people w_e_m04')
    w('p_m05_00','gw_m05_people','m05_00','w_data talk people'); w('p_m05_01','gw_m05_people','m05_01','w_p_m05_00'); w('p_m05_02','gw_m05_people','m05_02','w_p_m05_01'); last+=['w_p_m02_03','w_p_m03','w_p_m04','w_p_m05_02']
    for l in('m06_00','m06_01','m06_02'): w('p_'+l,'gw_m06_people',l,'w_data w_t_m06 people'); last.append('w_p_'+l)
    w('parts_m06','gw_m06_parts','','w_body_m06 w_data'); last.append('w_parts_m06')
    for l in('m02_02','m02_03'): w('f_'+l,'gw_m02_02_film',l,'w_12film rest w_o_%s '%l+bodies); last.append('w_f_'+l)
    for l in('m03_02','m03_03','m04_00','m04_01','m04_02','m05_00','m05_02','m06_00','m06_01','m06_02'): w('f_'+l,'lvf_film',l,'w_12film rest drgbeast w_o_%s '%l+bodies); last.append('w_f_'+l)
    w('fv','lvf_film','vo m02_02 m02_03','w_f_m02_02 w_f_m02_03'); last.append('w_fv')
    w('join','ds_own','joinall',J(last)); w('body_x','ds_own','restlv extra','empty')
    w('ndobj','nd_obj','','nexjoin obj empty'); w('ndev','nd_events','','w_join w_ndobj'); w('ndfilm','nd_film','','w_body_x rest w_ndobj w_ndev'); w('ndjoin','ds_own','joindeep','w_ndev w_ndfilm')
    w('ngp','ngp_data',LD+'game.json','w_ndjoin')
    for n in base: t,a,q=S[n]; S[n]=(t,a,['w_ngp' if x=='nexjoin' else x for x in q])
    p='w_12join'
    for l in LV:
        if l!='m03_00': w('b_'+l,'lvb_brk',l,'w_s_%s w_12join %s'%(l,p)); p='w_b_'+l
    w('brk','ds_own','joinbrk',p+' w_ngp'); w('bodies','lvc_bodies','',J('w_s_'+l for l in LV if l!='m03_00')); w('corpses','lvc_corpse_export','','w_ngp'); w('bodjoin','ds_own','joinbodies','w_bodies w_corpses w_ngp')
    w('look12','b12_look','','look'); w('look1314','ds_own','looknew','w_look12')
    for W in('Stonefang','Latria','Storms','Valley'): w('look'+W,'lv_look',W,'look')
    w('boxl','boxlight_export','all',J('w_look'+W for W in('Stonefang','Latria','Storms','Valley'))); S['drglook']=(*S['drglook'][:2],S['drglook'][2]+['w_look1314','w_boxl'])
    w('s_m03_00','ds_own','scenelv m03_00','scene_bol'); S['rooms']=(*S['rooms'][:2],S['rooms'][2]+['w_look1314','w_boxl','w_s_m03_00']+J('w_s_'+l for l in ['m02_01']+LV if l!='m03_00').split())
    t,a,q=S['caws']; S['caws']=(t,a+' c2030 c2070 c2075 c2080 c2090 c2100 c2101 c2110 c2120 c2130 c3010 c3030 c3040 c3050 c3060 c3070 c3071 c3080 c3090 c3100 c3120 c3130 c3131 c3132 c3133 c3180 c4000 c4010 c4020 c4021 c4022 c4030 c4050 c5010 c5020 c5030 c5031 c5040 c5060 c5070 c5071 c5080 c5090 c5100 c5110 c6020 c6030 c6031 c6040 c6041 c7100 c7110 c7131 c7230',q)
    for l in['m02_01']+LV:
        if l!='m03_00': step('gi_'+l,'ds_own','giread '+l)
    S['fogbox']=(*S['fogbox'][:2],S['fogbox'][2]+['gi_'+l for l in['m02_01']+LV if l!='m03_00'])
    S['giBoletaria']=('gi_bake3',S['giBoletaria'][1]+' m02_01',S['giBoletaria'][2]); S['gibox']=(*S['gibox'][:2],S['gibox'][2]+['gi_'+l for l in['m02_01']+LV if l!='m03_00'])
    for W,L in(('Boletaria13','m02_02 m02_03'),('Stonefang21','m06_00 m06_01 m06_02'),('Latria31','m04_00 m04_01 m04_02'),('Storms41','m03_01 m03_02 m03_03'),('Valley51','m05_00 m05_01 m05_02')): step('gi'+W,'gi_bake3','%s 1 %s'%(W,L),'gibox'); step('bin'+W,'ds_own','gibin '+W,'gi'+W)
    S['shade0']=('shade_export','',S['shade0'][2]); S['partstxt']=(*S['partstxt'][:2],S['partstxt'][2]+['w_s_'+l for l in['m02_01']+LV]+['w_ngp']); S['veg']=(*S['veg'][:2],S['veg'][2]+['w_s_'+l for l in['m02_01']+LV])
    w('dups','ds_own','dups',J('w_s_'+l for l in['m02_01']+LV))
    w('vegold','veg_old','Storms41 Latria33','w_dups veg')
    w('dcl','ds_own','decalslv',J('w_s_'+l for l in['m02_01']+LV))
    if os.environ.get('DS_CLEANMAPS','1')=='1':
        for l in['m02_01']+LV: w('l_'+l,'conv_lv',l,'w_dups w_dcl w_brk')
        for W in('Stonefang','Latria','Storms','Valley'): w('l_'+W,'conv_lv',W,'w_look'+W)
        w('s_deep','ds_own','scenedeep','scene_bol scene_nexus'); w('l_deep','conv_lv','m01_00','w_s_deep')
        import ds_surf; ds_surf.steps(step); L=['m02_01']+LV; at=lambda *q: J(q)
        step('levels','ds_own','levels0','scene_bol scene_tut scene_nexus')
        step('bodies0','ds_own','bodies0','help'); step('broken','conv_brk','','brk tbrk dbrk w_12brk '+J('w_b_'+l for l in LV if l!='m03_00'))
        step('arrows','ds_own','arrows','help'); step('gear','weapons_all','','help'); step('fxmodels','fxm_make','','help'); step('augite','augite_export','','help')
        p='surf w_dups'
        for W in('TutorialDragon','Tutorial','Nexus','Latria','Storms','Valley','Stonefang','Boletaria'): step('lib_'+W,'conv_lib',W,p+' levels '+J('w_look'+x for x in('Stonefang','Latria','Storms','Valley'))); p='lib_'+W
        step('lib_More','conv_lib','More','lib_Things fx_blood filmfx w_ndjoin'); MANY.add('lib_More'); PIC.add('lib_More')
        step('jit','ds_jit','','lib_Things lib_More'); MANY.add('jit')
        step('lib_Things','conv_lib','Things','lib_Boletaria bodies0 broken arrows gear fxmodels augite corpse bodies shade w_corpses obj w_12obj w_vegold gobo bshadow w_dcl '+J('w_o_'+l for l in LV if l!='m03_00'))
    for n in list(S):
        t,a,q=S[n]
        if n not in('w_dups','w_12brk') and any(x.startswith('w_s_') for x in q): S[n]=(t,a,q+['w_dups'])
    S['lockon']=(*S['lockon'][:2],S['lockon'][2]+['w_ngp']); S['views']=(*S['views'][:2],S['views'][2]+['w_s_'+l for l in['m02_01']+LV]+['w_dups'])
    w('snd12','g12_snd','','snd w_dups w_s_m02_01 w_12join')
    for l in LV: w('snd_'+l,'lvf_snd',l,'snd w_snd12 w_ngp'+(' w_dups w_s_'+l if l!='m03_00' else ''))
    w('snd','ds_own','sndworlds',J('w_snd_'+l for l in LV))
    for n in base:
        t,a,q=S[n]; S[n]=(t,a,['w_snd' if x=='snd' else x for x in q])
    w('nav','lv_nav','LIVE=1 Stonefang Latria Storms Valley Boletaria','w_ngp nav navt'); S['links']=(*S['links'][:2],S['links'][2]+['w_nav']); S['partstxt']=(*S['partstxt'][:2],S['partstxt'][2]+['w_nav'])
if os.environ.get('DS_DEMO')!='1': step('brksnd','ds_own','brksnd','brks dbrk w_brk pillar')
def waits():
    def more(n,*x):
        if n in S: t,a,q=S[n]; S[n]=(t,a,q+[y for y in x if y in S and y not in q and y!=n])
    for n in'bossfade boxsnd brkfx bshadow camvol caustic0 chains decals drglook film80200 films0 fogcommon gobopic lampk light look musphase reverb rooms scall scenetxt vfield w_boxl w_look12 w_look1314 w_lookLatria w_lookStonefang w_lookStorms w_lookValley'.split(): more(n,'help')
    more('t_objmat',*[n for n in S if n.startswith('gi') and n[2:3].isupper()])
    more('ngp','nav')
    more('films0','w_12join'); more('film80200','w_12join'); more('levels','caustic'); more('deadat','fx_caws'); more('w_dups','w_12brk')
    more('gear','w_ngp'); more('objdmy','tilt'); more('snd','tilt'); more('brksnd','tbrk'); more('filmvo','filmfx'); more('w_12fv','obj'); more('w_s_deep','help'); more('people','tutev')
    more('gear','game');
    more('bodies0','parts','tutev','w_12join','w_join')
    more('w_i_m04','w_p_m04'); more('spells','fx_sets','fx_shots')
    more('surflist','scene_nexus','scene_bol','scene_tut','scene_drg','w_dups','empty')
    for n in('surflist','lib_Nexus','lib_Things','views','partstxt','rooms'): more(n,'w_s_deep')
    more('w_dups','w_s_deep')
    for i in range(8): more('surf%d'%i,'scene_nexus','scene_bol','scene_tut','scene_drg','w_dups','empty')
    more('fx_new','fx_fxp'); more('fx_sets','fx_fxp'); more('rooms','w_dcl')
    more('curve','empty'); more('w_dcl','help'); [more(n,'empty') for n in list(S) if n.startswith('w_l_')]
    more('film80000','help'); more('lockon','help'); more('films0','elf'); more('lampk','film80200j'); more('navt','w_ngp','ngp'); more('chains','scene_drg'); more('views','scene_drg'); more('decals','scene_bol','scene_tut')
    O=[n for n in S if n.startswith('w_o_')]; E=[n for n in S if n.startswith('w_e_')]
    for n in list(S):
        if n.startswith('w_s_'): more(n,'empty')
        if n[:6] in('w_e_m0',): more(n,*[o for o in O if o[4:7]==n[4:7]])
        if n.startswith('w_f_'): more(n,'w_ndobj',*O,*E)
    more('levels','look','drglook','w_look12','w_look1314')
    more('w_o_m05_02','w_o_m05_01'); Q=sorted(n for n in S if n.startswith('w_snd_m'))
    for a,b in zip(Q,Q[1:]):
        if a[6:9]==b[6:9]: more(b,a)
if os.environ.get('DS_DEMO')!='1':
    worlds()
    step('gamepics','ds_pics','','ui')
    import ds_words,ds_code,ds_curve,ds_lang; [m.steps(step) for m in(ds_words,ds_code,ds_curve,ds_lang)]; PIC.update('font_'+k for k in ds_lang.FONT.values())
    import ds_tab; ds_tab.steps(step)
    import ds_fx; ds_fx.steps(step,set(S)); MANY|=ds_fx.MANY
    import ds_ownpics; ds_ownpics.steps(step); MANY|=ds_ownpics.MANY
    step('augsplit','augite_split','','augite')
    step('fx_fogmarks','ds_fog','','fx_spells fx_rain fx_scene'); [S.__setitem__(n,(*S[n][:2],S[n][2]+['filmfx'])) for n in('fx_wire','fx_body','lampk','gobo') if n in S]; step('fx_skin','ds_fxskin','','fx_fogmarks fx_sets fx_mesh fx_spells fx_scene fx_burn fx_tk fx_magic fx_impact'); MANY.add('fx_skin')
    S['fx_derived']=(*S['fx_derived'][:2],S['fx_derived'][2]+['fx_fogmarks','fx_skin'])
    for n,q in(('rooms','fx_rain fx_burn'),('sndmagic','fx_spells'),('texts','fx_spells'),('lib_Things','fx_derived fx_souls fx_body fogloop ccenv ballcol augsplit creator')):
        if n in S: S[n]=(*S[n][:2],S[n][2]+q.split())
if os.environ.get('DS_DEMO')!='1': step('pairs','ds_pairs','','bodies0'); step('minds','ds_minds','',''); step('crows','ds_crow','','bodies0'); step('region','ds_region','','elf'); step('odd','ds_odd','',''); step('dmymore','ds_dmy','','bodies0 dmy2 strike'); step('folk','ds_folk','','bodies0'); step('blade','ds_blade','','fx_prog'); MANY.add('blade'); step('sndmore','ds_sndmore','','w_snd sndwalk sndbow sndmagic scenetxt fx_burn fx_scene'); step('strike','ds_strike','','sndmore propanim fx_fxp elf help'); step('fx_wind','ds_wind','','fx_grids fx_fogmarks fx_skin'); MANY.add('fx_wind'); step('fx_dice','ds_dice','','fx_wind fx_derived'); MANY.add('fx_dice'); step('fx_stream','ds_stream','','fx_dice fx_grids'); step('fx_ages','ds_ages','','fx_stream fx_dice fx_grids'); step('glow','ds_glow','','fx_ages'); step('hap','ds_hap','','glow'); step('fx_blue','ds_blue','','fx_ages fx_scene scenetxt fx_burn'); step('ails','ds_ails','','params'); step('places','ds_places','','elf'); step('late','ds_late','','elf'); MANY.add('fx_ages'); MANY.add('fx_stream'); step('fx_strip','ds_strip','','fx_ages fx_blue late places fx_dice'); MANY.add('fx_strip'); step('fx_arena','ds_arena','','fx_strip'); MANY.add('fx_arena'); step('fx_contact','ds_contact','','fx_arena bodies0'); MANY.add('fx_contact'); step('fx_bolt','ds_bolt','','fx_contact'); MANY.add('fx_bolt'); step('fx_far','ds_far','','fx_bolt rooms'); MANY.add('fx_far'); step('sway','ds_sway','','propanim'); step('objcol','ds_objcol','',' '.join(n for n in S if n in('events','ours','levels','objdmy','sndmore','scenetxt') or n[:4] in('w_e_','w_o_')))
waits()
if os.environ.get('DS_DEMO')!='1': step('shots','ds_shots','',' '.join(n for n in('sndmore','strike','sndarch','sndchains','sndmagic','fx_strip','fx_arena','fx_contact','fx_bolt','fx_far','dmymore','texts','game','dmy','dmy2','ngp','tutev','w_join','w_12data','w_12join','w_ndjoin','w_ngp') if n in S))
if os.environ.get('DS_DEMO')!='1': step('selfcheck','selfcheck','',' '.join(S))
def left():
    try:
        import ctypes
        class M(ctypes.Structure): _fields_=[('n',ctypes.c_ulong),('load',ctypes.c_ulong)]+[(k,ctypes.c_ulonglong) for k in('all','free','page','left','v','w','x')]
        m=M(); m.n=ctypes.sizeof(M); ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)); return min(m.left,m.free*1.5),m.free
    except Exception: return 1e12,1e12
def helpers(n=''): return min(os.cpu_count() or 4,max(2,int(left()[0]/1e9/GB.get(n,1.5))))
GB={}
class Job:
    def __init__(s):
        import ctypes; s.c=ctypes; s.k=ctypes.windll.kernel32; s.k.CreateJobObjectW.restype=ctypes.c_void_p; s.k.CreateJobObjectW.argtypes=[ctypes.c_void_p]*2
        for f in(s.k.SetInformationJobObject,s.k.QueryInformationJobObject): f.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_void_p,ctypes.c_ulong]+([ctypes.c_void_p] if f is s.k.QueryInformationJobObject else [])
        s.k.AssignProcessToJobObject.argtypes=[ctypes.c_void_p]*2; s.k.TerminateJobObject.argtypes=[ctypes.c_void_p,ctypes.c_uint]; s.k.CloseHandle.argtypes=[ctypes.c_void_p]; s.h=s.k.CreateJobObjectW(None,None); b=(ctypes.c_ulonglong*18)(); b[2]=0x2000; s.k.SetInformationJobObject(s.h,9,b,144)
    def take(s,p): return s.k.AssignProcessToJobObject(s.h,int(p._handle))
    def used(s):
        a=(s.c.c_longlong*6)(); b=(s.c.c_ulonglong*18)(); s.k.QueryInformationJobObject(s.h,1,a,48,None); s.k.QueryInformationJobObject(s.h,9,b,144,None); return (a[0]+a[1])/1e7,b[17]/1e9
    def end(s): s.k.TerminateJobObject(s.h,99)
    def close(s): s.k.CloseHandle(s.h)
STUCK=float(os.environ.get('DS_STUCK') or 300)
def watched(cmd,**k):
    p=subprocess.Popen(cmd,**k)
    try: j=Job(); j.take(p)
    except Exception: j=None
    was=-1; still=0
    try:
        while 1:
            try: r=p.wait(2); break
            except subprocess.TimeoutExpired: pass
            if j is None: continue
            try: now=j.used()[0]
            except Exception: continue
            still=still+2 if now-was<.03 else 0; was=now if still==0 else was
            if still>=STUCK: j.end(); p.wait(); r='stuck'; break
        try: return (r,)+(j.used() if j else (0,0))
        except Exception: return r,0,0
    finally:
        try:
            if j: j.close()
        except Exception: pass
def run(n,game,work):
    np_=os.environ.get('DS_NP') or str(helpers(n)); t,a,_=S[n]; a=a.split(); ev=dict(x.split('=',1) for x in a if '=' in x); a=[x for x in a if '=' not in x]; t0=time.time(); env=dict(os.environ,**ev,**({'DS_ALLWORLDS':'1'} if os.environ.get('DS_DEMO')!='1' else {}),DS_GAME=game,PYTHONUTF8='1',PYTHONHASHSEED='0',PYTHONDONTWRITEBYTECODE='1',OPENBLAS_NUM_THREADS='2',**({} if n in PIC else {'DS_NOPIC':'1'}),**({'DS_MANY':'1','NP':np_} if n in MANY else {}),**({'DS_CWD':'E:/DemonsSouls/source/nexus_ue/out/'} if n in OUT else {})); lg=work+'_log/'+n
    with open(lg+'.txt','w',encoding='utf8') as f: r,cpu,gb=watched([sys.executable,*([os.path.join(HERE,'ds_vfs.py')] if os.path.exists(os.path.join(HERE,'ds_vfs.py')) else ['-m','ds_vfs']),game,work,'strict',lg+'.log',t]+a,stdout=f,stderr=subprocess.STDOUT,env=env,cwd=work,creationflags=0x08000000)
    L=[x.split(' ',1) for x in open(lg+'.log',encoding='utf8').read().split('\n') if x] if os.path.exists(lg+'.log') else []; k=lambda c:[x for a,x in L if a==c]
    return dict(seconds=round(time.time()-t0,1),cpu=round(cpu,1),gb=round(gb,2),np=int(np_) if n in MANY else 1,code=r,game=len(k('G')),shut=k('D')[:40],own=sorted({os.path.abspath(x).replace('\\','/').split('nexus_ue/')[-1] for x in k('S')+k('M')}),made=[x[len(work):] for x in k('O')],last='' if not r else 'did nothing for %d minutes'%(STUCK//60) if r=='stuck' else open(lg+'.txt',encoding='utf8').read().strip().split('\n')[-1][:300])
def again(n,game,work,r):
    if 'Memory' not in str(r.get('last')): return run(n,game,work)
    had=os.environ.get('DS_NP'); os.environ['DS_NP']='3'; q=run(n,game,work); os.environ.pop('DS_NP') if had is None else os.environ.update(DS_NP=had); return q
import shutil as shutil_
def hurt(work,n):
    try: t=open(work+'_log/%s.txt'%n,encoding='utf8',errors='replace').read()
    except OSError: return ''
    i=t.find('Traceback (most recent call last)'); return '' if i<0 else ' '.join(t[i:i+4000].split('\n\n')[0].strip().split('\n')[-1].split())[:300]
def bundle(ds):
    import shutil
    for a,b in(('keydemo','ui/menu'),):
        src=os.path.join(HERE,a)
        for d,_,fs in os.walk(src):
            for f in fs: t=os.path.join(ds,b,os.path.relpath(os.path.join(d,f),src)); os.makedirs(os.path.dirname(t),exist_ok=True); shutil.copy2(os.path.join(d,f),t)
def order(names):
    try: from ds_times import T
    except ImportError: T={}
    c={n:T.get(n,3) for n in names}; kids={}; far={}
    for n in names:
        for x in S[n][2]: kids.setdefault(x,[]).append(n)
    for top in names:
        stack=[top]
        while stack:
            n=stack[-1]; new=[k for k in kids.get(n,()) if k not in far and k not in stack]
            if n in far: stack.pop()
            elif new: stack.append(new[0])
            else: far[n]=c[n]+max([far.get(k,0) for k in kids.get(n,())],default=0); stack.pop()
    return c,far
def convert(game,out,say=lambda p,s:None,only=None,jobs=None,now=lambda i,k,n:None):
    game=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; work=out+'_work/'; os.makedirs(work+'_log',exist_ok=True); bundle(work+'NexusUE/Content/Ds/'); todo=dict((n,S[n]) for n in (only or S)); rep={}; lock=threading.Lock(); cv=threading.Condition(lock); busy=set(); cost,far=order(list(todo)); whole=sum(cost.values()) or 1
    def one():
        while 1:
            with cv:
                while 1:
                    if not todo: return
                    for n in list(todo):
                        q=todo[n][2]
                        if any(x in rep and rep[x]['code'] for x in q): rep[n]=dict(code='needs',last='needs '+' '.join(x for x in q if x in rep and rep[x]['code']),seconds=0,shut=[]); del todo[n]; break
                    else:
                        n=next((n for n in sorted(todo,key=(lambda n:-far.get(n,0)) if not os.environ.get('DS_SHUFFLE') else (lambda n:hash((os.environ['DS_SHUFFLE'],n)))) if not(n in MANY and busy&MANY) and all(x in rep or (only and x not in only) for x in todo[n][2])),None)
                        if n and len(busy)>1 and left()[1]<2.5e9: cv.wait(3); continue
                        if n: del todo[n]; busy.add(n); now(len(rep)+len(busy),len(only or S),n); break
                        if not busy: return
                        cv.wait(); continue
                    cv.notify_all()
            try:
                r=run(n,game,work) if n not in os.environ.get('DS_FAIL','').split() else dict(code=1,last='made to fail for a test',seconds=0,shut=[])
                if r['code'] and n not in os.environ.get('DS_FAIL','').split():
                    try: shutil_.copyfile(work+'_log/%s.txt'%n,work+'_log/%s.first'%n)
                    except OSError: pass
                    time.sleep(4); print('STEP once more: %s (%s)'%(n,' '.join(str(r['last']).split())[:160]),flush=True); r=again(n,game,work,r)
                if r['code']==0 and hurt(work,n): shutil_.copyfile(work+'_log/%s.txt'%n,work+'_log/%s.first'%n); r=run(n,game,work); r['hurt']=hurt(work,n)
            except Exception as e: r=dict(code=repr(e),last=repr(e),seconds=0,shut=[])
            with cv: rep[n]=r; busy.discard(n); say(sum(cost.get(x,0) for x in rep)/whole,n); cv.notify_all()
    T=[threading.Thread(target=one) for _ in range(jobs or max(2,min(8,(os.cpu_count() or 4)//2)))]; [t.start() for t in T]; [t.join() for t in T]
    json.dump(rep,open(work+'_report.json','w'),indent=1)
    if not only and not os.environ.get('DS_KEEPWORK'): finish(out,work,rep)
    return rep
KEEP=('Data','snd2','snd','voice','film_snd','film_snd_vo','snd_ir','ui','veg')
CLEAN=('.dsr','.dsp','.ops','.dsj','.dsl','.dsb','.bin','.txt')
def resume(game,out,say=lambda p,s:None,now=lambda i,k,n:None):
    out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; work=out+'_work/'; old=json.load(open(out+'data_report.json',encoding='utf8')); bad=[n for n in S if n not in old or old[n]['code']]
    for k in KEEP:
        a,b=out+k,work+'NexusUE/Content/Ds/'+k
        if os.path.isdir(a):
            for d,_,fs in os.walk(b):
                if fs: raise OSError('finished files on both sides: '+d)
            shutil_.rmtree(b,ignore_errors=True); os.makedirs(os.path.dirname(b),exist_ok=True); os.replace(a,b)
    c=os.path.dirname(out.rstrip('/'))+'/Clean/'; os.makedirs(work+'NexusUE/Content/Clean',exist_ok=True)
    for f in os.listdir(c) if os.path.isdir(c) else ():
        if f.endswith(CLEAN): os.replace(c+f,work+'NexusUE/Content/Clean/'+f)
    rep=convert(game,out,say,only=bad,now=now) if bad else {}; rep={**{n:dict(r,shut=[]) for n,r in old.items() if n in S and n not in rep},**rep}; finish(out,work,rep); return rep
PATCH={'fx_strip':('ds_strip','',''),'fx_arena':('ds_arena','',''),'fx_contact':('ds_contact','',''),'fx_bolt':('ds_bolt','',''),'fx_far':('ds_far','',''),'sndheel':('ds_sndmore','heel',''),'shots':('ds_shots','',''),'crows':('ds_crow','',''),'sndvoice':('ds_sndmore','creator',''),'headgear':('ds_code','headgear',''),'looks':('ds_code','looks',''),'notes':('ds_words','notes',''),'core':('events_build','core',''),'lang':('ds_lang','texts',''),'font_arabic':('ds_lang','font arabic',''),'font_russian':('ds_lang','font russian',''),'font_thai':('ds_lang','font thai',''),'font_korean':('ds_lang','font korean',''),'font_japanese':('ds_lang','font japanese',''),'font_chinese-traditional':('ds_lang','font chinese-traditional',''),'font_chinese-simplified':('ds_lang','font chinese-simplified',''),'voice_de':('ds_lang','voice de',''),'voice_es':('ds_lang','voice es',''),'voice_fr':('ds_lang','voice fr',''),'voice_it':('ds_lang','voice it',''),'voice_br':('ds_lang','voice br',''),'voice_jp':('ds_lang','voice jp',''),'voice_la':('ds_lang','voice la',''),'looknumbers':('ds_own','looknumbers',''),'words':('ds_words','words',''),'region':('ds_region','',''),'ails':('ds_ails','',''),'places':('ds_places','',''),'late':('ds_late','',''),'pairs':('ds_pairs','',''),'minds':('ds_minds','',''),'odd':('ds_odd','',''),'dmymore':('ds_dmy','',''),'folk':('ds_folk','',''),'blade':('ds_blade','',''),'blades':('blade_edges','',''),'glow':('ds_glow','',''),'hap':('ds_hap','',''),'fxblue':('ds_blue','',''),'gi_m02_00':('ds_own','giread m02_00',''),'gi_m02_01':('ds_own','giread m02_01',''),'gibox1':('ds_own','gibox Boletaria',''),'giBoletaria':('gi_bake3','Boletaria 1 m02_00 m02_01',''),'binBoletaria':('ds_own','gibin Boletaria',''),'w_s_m03_01':('ds_own','scenelv m03_01',''),'w_s_m04_02':('ds_own','scenelv m04_02',''),'w_vegold':('veg_old','Storms41 Latria33',''),'fxages':('ds_ages','',''),'fxstream':('ds_stream','',''),'fxdice':('ds_dice','',''),'sway':('ds_sway','',''),'objcol':('ds_objcol','',''),'fxwind':('ds_wind','',''),'strike':('ds_strike','',''),'bodies_tree':('ds_own','bodies0 prop__tree_sos_top',''),'t_worn':('ds_tab','worn',''),'t_faceride':('ds_tab','faceride',''),'lib_More':('conv_lib','More',''),'bodies_c5010':('ds_own','bodies0 c5010',''),'jit':('ds_jit','',''),'looknumbers':('ds_own','looknumbers',''),'dragonfire':('ds_fx','dragonfire',''),'dragonblaze':('ds_fx','blaze',''),'fxgrids':('ds_fx','grids','')}; MANY|={'dragonfire','dragonblaze','fxgrids','bodies_tree','fxwind','fxdice','fxstream','pairs','blade'}
def patch(game,out,names,say=lambda p,s:None,now=lambda i,k,n:None):
    import shutil
    game=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; work=out+'_patch/'; shutil.rmtree(work,ignore_errors=True); os.makedirs(work+'_log'); rep={}; S.update({n:(t,a,[]) for n,(t,a,_) in PATCH.items()}); os.environ['DS_PATCH']=out
    for i,n in enumerate(names):
        say(i/len(names),n); now(i+1,len(names),n); rep[n]=run(n,game,work)
        if rep[n]['code'] and 'Memory' in str(rep[n]['last']): time.sleep(8); print('STEP once more: %s'%n,flush=True); rep[n]=again(n,game,work,rep[n])
    del os.environ['DS_PATCH']
    if not any(r['code'] for r in rep.values()):
        for a,b in((work+'NexusUE/Content/Ds/',out),(work+'NexusUE/Content/Clean/',os.path.dirname(out.rstrip('/'))+'/Clean/')):
            for d,_,fs in os.walk(a):
                for f in fs:
                    if f.startswith('_'): continue
                    p=os.path.join(d,f).replace('\\','/'); q=b+p[len(a):]; os.makedirs(os.path.dirname(q),exist_ok=True); os.replace(p,q); rep.setdefault('files',[]).append(q)
        G=work+'out/gi/'
        for f in sorted(os.listdir(G)) if os.path.isdir(G) else ():
            if f.endswith('_gi2.json') and all(os.path.exists(G+f[:-9]+'_gi3_%s.dds'%k) for k in 'AD'):
                os.makedirs(out+'gi',exist_ok=True)
                for a,b in((f,'.json'),(f[:-9]+'_gi3_A.dds','_A.dds'),(f[:-9]+'_gi3_D.dds','_D.dds')): os.replace(G+a,out+'gi/'+f[:-9]+b); rep.setdefault('files',[]).append(out+'gi/'+f[:-9]+b)
        b=os.path.dirname(out.rstrip('/'))+'/'; q=[x[len(b):] for x in rep.get('files',())]
        if noted(out): note(out,rep,q)
        shutil.rmtree(work,ignore_errors=True)
    return rep
def stock(out):
    out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; R={}; c=os.path.dirname(out.rstrip('/'))+'/Clean/'
    def walk(d,rel):
        with os.scandir(d) as I:
            for e in I:
                if e.is_dir(): walk(e.path,rel+e.name+'/')
                elif not e.name.endswith('.part') and e.name!='made_by.txt': R[rel+e.name]=e.stat().st_size
    for k in(*KEEP,'gi'):
        if os.path.isdir(out+k): walk(out+k,'Ds/'+k+'/')
    if os.path.isdir(c):
        with os.scandir(c) as I:
            for e in I:
                if e.is_file() and e.name.endswith(CLEAN): R['Clean/'+e.name]=e.stat().st_size
    return R
def noted(out):
    try: return json.load(open(out+'made_files.json',encoding='utf8'))
    except Exception: return None
def note(out,rep,new=None):
    J=noted(out) or dict(size={},by={}); H=stock(out); by=J['by']
    for n,r in rep.items():
        if not isinstance(r,dict) or not r.get('made'): continue
        q=set()
        for x in r['made']:
            x=x.replace('\\','/')
            if x.startswith('NexusUE/Content/'): q.add(x[16:])
            elif x.startswith('out/gi/'):
                f=x[7:]; [q.add('Ds/gi/'+f.replace(a,b)) for a,b in(('_gi2.json','.json'),('_gi3_A.dds','_A.dds'),('_gi3_D.dds','_D.dds')) if f.endswith(a)]
        q=sorted(x for x in q if x in H); by[n]=sorted(set(by.get(n,()))|set(q)) if new else q
    if new is None: J['size']=H
    else: J['size'].update({x:H[x] for x in new if x in H})
    f=out+'made_files.json'; open(f+'.part','w',encoding='utf8').write(json.dumps(J)); os.replace(f+'.part',f)
def key(x):
    import hashlib
    return hashlib.blake2b(x.lower().encode('utf8'),digest_size=6).digest()
def makers():
    import base64
    try: J=json.load(open(os.path.join(os.environ.get('DS_TOOLS',HERE+'/')+'clean' if os.environ.get('DS_TOOLS') and os.path.exists(os.path.join(os.environ['DS_TOOLS'],'clean','makers.json')) else HERE,'makers.json'),encoding='utf8'))
    except Exception: return {}
    b=base64.b64decode(J['k']); s=[x.split() for x in J['sets']]; return {b[i:i+6]:s[int.from_bytes(b[i+6:i+8],'little')] for i in range(0,len(b),8)}
def lost(out):
    J=noted(out)
    if not J or not J.get('size'): return []
    H=stock(out); L={x for x,n in J['size'].items() if H.get(x)!=n}; C={x.split('.')[0] for x in L if x.startswith('Clean/')}
    return sorted(L|{x for x in J['size'] if x.startswith('Clean/') and x.split('.')[0] in C and x.endswith(('.dsr','.dsp'))})
def whole(names):
    Q=set(); T=[n for n in names if n in S]
    while T:
        n=T.pop()
        if n in Q: continue
        Q.add(n); T+=[x for x in S[n][2] if x in S]
    return [n for n in S if n in Q]
def mend(game,out,say=lambda p,s:None,now=lambda i,k,n:None,full=False):
    out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; L=lost(out); J=noted(out) or dict(size={},by={}); M=makers(); H=stock(out); here={key(x) for x in H}; never=set(J.get('never',())); far=[k for k in M if k not in here and k.hex() not in never and k not in {key(x) for x in L}] if full else []
    if not L and not far:
        if full and not J['size']: note(out,{})
        return [],[],{}
    by={}; [by.setdefault(x,set()).add(n) for n,q in J['by'].items() for x in q]; W=set()
    for x in L:
        w=by.get(x) or set(M.get(key(x),()))
        if not w: d,e=x.rsplit('/',1)[0],os.path.splitext(x)[1]; w={n for y,q in by.items() if y.rsplit('/',1)[0]==d and os.path.splitext(y)[1]==e and y.split('/')[-1][:3]==x.split('/')[-1][:3] for n in q}
        W|=w
    for k in far: W|=set(M[k])
    W=whole(W-{'selfcheck'}); m=out+'_mend/'; shutil_.rmtree(m,ignore_errors=True); os.makedirs(m); rep=convert(game,m,say,only=W,now=now) if W else {}; a=m+'_work/NexusUE/Content/'; g=m+'_work/out/gi/'; b=os.path.dirname(out.rstrip('/'))+'/'; back=[]
    for x in L:
        s=a+x
        if not os.path.exists(s) and x.startswith('Ds/gi/'): f=x[6:]; s=g+(f[:-5]+'_gi2.json' if f.endswith('.json') else f[:-6]+'_gi3'+f[-6:])
        if os.path.exists(s): os.makedirs(os.path.dirname(b+x),exist_ok=True); os.replace(s,b+x+'.part'); os.replace(b+x+'.part',b+x); back.append(x)
    if far:
        want=set(far); new=[('Ds/'+k+p[len(a+'Ds/'+k):].replace('\\','/'),p) for k in KEEP for d,_,fs in os.walk(a+'Ds/'+k) for f in fs for p in[os.path.join(d,f)]]+[('Clean/'+f,a+'Clean/'+f) for f in(os.listdir(a+'Clean') if os.path.isdir(a+'Clean') else ())]
        new+=[('Ds/gi/'+f.replace(u,v),g+f) for f in(os.listdir(g) if os.path.isdir(g) else ()) for u,v in(('_gi2.json','.json'),('_gi3_A.dds','_A.dds'),('_gi3_D.dds','_D.dds')) if f.endswith(u)]
        for x,s in new:
            if key(x) in want and os.path.exists(s) and not os.path.exists(b+x): os.makedirs(os.path.dirname(b+x),exist_ok=True); os.replace(s,b+x+'.part'); os.replace(b+x+'.part',b+x); back.append(x)
        got={key(x) for x in back}; J['never']=sorted(never|({k.hex() for k in far if k not in got} if not any(r['code'] for r in rep.values()) else set()))
    H=stock(out); J['size']=J['size'] or dict(H); J['size'].update({x:H[x] for x in back}); f=out+'made_files.json'; open(f+'.part','w',encoding='utf8').write(json.dumps(J)); os.replace(f+'.part',f); shutil_.rmtree(m,ignore_errors=True)
    return back,[x for x in L if x not in set(back)],rep
def finish(out,work,rep):
    import shutil
    for k in KEEP:
        a,b=work+'NexusUE/Content/Ds/'+k,out+k
        if os.path.isdir(a):
            shutil.rmtree(b,ignore_errors=True)
            for d,_,fs in os.walk(a):
                for f in fs:
                    if '.before_' in f or f.endswith('.uasset'): os.remove(os.path.join(d,f))
            os.replace(a,b)
    os.makedirs(out+'gi',exist_ok=True); G=work+'out/gi/'
    for f in sorted(os.listdir(G)) if os.path.isdir(G) else ():
        if f.endswith('_gi2.json') and all(os.path.exists(G+f[:-9]+'_gi3_%s.dds'%k) for k in 'AD'):
            for a,b in((f,'.json'),(f[:-9]+'_gi3_A.dds','_A.dds'),(f[:-9]+'_gi3_D.dds','_D.dds')): os.replace(G+a,out+'gi/'+f[:-9]+b)
    a,b=work+'NexusUE/Content/Clean',os.path.dirname(out.rstrip('/'))+'/Clean'
    if os.path.isdir(a):
        os.makedirs(b,exist_ok=True); new={f for f in os.listdir(a) if f.endswith(CLEAN)}
        for f in os.listdir(b):
            if f.endswith(CLEAN+('.list','.index','.part')) and f not in new: os.remove(b+'/'+f)
        for f in new: os.replace(a+'/'+f,b+'/'+f)
    if os.path.isdir(os.path.join(HERE,'native')): open(os.path.join(HERE,'data_files.json'),'w',newline='\n').write(json.dumps(sorted({x for r in rep.values() for x in r.get('own',[])}),indent=0))
    open(out+'data_report.json','w').write(json.dumps({n:dict(seconds=r['seconds'],code=r['code'],last=r['last'],cpu=r.get('cpu',0),gb=r.get('gb',0),np=r.get('np',1)) for n,r in rep.items()},indent=1))
    note(out,rep); f=work+'_log/_leaks.txt'
    if os.path.exists(f): L=sorted(set(open(f,encoding='utf8').read().split('\n'))-{''}); print('P 0.9700 TOOLS REACHED OUTSIDE %d TIMES: %s'%(len(L),' ; '.join(L[:6])),flush=True)
    if os.environ.get('DS_KEEPLOG'): shutil.copytree(work+'_log',os.environ['DS_KEEPLOG'],dirs_exist_ok=True)
    if not any(r['code'] for r in rep.values()): shutil.rmtree(work,ignore_errors=True)
if __name__=='__main__':
    t0=time.time(); rep=convert(sys.argv[1],sys.argv[2],only=sys.argv[3:] or None)
    for n,r in rep.items(): print('%-16s %6.1f s %s %s%s'%(n,r['seconds'],'ok ' if not r['code'] else 'BAD',r['last'],'  SHUT: '+' '.join(x.replace('E:/DemonsSouls/source/nexus_ue/','') for x in r['shut'][:8]) if r['shut'] else '')[:600])
    print('whole %.0f s'%(time.time()-t0))
