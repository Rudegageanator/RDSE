import os,sys,json
B=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')+'/'; os.chdir(B+'out'); sys.path.insert(0,B+'out')
import fx2_map as MP
R_='miracles/recovery/_cmn/'; T_={'tint_blue':[1.0],'tint_yellow':[0.0]}; S_={'spawn_rate':[2.0]}
V={'relief_dome_glow_01':(R_+'recovery_dome_glow_01',T_),'relief_flare_bar_01':(R_+'recovery_flare_bar_01',T_),'fireball_arm_fire_01_full':('magic/fireball/_cmn/fireball_arm_fire_01',S_),'firestorm_arm_fire_01_full':('magic/firestorm/_cmn/firestorm_arm_fire_01',S_),
   'anti_magic_post_debris':('miracles/anti_magic/_cmn/anti_magic_post_debris _01',{}),'banish_post_debris':('miracles/banish/_cmn/banish_post_debris _01',{}),'resurrection_post_debris':('miracles/resurrection/_cmn/resurrection_post_debris _01',{}),'second_chance_floor_smoke_01':('miracles/second_chance/_cmn/second_chance_floor_smoke_01',{})}
only=sys.argv[1:]
for f,_ in V.values():
    if f not in MP.F: MP.F.append(f)
S=open('fx2_game.py',encoding='utf8').read().split("if __name__=='__main__':")[0].replace('if k in tb and not any(tb[k][2])}','if k in tb}'); g={'__name__':'tint','__file__':B+'out/fx2_game.py'}; exec(compile(S,'fx2_game','exec'),g)
J=json.load(open(B+'export_fx2/magic_tint.json')) if only else {}
for n,(p,t) in V.items():
    if only and n not in only: continue
    W={}; f=p.split('/')[-1]; g['TESTV']=t
    for e in g['emitters'](f): o=g['job']((f,e['i'],False))[2]; W[o.pop('index')]=o; print(n,e['name'],o.get('samples'),o.get('sim_error'),o.get('rate_per_s'),o.get('burst'),o.get('texture'),o.get('pass_'),o.get('faces_camera'),o.get('model'),o.get('extra_textures'),flush=True)
    J[n]=dict(file=p,of=f,parameters={k:v[0] for k,v in t.items()},emitters=g['named'](f,W))
json.dump(J,open(B+'export_fx2/magic_tint.json','w'),indent=1)
