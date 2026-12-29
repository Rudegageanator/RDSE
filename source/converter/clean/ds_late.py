import sys,os,glob,math,struct
NAME='leechmonger_abnormality_leeches_199'
SFX='E:/DemonsSouls/data/other/'
LIT=[('late_14012',('reaper_projectile_14012_02',),'reaper_projectile_14012_01'),('late_15060',('fools_idol_projectile_01_15060','fools_idol_projectile_02_15060'),'fools_idol_projectile_15060_01'),('late_15062',('false_fools_idol_projectile_01_15062','false_fools_idol_projectile_02_15062'),'fools_idol_projectile_15062_01'),
 ('late_15090',('leechball_projectile_leech_ball_15090_01','leechball_projectile_leech_trail_15090_01'),''),('late_99927',('creature_fx_cracked_stone_eye_projectile_0099927','creature_fx_cracked_stone_eye_trail_0099927'),''),('late_306',('arrow_fx_special_arrow_projectile_000307','arrow_trail_fx_blue'),''),('late_307',('arrow_fx_special_arrow_projectile_000307','arrow_trail_fx_white'),''),
 ('93002_exploding_wisps_explosion_02',('93002_exploding_wisps_explosion_02',),'93002_exploding_wisps_explosion_01'),('96003_exploding_wisps_explosion_02',('96003_exploding_wisps_explosion_02',),'96003_exploding_wisps_explosion_01'),('destroyable_barrel_explosion_f096108',('destroyable_barrel_explosion_f096108',),'destroyable_exploding_barrel_f096108'),
 ('c3131_bugbear_death_explosion_v03',('c3131_bugbear_death_explosion_v03',),'c3131_bugbear_explosion_01'),('c4050_hit_lava_fire_103020027',('c4050_hit_lava_fire_103020027',),'c4050_blow_lava_103020027'),('94103_fools_idol_healer_magic_hands',('94103_fools_idol_healer_magic_hands',),'94103_fools_idol_healer_hand_magic'),('fools_idol_trap_rune_01',('fools_idol_trap_rune_01',),'fools_idol_trap_703_01'),
 ('maiden_astraea_demon_soul_ball_016040',('maiden_astraea_demon_soul_ball_016040',),'c6040_maiden_astraea_demon_soul_ball_016040'),('large_sword_of_moonlight_aura',('large_sword_of_moonlight_aura',),'wp_a_0258_largeswordofmoonlight:sword_light')]
AIL=[('magic_poison_cloud_status_021718','Body_Poison_Cloud_Generator'),('magic_death_cloud_status_022425','Body_Death_Cloud_Generator'),('player_condition_acid_cloud_21819_skinned_player','Body_Acid_Cloud_Generator')]
def curve(v):
    v=v if isinstance(v,str) and v.startswith('hex:') else ''; b=bytes.fromhex(v[4:]); n=b[3] if len(b)>7 else 0
    return [struct.unpack_from('<2f',b,7+24*i) for i in range(n)] if n and len(b)>=7+24*n else []
def val(e):
    if isinstance(e,(int,float)): return e,[],0
    if not isinstance(e,dict): return None,[],0
    t=e.get('_t')
    if t=='#1f865589': return e['Value'],[],0
    if t=='#92a21dc1': return 1,curve(e.get('#a6d90da4')),0
    if t=='#0caa5178': return e.get('Offset',1),[],1
    if t in('#4b3181f7','#2e49d23c'): return 1,[],0
    if t=='#664b926a' and e.get('Operator')=='#fa0f333e':
        x,y=val(e.get('A')),val(e.get('B')); return None if None in(x[0],y[0]) else x[0]*y[0],x[1] or y[1],x[2] or y[2]
    return None,[],0
def colour(e):
    if isinstance(e,dict):
        if e.get('_t')=='#6cf465d4': return e['Value'][:3]
        for k in('Start','#e169559a','Input','A'):
            c=colour(e.get(k))
            if c: return c
    return None
def lamp(l,o,ke=None):
    ev=l.get('#fda8fc66') or {}; b,k,w=val(ev.get('BrightnessEvaluator')); f=ev.get('#897341ee'); k=k or (curve(f.get('#a6d90da4')) if isinstance(f,dict) else []); b=b or l.get('Brightness')
    if not b: return None
    c=colour(ev.get('ColorEvaluator')) or ((l.get('#fd4b7b3d') or {}).get('Color') or [1,1,1])[:3]; r=val(l.get('RadiusEval'))[0] or val(ev.get('RadiusEval'))[0] or l.get('Radius') or 3; ex=l.get('EVAdjustment') or {}; ref=ex.get('ReferenceEV'); k=ke or k
    return 'L %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %d %d '%(100*o[0],100*o[2],100*o[1],b/(4*math.pi),*c,100*min(r,40),int(w)+(2+(4 if ref==5 else 8 if ref is None else 0) if ex.get('Enable') else 0),len(k))+' '.join('%.4g %.4g'%q for q in k)
def lamps(name,under=''):
    import lt_dump as X; X.CUT=6000; name,_,node=name.partition(':'); f=glob.glob(SFX+'**/'+name+'.cgpr',recursive=True); out=[]
    if not f: return out
    T=X.B.tree(f[0].replace('\\','/')); N=getattr(T,'nodes',T)
    for x in N:
        q=x; up=[]
        while q is not None: up.append(q.n); p=getattr(q,'p',None); q=N[p] if isinstance(p,int) and p>0 else None
        if node and x.n!=node or under and under not in up: continue
        for c in x.c:
            if X.comp(c)[1]!='Point': continue
            o=list(X.B.xform(x)[0][9:12])
            for z in x.c:
                k=X.comp(z)
                if k[1]=='FollowObject' and isinstance(k[2].get('#0faed9f7'),dict) and k[2]['#0faed9f7'].get('Vector'): o=k[2]['#0faed9f7']['Vector']
            out.append((X.comp(c)[2],o))
    return out
def links():
    L=[]; low=lambda b:max(b,0)
    for k,fx,p in LIT:
        q=[lamp(*x) for x in lamps(p)] if p else []; q=[x for x in q if x]
        if len(fx)==1 and k==fx[0] and not q: print('no light for',k); continue
        L+=['K '+k]+['F g:%s 0 0 0'%x for x in fx]+q[:3]
    for k,g in AIL:
        q=[lamp(*x) for x in lamps('c0000_main_localplayer',g)][:1]
        if q and q[0]: L+=['K '+k,'F g:%s 0 0 0'%k]+q
    L+=['K gods_wrath_blast','F g:gods_wrath_blast 0 0 0']+[lamp(l,o,[(0,0),(.08,1),(.7,1),(1.5,0)]) for l,o in lamps('c0000_main_localplayer:gods_wrath_point')][:1]
    import caws_events as C
    n=0
    for (clip,st),E in sorted(C.events('c0000_main')[2].items(),key=str):
        if clip[:1]!='a' or not clip[4:8].isdigit() or len(clip)!=8: continue
        for e in E:
            if any(a=='id:250' for a,b in e[2]): L.append('Jt knight %d %g %g'%(int(clip[1:3])*10000+int(clip[4:8]),e[0],e[3].get('2d49c7d4',.15))); n+=1
    m=0
    for (clip,st),E in sorted(C.events('c6020_oldhero')[2].items(),key=str):
        if clip[:4]!='a00_' or not clip[4:8].isdigit(): continue
        for e in E:
            if 'old_hero_weapon_attack_vfx_start' in str(e[3].get('msg')): L.append('say c6020 %d %g %g old_hero_weapon_attack_vfx_start old_hero_weapon_attack_vfx_end'%(int(clip[4:8]),e[0],e[3].get('2d49c7d4',.5))); m+=1
    L+=['wear c5020+ late5020','gen late5020 always DeathBegin sword 0 0 0 0 0 0 1 0 penetrator_sword','wear c6020+ late6020']+['gen late6020 old_hero_weapon_attack_vfx_start old_hero_weapon_attack_vfx_end %s 0 0 0 0 0 0 1 0 %s'%x for x in(('r_weapon02','old_hero_weapon_swing'),('r_weapon01','old_hero_weapon_swing2'))]
    print('weapon trails of the player',n,'swings of the old hero',m,'kits',sum(l[:2]=='K ' for l in L),'lights',sum(l[:2]=='L ' for l in L)); assert n>150 and m>5; return L
def main():
    import ds_fx as F
    L=['C g:'+NAME]; g=lambda v:'%.4g'%v
    for k in range(4):
        s=dict(mean=.0704,min=.00969,max=.132); l=dict(min=2.114,max=2.989); rate=13.7/3; m=s['mean']; K=[(0,.2,0),(.05,.8,0),(.1,1,0),(.2,1,0),(.3,1,-.1),(.4,1,-.2),(.5,1,-.3),(.6,1,-.5),(.7,1,-2),(.8,1,-9),(.9,.8,-24),(1,.05,-46)]
        L.append('E @c5090_leech_particle_low_0%d 1 1 1 0 1 %d %s %s '%(k+1,max(12,int(rate*l['max']+2)),g(l['min']),g(l['max']))+'0 0 0 0 0 0 0 0 0 0 0 0 %s %s 0 0 0 360 -20 20 0 1 0 40 50 2 -1 0 1 %d '%(g(max(.3,s['min']/m)),g(s['max']/m),len(K))+' '.join('%g 1 1 1 %s %s %s 0 0 %g'%(t,g(m*a),g(m*a),g(m*a),z) for t,a,z in K))
        L.append('G %s 0 0 1 0 0 -1 0 0'%g(rate)); L.append('Y 1')
    for q in('out','tools'):
        q=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..',q)
        if q not in sys.path: sys.path.append(q)
    L+=links(); os.makedirs(F.D,exist_ok=True); open(F.D+'fxg_late.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); n=sum(l[:2]=='E ' for l in L); print('leeches on the body:',n,'layers'); assert n==4
if __name__=='__main__':
    H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H,os.path.join(H,'..','tools')]; import ds_late; ds_late.main()
