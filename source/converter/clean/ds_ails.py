import os,sys,json
H=os.path.dirname(os.path.abspath(__file__)); R='E:/DemonsSouls/source/nexus_ue/'
D=R+'export_bol/data/'; OUT=R+'NexusUE/Content/Ds/Data/status.json'
def tables():
    if not os.path.exists(D+'SpEffectParam.json') or not os.path.exists(D+'AtkParam_Npc.json'):
        import ds_fx as F
        exec(compile(F.text_of('game_data'),'game_data','exec'),{'__name__':'__main__','__file__':R+'tools/game_data.py'})
    return {n:json.load(open(D+n+'.json',encoding='utf-8')) for n in('SpEffectParam','AtkParam_Npc','EquipParamWeapon','NpcParam')}
def rd(v): return round(v,4) if isinstance(v,float) else v
def row(s):
    o=dict(icon=s['iconId'],state=s['stateInfo'],sec=rd(s['effectEndurance']),every=rd(s['motionInterval']),cat=s['category'],pri=s['priority'],self=s['effectTargetSelf'],friend=s['effectTargetFriend'],enemy=s['effectTargetEnemy'],back=s['effectTargetAttacker'],hpr=rd(s['changeHpRate']),hp=s['changeHpPoint'],mpp=s['changeMpPoint'],soul=s['soul'],poison=s['poizonAttackPower'],plague=s['registIllness'],bleed=s['registBlood'],stam=rd(s['staminaRecoverChangeSpeed']),heal=rd(s['hpRecoverRate']),gear=s['insideDurability'])
    return {k:v for k,v in o.items() if v not in(0,0.0) and not(k=='heal' and v==1.0) and not(k=='gear' and v<0)}
def main():
    T=tables(); S={x['id']:x for x in T['SpEffectParam']}; W={}; A={}; G={}; used=set()
    for r in T['EquipParamWeapon']:
        e=[r['spEffectBehaviorId%d'%k] for k in range(3)]; e=[x for x in e if x>0 and x in S]
        if e: W[r['id']]=e; used|=set(e)
        g=[r['poisonGuardResist'],r['diseaseGuardResist'],r['bloodGuardResist']]
        if any(g): G[r['id']]=g
    for r in T['AtkParam_Npc']:
        e=[r['spEffectId%d'%k] for k in range(5)]; e=[x for x in e if x>0 and x in S]
        if e: A[r['id']]=e; used|=set(e)
    used|={i for i,s in S.items() if s['registBlood']>0 or s['poizonAttackPower']>0 or s['registIllness']>0}
    N={r['id']:[r['resist_blood'],r['bloodGuardResist'],r['poisonGuardResist'],r['diseaseGuardResist']] for r in T['NpcParam']}
    assert len(W)>400 and len(A)>40,'weapons or blows that make ill are missing'
    os.makedirs(os.path.dirname(OUT),exist_ok=True); json.dump(dict(w=W,a=A,g=G,npc=N,se={i:row(S[i]) for i in sorted(used)}),open(OUT,'w',encoding='utf8',newline='\n'),separators=(',',':'))
    print(len(W),'weapons and',len(A),'blows with an effect,',len(used),'effects,',os.path.getsize(OUT)>>10,'KB')
if __name__=='__main__':
    sys.path[:0]=[H,os.path.join(H,'..','tools')]; import ds_ails; ds_ails.main()
