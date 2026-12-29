import sys,json
D='E:/DemonsSouls/source/nexus_ue/export_bol/data/'
L=lambda n:json.load(open(D+n+'.json',encoding='utf-8')); I=lambda n:{r['id']:r for r in L(n)}
F=dict(hp='maxHpRate',atk_phys='physicsAttackPowerRate',atk_mag='magicAttackPowerRate',atk_fire='fireAttackPowerRate',def_phys='physicsDiffenceRate',def_mag='magicDiffenceRate',def_fire='fireDiffenceRate',stamina_atk='staminaAttackRate',souls='haveSoulRate',
  mp='maxMpRate',stam_max='maxStaminaRate',atkrate_phys='physicsAttackRate',atkrate_mag='magicAttackRate',atkrate_fire='fireAttackRate',
  regist_poison='registPoizonChangeRate',regist_plague='registIllnessChangeRate',regist_blood='registBloodChangeRate')
def main(p):
    npc,SP=I('NpcParam'),I('SpEffectParam'); G=json.load(open(p,encoding='utf-8')); n=miss=0; used=set()
    for k,v in G['npc'].items():
        r=npc.get(int(k))
        if not r: miss+=1; continue
        c=r.get('GameClearSpEffectID',0) or 0
        if c>0 and not SP.get(c,{}).get('bGameClearBonus'): print('npc',k,'clear row',c,'has no bGameClearBonus: kept anyway')
        v['clearsp']=c; n+=1
        if c>0: used.add(c)
    G['ngp']={str(s):{a:round(float(SP[s][b]),4) for a,b in F.items()} for s in sorted(used) if s in SP}
    json.dump(G,open(p,'w',encoding='utf-8'),ensure_ascii=False,separators=(',',':'))
    print('ngp_data:',n,'npc rows given clearsp,',sum(1 for v in G['npc'].values() if v.get('clearsp',0)>0),'with a row >0,',miss,'npc ids not in NpcParam;',len(G['ngp']),'ngp rows',sorted(G['ngp']))
if __name__=='__main__':
    if len(sys.argv)!=2: sys.exit('usage: ngp_data.py <game.json>')
    main(sys.argv[1])
