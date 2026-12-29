import sys,json,os,re; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'export_bol/data/'; L=lambda n:{r['id']:r for r in json.load(open(D+n+'.json',encoding='utf8'))}
N,T,M=L('NpcParam'),L('NpcThinkParam'),L('MoveParam'); G=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['npc']; O=[]; rows=set()
for i in sorted(int(k) for k in G):
    r=N.get(i); t=T.get(r['aiThinkId']) if r else None
    if not r or not t: continue
    m=[r['moveAnimId'],r['spMoveAnimId1'],r['spMoveAnimId2']]; rows|=set(m); O.append('npc %d %d %g %d %d %d %d'%(i,r['aiThinkId'],t['backhomeBattleDist'],t['TeamAttackEffectivity'],*m))
F='stayId walkF walkB walkL walkR dashF dashB dashL dashR turnL trunR largeTurnL largeTurnR'.split()
for i in sorted(rows):
    if i in M: O.append('move %d '%i+' '.join(str(M[i][f]) for f in F))
    else: print('no MoveParam row',i)
SEE='eye_dist eye_angX eye_angY nose_dist ear_soundcut_dist BattleStartDist SightTargetForgetTime SoundTargetForgetTime goalAction_ToCaution goalAction_ToFind goalID_ToCaution goalID_ToFind idAttackCannotMove nonBattleActLife BackHomeLife_OnHitEneWal'.split()
see=lambda i,t:'see %d '%i+' '.join('%g'%t[f] for f in SEE); S={}
for i in sorted(int(k) for k in G):
    t=T.get(N[i]['aiThinkId']) if i in N else None
    if t: S[i]=see(i,t)
C=L('CharaInitParam'); GM=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['maps']
for k,p in json.load(open(R+'NexusUE/Content/Ds/Data/ppl.json',encoding='utf8'))['people'].items():
    w,ent=k.split('/'); at=[e for m,v in GM.items() if re.sub(r'\d+$','',m)==w for e in v['enemies'] if e['ent']==int(ent)]; at=[e for e in at if e['npc']==p['npc']] or at
    c=C.get(at[0].get('chara') or -1) if at else None; t=T.get(c['npcPlayerThinkId'] if c else N.get(p['npc'],{}).get('aiThinkId'))
    if not t or t['battleGoalID']!=p['goal']: o=[x for x in T.values() if x['battleGoalID']==p['goal']]; t=o[0] if o else t
    if t: S[p['npc']]=see(p['npc'],t)
O+=[S[i] for i in sorted(S)]
def noises():
    from tae_data import bnd,R as A
    from ai_window import events
    Q={}
    for c in sorted(os.listdir(A)):
        F=[A+c+'/'+x for x in sorted(os.listdir(A+c)) if x.endswith('.anibnd')] if c=='c0000' else [A+'%s/%s.anibnd'%(c,c)]
        if not c.startswith('c') or not os.path.exists(F[0]): continue
        for n,b in sorted({n:b for f in F for n,b in bnd(f).items()}.items(),reverse=True):
            if not n.endswith('.tae') or not n.isascii(): continue
            for k,ev in events(b).items():
                w=[(a,s,e) for s,e,ty,a in ev if ty==229 and a>0]
                if w: Q[c,k]=max(w)
    return ['noise %s %d %d %.3f %.3f'%(c,k,a,s,e) for (c,k),(a,s,e) in sorted(Q.items())]
O+=noises(); O.append('loud '+' '.join(str(r['id']) for r in L('EquipParamProtector').values() if r['defenseMaterial'] in (50,56) and 200000<=r['id']<300000))
open(sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/thinkx.txt','w',newline='\n').write('\n'.join(O)+'\n'); print(sum(x[0]=='n' for x in O),'creatures,',sum(x[0]=='m' for x in O),'walking sets,',sum(x[:3]=='see' for x in O),'with senses,',sum(x[:5]=='noise' for x in O),'clips with a noise')
