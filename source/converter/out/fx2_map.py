import sys,re,os,glob,shutil; sys.path.insert(0,'E:/DemonsSouls/source/tools'); import allshaders as Q
D='E:/DemonsSouls/data/shaders/particles/!cookedparticleshaders/version01/_ps5/'; O='E:/DemonsSouls/source/nexus_ue/out/fx2_hlsl/'; os.makedirs(O,exist_ok=True)
P='E:/DemonsSouls/data/effects/particles/'
F=['gameplay/_cmn/soul_collection','gameplay/_cmn/soul_collection_bonus','magic/soul_sucker/_cmn/soul_collection_soulsucker','ui/loading_screens/_cmn/loading_fog']+['environment/water/_cmn/'+x for x in('water_dripping_with_splash01','water_ambient_macro_ripple','m08_water_ambient_macro_ripple')]+['environment/fire/_cmn/'+x for x in('fire_torch_med01','m06_fire_torch','candle_flame01','fire_t1_brazier_controls_01')]+['environment/dust/_cmn/dustmotes_lightshafts_with_controls','environment/dust/_cmn/generic_dustmote_emitter']+['environment/fog/_cmn/'+x for x in('groundfog_controls_noisy01','groundfog_controls_noisy03','m08_waterfog')]+['global/archstone/_cmn/archstone_reveal','global/archstone/_cmn/archsword_reveal']
BASE=list(F)
GROUPS={}
def more():
    import json
    skip=re.compile('breakable_burn|generic_dust_wood|player_condition|/destruct|tailhit|carcass_husk|dragon_impact|destroyable|wind_visualizer')
    S=sorted({x['fx'] for n in('tut','bol') for x in json.load(open('E:/DemonsSouls/source/nexus_ue/export_%s/others.json'%n))['fx']})
    have={x.split('/')[-1] for x in F}
    for x in S:
        if skip.search(x): continue
        y=x.replace('$/particles/','').replace('/****/','/_cmn/')[:-5]
        g=1 if 'fog' in y else 2 if 'dustmote' in y else 4 if re.search('smoke|embers_area|vistaglow',y) else 3 if re.search('fire|torch|candle|brazier|flowerpot|burning|execution_platform',y) else 5 if 'water' in y else 6 if re.search('ivy|fly|gnat|crow',y) else 7
        GROUPS.setdefault(g,[]).append(y.split('/')[-1])
        if y.split('/')[-1] not in have: F.append(y)
more(); GROUPS[8]=['archstone_reveal','archsword_reveal']
GROUPS[9]=['fd_m08_01_first_door','fd_m08_01_vanguard_entry','fd_m02_00_barracks_entry','fd_m02_00_phalanx_entry','fd_m02_00_phalanx_exit','fd_m02_00_sec06_interior','fd_m02_00_sec07_balls','fd_m02_01_bridge_second_tower','fd_m02_01_tower_knight_entry','fd_m02_01_tower_knight_exit','fd_m02_01_tower_knight_exit_multiplayer','fogdoor_boletaria_tower_knight_exit_seal_break']
F+=[('fogdoors/_cmn/' if x[:3]=='fd_' else 'levels/m02/_cmn/')+x for x in GROUPS[9]]
if os.path.exists(P0:='E:/DemonsSouls/source/nexus_ue/out/fx2_game_f.txt'):
    GROUPS[10]=[]; have={x.split('/')[-1] for x in F}
    for x in open(P0).read().split():
        GROUPS[10].append(x.split('/')[-1])
        if x.split('/')[-1] not in have: F.append(x)
if __name__=='__main__':
    want={}; miss=[]
    for f in F:
        b=open(P+f+'.cprt','rb').read()
        for m in re.finditer(rb'/([0-9a-f]{32})\.csdr',b):
            h=m[1].decode(); p=D+h+'.csdr'
            if os.path.exists(p):
                for i,(c,code,hdr) in enumerate(Q.parse_csdr(open(p,'rb').read())): want.setdefault(code,set()).add((h,i))
            else: miss.append((f,h))
    sz={len(c) for c in want}; got=set()
    for e in os.scandir('E:/DemonsSouls/cache/shaders'):
        if e.name.endswith('.bin') and e.stat().st_size in sz:
            c=open(e.path,'rb').read()
            for h,i in want.get(c,[]):
                s='E:/DemonsSouls/cache/hlsl/'+e.name[:-4]+'.hlsl'
                if os.path.exists(s): shutil.copy(s,O+h[:8]+'_%d.hlsl'%i); got.add((h,i))
    al={x for v in want.values() for x in v}; print(len(al),len(got),'missing',sorted((h[:8],i) for h,i in al-got),'nofile',miss)
