from fx2_gen import *
import os,pickle,fx2_eff as EF
CH='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'; PT='E:/DemonsSouls/data/other/scripts/cp11/parts/_cmn/'; WL='E:/DemonsSouls/data/other/scripts/worlds/'
OB='E:/DemonsSouls/data/other/scripts/cp11/'
B={p.replace('\\','/').split('/')[-1][:-5]:p.replace('\\','/') for d in('particles','characters') for r,_,fs in os.walk('E:/DemonsSouls/data/other/'+d) for p in [os.path.join(r,f) for f in fs] if p.endswith('.cgpr')}
HM=['physmat_master_']
def pid(i): return EF.E[i].split('/')[-1][:-5]
def st(f,g):
    return [p for p in B if re.match(r'(metal|wood|body|none)_(slash|stab|blunt)_(sm|lg)_(%s)_1'%g,p)]
I={
'1_messages_and_loot':{
 'floor_message':dict(p=[pid(93)]),'bloodstain_own':dict(p=[pid(92)]),'bloodstain_of_others':dict(p=[pid(102)]),
 **{'body_glow_%d'%k:dict(p=['loot_level_%d'%k]) for k in range(11)},
 **{k:dict(p=[v]) for k,v in dict(drop_ring='loot_ring_099040',drop_armor='loot_armor_099041',drop_weapon_shield='loot_sword_shield_099042',drop_stone='loot_crystal_cluster_099043',drop_consumable='loot_overburden_consumption_099044',drop_demon_soul='loot_white_fire_099045',drop_from_npc='loot_level_5_npc_99046',key_glint='loot_keys_099110',gift_sparkle='sparkly_loot_drop_93010',archstone_sword_glow='sword_demon_soul_ball').items()},
 'soul_collection':dict(p=[pid(189),pid(187),'soul_damage'])},
'2_fire_and_explosions':{
 'exploding_barrel':dict(p=[pid(96108)]),'barrel_debris_dust':dict(p=[pid(80)]),'firebomb_in_hand':dict(p=[pid(22714)]),'firebomb_flying':dict(p=[pid(601)]),'firebomb_landing':dict(p=[pid(22634),'fire_molotov_weapon_wood_022634']),
 'fire_arrow_flying':dict(p=[pid(304)]),'fire_arrow_landing':dict(p=[pid(334),'fire_arrow_sm_weapon_104000000','fire_arrow_sm_weapon_104000001','fire_arrow_sm_weapon_wood_104000004','fire_arrow_sm_weapon_water_104000021']),
 'fire_arrow_on_bow':dict(c=[(CH+'c0000_main_localplayer.cgpr','create_fire_arrow_drawn|fx_fire_arrow_draw')]),
 'player_on_fire':dict(c=[(CH+'c0000_main_localplayer.cgpr','^FireGenerator'),(PT+'am_f_7000_chainmail.cgpr','combustion')]),
 'enemy_on_fire':dict(c=[(CH+'c2000_dregling_v01.cgpr','^FireGenerator')]),'phalanx_on_fire':dict(c=[(CH+'c5001_phalanx.cgpr','^FireGenerator')]),
 'phalanx_slime':dict(c=[(CH+'c5001_phalanx.cgpr','^Ground_Slime'),(CH+'c5000_phalanxhoplite.cgpr','hoplite_ground_slime')],e=['phalanx_glow']),
 'weapon_turpentine':dict(p=['turpentine_size%d'%k for k in range(1,6)]+['item_turpintine_f022616'])},
'3_magic_arrows_items':{
 'soul_arrow_cast':dict(p=['soul_ray_arm_electricity_light_01','soul_ray_cast_light_01','soul_ray_cast_light_02','soul_ray_wind_generator_radial_01'],e=['soul_arrow_electricity_hand_01','soul_arrow_electricity_arm_04','soul_arrow_hand_burst_01','soul_arrow_hand_burst_glow_01']),
 'soul_arrow_flying':dict(p=[pid(20505)]),'soul_arrow_landing':dict(p=[pid(20506)]),
 'arrow_normal_flying':dict(p=[pid(300)]),'arrow_heavy_flying':dict(p=[pid(310)]),'arrow_enemy_flying':dict(p=[pid(30)]),'arrow_normal_landing':dict(p=[pid(330)]),'arrow_heavy_landing':dict(p=[pid(340)]),
 'heal_grass':dict(p=[pid(i) for i in(22601,22602,22603,22604,22605) if EF.E[i].endswith('.cgpr')],e=[pid(i) for i in(22601,22602,22603,22604,22605,22608,22624) if EF.E[i].endswith('.cprt')]),
 'use_soul_item':dict(p=['item_use_soul_hand_f000226','item_use_soul_hand_disolve_f000226','item_use_soul_head_f000226','item_use_soul_consume_f0022628']),
 'hoplite_dart_flying':dict(p=[pid(15005)]),'hoplite_dart_landing':dict(e=[pid(15006)])},
'4_blows_and_steps':{
 'weapon_swing_trail':dict(e=['sword_swing','sword_swing_huge']),
 **{'hit_on_'+g:dict(p=st(0,g)) for g in('stone_outdoor','stone_indoor','metal','wood','earth','water_ankle','plate','chain','cloth')},
 'blood_spray':dict(p=['blood_enemy_slashing','blood_enemy_piercing','blood_enemy_blowing','blood_weapon_slashing','blood_weapon_piercing','blood_weapon_blowing','blood_m_hoplite_hit','blood_m_hoplite_generic_weapon']),
 'blood_decals':dict(p=[p for p in B if '/asset_library/blood/' in B[p] and not re.search('flamelurker|adjudicator|_loop|phantom',B[p])]),
 'backstab_riposte_blood':dict(e=['blood_stab_burst_med_01','blood_stab_burst_xl_01','blood_chop_burst_lg_01','blood_chop_burst_xl_01','blood_impact_burst_sm_01','blood_impact_burst_lg_01','blood_impact_burst_xl_01','blood_blade_drip_01','blood_mouth_burst_lg_01','condition_abnormality_bleeding_bodyform_10001']),
 'body_fall_dust':dict(e=['body_dust_burst_med_01','body_dust_burst_lg_01','body_dust_burst_xl_01','foot_dust_burst_med_01','knee_dust_burst_med_01']),
 'water_wading':dict(e=['foot_water_churn','water_footstep_ripple']),
 'parry_flash':dict(c=[(CH+'c0000_main_localplayer.cgpr','parry')]),
 'steps_player':dict(e=['footstep_%s_dry_%s'%(a,h) for a in('stone_outdoor','stone_indoor','water_ankle_deep','water_puddle','wood','mud','earth','swamp') for h in('soft','hard')]),
 'footprints':dict(p=['fp_default_0000_main','fp_hardsurface_0000_main','fp_hardsurface_0000_main_blood'])},
'5_deaths_and_warps':{
 'black_phantom_enemy_dissolve':dict(c=[(CH+'c2000_dregling_v01.cgpr','blackphantom_dregling_death'),(CH+'c2020_boletariaknight_blueeyes.cgpr','blackphantom_boletariaknight_death')]),
 'player_death':dict(c=[(PT+'am_f_7000_chainmail.cgpr','DeathFX|DeathGenerator')],e=['player_death_whole_body_distortion_luminescence_000151']),
 'npc_death':dict(c=[(CH+'c2000_dregling_merchant.cgpr','non_c0000_humanoid_death')]),
 'phalanx_death':dict(c=[(CH+'c5001_phalanx.cgpr','^phalanx_death_generator')]),'vanguard_death':dict(c=[(CH+'c1030_vanguard_tutorial.cgpr','^vanguard_tutorial_death_generator')]),
 'vanguard_attacks':dict(p=['vanguard_axe_impact_f11031','vanguard_butt_aoe_f11034'],e=['c1030_vanguard_axe_spark_trail_01','c1030_vanguard_axe_impact_01','c1030_vanguard_axe_retract_01','vanguard_eye_glow']),
 'boss_soul_flight':dict(c=[(WL+'m02_00_00_00/m02_00_sec11_phalanx/_cmn/m02_00_sec11_phalanx.cgpr','^boss_soul_to_archstone_generator'),(WL+'m08_01_00_00/m08_01_sec04_vanguard/_cmn/m08_01_sec04_vanguard.cgpr','vanguard_death_vfx')]),
 'player_warp':dict(c=[(PT+'am_f_7000_chainmail.cgpr','^SpawnGenerator|Teleport'),(CH+'c0000_main_localplayer.cgpr',r'player_warp_in\.cprt|player_warp_in_vfx')],e=['archstone_player_warp_out']),
 'archstone':dict(c=[('E:/DemonsSouls/data/other/scripts/cp11/objects/_cmn/o0300_archstone.cgpr','^ROOT')])}}
def ents(path,rx):
    D,ch,sub=tree(path); R=[]
    if rx=='^ROOT': return D,[0]
    for x in D:
        js=x[1]+json.dumps(x[6])
        if x[0] and len(sub(x[0]))<80 and (re.search(rx,x[1]) or re.search(rx,js)) and not any(x[0] in r for r in R): R.append(sub(x[0]))
    return D,[j for r in R for j in r]
def effs(D,ix): return {a for i in ix for a in re.findall(r'\$/[^"]+\.cprt',json.dumps(D[i][6]))}
if __name__=='__main__':
    import glob
    F={}; al={os.path.basename(p)[:-5]:p.replace('\\','/').split('/effects/particles/')[1][:-5] for p in glob.glob('E:/DemonsSouls/data/effects/particles/**/*.cprt',recursive=True)}
    for g,it in I.items():
        for k,d in it.items():
            S=set(); n=0
            for p in d.get('p',[]):
                if p not in B: print('no prefab',p); continue
                D=dump(B[p]); S|=effs(D,range(len(D)))
            for p,rx in d.get('c',[]):
                if not os.path.exists(p): print('no file',p); continue
                D,ix=ents(p,rx); S|=effs(D,ix); n+=len(ix)
                if not ix: print('nothing in',p.split('/')[-1],rx)
            E=sorted({a.split('/')[-1][:-5] for a in S}|set(d.get('e',[]))); d['E']=E
            for e in E:
                if e in al: F[e]=al[e]
                else: print('no effect',e,'for',k)
            print(g[0],k,len(d.get('p',[])),n,E if len(E)<9 else len(E))
    open('fx2_game_f.txt','w').write('\n'.join(F.values())); print(len(F))
