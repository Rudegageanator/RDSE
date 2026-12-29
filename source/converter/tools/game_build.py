import sys,os,json,re,math,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd,tae,R
from map_data import sections,nm
D='E:/DemonsSouls/source/nexus_ue/export_bol/data/'; O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'; os.makedirs(O,exist_ok=True)
L=lambda n:json.load(open(D+n+'.json',encoding='utf-8')); I=lambda n:{r['id']:r for r in L(n)}; T=L('text')
def txt(t,i):
    s=T[t].get(str(i),''); return s.replace('\n',' ').strip() if s and max(map(ord,s))<0x2100 else ''
pk=lambda r,m:{k:(round(r[v],4) if isinstance(r[v],float) else r[v]) for k,v in m.items()}
npc,think,beh,an,ap=I('NpcParam'),I('NpcThinkParam'),L('BehaviorParam'),I('AtkParam_Npc'),I('AtkParam_Pc')
BN={};BP={}
for r in beh: (BP if r['ezStateBehaviorType_old']==1 else BN).setdefault(r['variationId'],{})[r['behaviorJudgeId']]=r
def events(b):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); o={}
    for k,p in tae(b).items():
        n=u('I',p)[0]; e=u('Q',p+16)[0]; ev=[]
        for i in range(n):
            a,c,d=u('QQQ',e+i*32); ty,q=u('QQ',d); ev.append((round(u('f',a)[0],3),round(u('f',c)[0],3),ty,u('8i',q) if q+32<=len(b) else (0,)*8))
        o[k]=ev
    return o
def timing(ev):
    h=[[s,e,a[5]] for s,e,ty,a in ev if ty==1]; b=[[s,a[1],a[2]] for s,e,ty,a in ev if ty==2]
    z=lambda *i:[[s,e] for s,e,ty,a in ev if ty==0 and a[0] in i]; r={}
    if h: r['hit']=h
    if b: r['shot']=b
    for k,i in(('inv',(8,)),('roll',(26,)),('next',(16,)),('move',(11,)),('parry',(5,)),('hold',(7,)),('guard',(3,))):
        if z(*i): r[k]=z(*i)[0]
    return r
ATK=dict(phys='atkPhys',mag='atkMag',fire='atkFire',stam='atkStam',lvl='dmgLevel',poise='atkSuperArmor',rad='hit0_Radius',d1='hit0_DmyPoly1',d2='hit0_DmyPoly2',cp='atkPhysCorrection',cm='atkMagCorrection',cf='atkFireCorrection',cs='atkStamCorrection',push='knockbackVellocity',rep='guardAtkRate',crep='guardAtkRateCorrection',rdef='guardBreakRate',csa='atkSuperArmorCorrection')
G={'classes':[],'npc':{},'atk':{},'moves':{},'lots':{},'wep':{},'arm':{},'ring':{},'goods':{},'magic':{},'maps':{},'curve':{}}
NAMES=['Soldier','Knight','Hunter','Priest','Magician','Wanderer','Barbarian','Thief','Temple Knight','Royalty']; CI=I('CharaInitParam')
for i,n in enumerate(NAMES):
    r=CI[1000+i]; q={k:v for k,v in r.items() if k.startswith(('equip_','item','arrow','bolt'))and v not in(0,-1)}
    G['classes'].append(dict(id=r['id'],name=n,stat=[r[k] for k in('baseVit','baseWil','baseEnd','baseStr','baseDex','baseMag','baseFai','baseLuc')],soul=r['soul'],gear=q))
WMAP=dict(model='equipModelId',icon='iconId',cat='weaponCategory',mot='wepmotionCategory',two='wepmotionBothHandId',one='wepmotionOneHandId',var='behaviorVariationId',wt='weight',phys='attackBasePhysics',mag='attackBaseMagic',fire='attackBaseFire',st='attackBaseStamina',gp='physGuardCutRate',gm='magGuardCutRate',gf='fireGuardCutRate',gs='staminaGuardDef',cS='correctStrength',cD='correctAgility',cM='correctMagic',cF='correctFaith',rS='properStrength',rD='properAgility',rM='properMagic',rF='properFaith',poise='attackSuperArmor',rep='attackBaseRepel',grep='guardBaseRepel',qwc='correctType',guard='enableGuard',parry='enableParry',magic='enableMagic',mir='enableMiracle',right='rightHandEquipable',left='leftHandEquipable',dur='durabilityMax')
W=I('EquipParamWeapon'); mv={v['wepmotionCategory'] for v in W.values()}
for k,r in W.items():
    n=txt('武器名',k)
    if not n: continue
    G['wep'][k]=dict(name=n,**pk(r,WMAP))
for k,r in I('EquipParamProtector').items():
    n=txt('防具名',k)
    if n: G['arm'][k]=dict(name=n,slot=k//100000-1,**pk(r,dict(model='equipModelId',sex='equipModelGender',icon='iconIdM',wt='weight',phys='defensePhysics',mag='defenseMagic',fire='defenseFire',slash='defenseSlash',blow='defenseBlow',thrust='defenseThrust',bleed='resistBlood',poison='resistPoison',plague='resistDisease')))
for k,r in I('EquipParamAccessory').items():
    n=txt('アクセサリ名',k)
    if n: G['ring'][k]=dict(name=n,desc=txt('アクセサリうんちく',k),icon=r['iconId'],ref=r.get('refId',-1))
SE=I('SpEffectParam'); BH={}
for q in beh: BH.setdefault(q['id'],q)
def GOODS_ATK():
    BU=I('Bullet'); out=set(); todo=[BH[r['behaviorId']]['bulletParamId'] for r in L('EquipParamGoods') if BH.get(r['behaviorId'],{}).get('refType')==1]
    while todo:
        x=todo.pop(); u=BU.get(x)
        if not u or x in out: continue
        out.add(x); todo.append(u['HitBulletID'])
    return sorted({BU[x]['atkId_Bullet'] for x in out if BU[x]['atkId_Bullet']>5})
def goods_fx(r):
    q=BH.get(r['behaviorId'],{}); sp=q.get('spEffectId',0) if q.get('refType')==2 else 0; bl=q.get('bulletParamId',0) if q.get('refType')==1 else 0
    s=SE.get(sp,{}); fx={a:b for a,b in s.items() if a not in('id','name') and isinstance(b,(int,float)) and b not in(0,-1,1.0)}
    for a in('effectEndurance','motionInterval'):
        if s: fx[a]=s[a]
    for a in('isEquip','isConsume','enable_live','enable_gray','disable_offline','opmeMenuType','yesNoDialogMessageId','isDrop'): fx['goods.'+a]=r[a]
    fx['goods.spEffectId']=sp; fx['goods.bulletParamId']=bl; fx['goods.sfxVariationId']=q.get('sfxVariationId',-1)
    return fx
for k,r in I('EquipParamGoods').items():
    n=txt('アイテム名',k)
    if not n: continue
    s=SE.get(r.get('refId',r.get('behaviorId',-1)),{}); G['goods'][k]=dict(name=n,desc=txt('アイテムうんちく',k),info=txt('アイテム説明',k),icon=r['iconId'],type=r['goodsType'],anim=r['goodsUseAnim'],ref=r.get('refId',r['behaviorId']),use=r['isConsume'],max=r['maxQuantity'],wt=round(r['weight'],3),fx=goods_fx(r))
if '--goods-only' in sys.argv:
    J=json.load(open(O+'game.json',encoding='utf-8')); GP=I('EquipParamGoods'); n=0
    for k,v in J['goods'].items():
        r=GP.get(int(k))
        if r: v['fx']=goods_fx(r); v['use']=r['isConsume']; v['anim']=r['goodsUseAnim']; n+=1
    for a in GOODS_ATK():
        if a not in an and a in ap and str(a) not in J['atk']: J['atk'][str(a)]=pk(ap[a],ATK)
    json.dump(J,open(O+'game.json','w',encoding='utf-8'),ensure_ascii=False,separators=(',',':')); print('goods refreshed',n,'game.json',os.path.getsize(O+'game.json')); sys.exit(0)
for k,r in I('Magic').items():
    n=txt('魔法名',k)
    if n and k>=1000: G['magic'][k]=dict(name=n,icon=r['iconId'],slots=r['slotLength'],kind=r['ezStateBehaviorType'],beh=r['behaviorId'],desc=txt('魔法うんちく',k))
for k,r in I('ItemLotParam').items():
    a=[]
    for j in range(1,9):
        c,i,n,b=[r.get('%s%02d'%(x,j),0) for x in('lotItemCategory','lotItemId','lotItemNum','lotItemBasePoint')]
        if b: a.append([(c&0xffffffff)>>28,i,n,b])
    if a: G['lots'][k]=a
for r in L('CalcCorrectGraph'): v=list(r.values())[2:]; G['curve'][r['id']]=[round(x,3) for x in v]
C0=bnd(R+'c0000/c0000.anibnd')
for k,b in C0.items():
    if k.endswith('.tae'): G['moves'][k[:-4]]={i:timing(e) for i,e in events(b).items() if timing(e)}
need={int(v['var']) for v in G['wep'].values()}; G['pbeh']={}
for v in need:
    if v in BP: G['pbeh'][v]={j:[r['atkParamId'],r['stamina']] for j,r in BP[v].items()}
used={a for d in G['pbeh'].values() for a,_ in d.values()}; G['patk']={a:pk(ap[a],ATK) for a in used if a in ap}
BU=dict(atk='atkId_Bullet',life='life',dist='dist',gi='gravityInRange',go='gravityOutRange',v0='initVellocity',vm='maxVellocity',r='hitRadius',n='numShoot',next='HitBulletID'); G['bullet']={q['id']:pk(q,BU) for q in L('Bullet')}
for a in {q['atkId_Bullet'] for q in L('Bullet')}:
    if a in ap: G['patk'][a]=pk(ap[a],ATK)
G['gbeh']={r['id']:r['bulletParamId'] for r in beh if r['refType']==1 and 3000<=r['id']<3100}
G['shop']=[[r['id'],r['equipType'],r['equipId'],r['value'],r['sellQuantity']] for r in L('ShopLineupParam')]
def REMAKE():
    X='E:/DemonsSouls/data/text/text/ds/_cmn/'; M={}
    def of(f):
        if f not in M:
            M[f]={}
            for e in('en','en-gb'):
                if os.path.exists(X+f+'.%s.ctxt'%e): M[f].update({int(m[1]):m[2] for m in re.finditer(r'(?m)^[A-Z_]+_(\d+):[0-9A-F]+=(.*)$',open(X+f+'.%s.ctxt'%e,encoding='utf-8-sig').read()) if m[2].strip()})
            if not M[f]: print('LEFT OUT the texts',X+f+'.en.ctxt')
        return M[f]
    one=lambda t: '\n'.join(re.sub(r'[ \t]+',' ',l).strip() for l in t.replace('\\n','\n').split('\n')).strip(); ok=lambda n: n.strip() and n.strip() not in('UNUSED DATA','No Equipment'); new=[]
    for k,r in I('EquipParamProtector').items():
        n=of('protector_name').get(k,'')
        if k not in G['arm'] and ok(n) and 100000<=k<500000: G['arm'][k]=dict(name=one(n),slot=k//100000-1,**pk(r,dict(model='equipModelId',sex='equipModelGender',icon='iconIdM',wt='weight',phys='defensePhysics',mag='defenseMagic',fire='defenseFire',slash='defenseSlash',blow='defenseBlow',thrust='defenseThrust',bleed='resistBlood',poison='resistPoison',plague='resistDisease'))); new.append(k)
    for k,r in I('EquipParamAccessory').items():
        n=of('accessory_name').get(k,'')
        if k not in G['ring'] and ok(n): G['ring'][k]=dict(name=one(n),info=one(of('accessory_info').get(k,'')),desc=one(of('accessory_caption').get(k,'')),icon=r['iconId'],ref=r.get('refId',-1)); new.append(k)
    for k,r in I('EquipParamGoods').items():
        n=of('goods_name').get(k,'')
        if k not in G['goods'] and ok(n): G['goods'][k]=dict(name=one(n),desc=one(of('goods_caption').get(k,'')),info=one(of('goods_info').get(k,'')),icon=r['iconId'],type=r['goodsType'],anim=r['goodsUseAnim'],ref=r.get('refId',r['behaviorId']),use=r['isConsume'],max=r['maxQuantity'],wt=round(r['weight'],3),fx=goods_fx(r)); new.append(k)
    P_,W_=I('EquipParamProtector'),I('EquipParamWeapon'); worn=[]
    for c in CI.values():
        for q in('equip_Helm','equip_Armer','equip_Gaunt','equip_Leg'):
            k=c[q]
            if k>0 and k not in G['arm'] and k in P_: G['arm'][k]=dict(name='',slot=k//100000-1,**pk(P_[k],dict(model='equipModelId',sex='equipModelGender',icon='iconIdM',wt='weight',phys='defensePhysics',mag='defenseMagic',fire='defenseFire',slash='defenseSlash',blow='defenseBlow',thrust='defenseThrust',bleed='resistBlood',poison='resistPoison',plague='resistDisease'))); worn.append(k)
        for q in('equip_Wep_Right','equip_Subwep_Right','equip_Wep_Left','equip_Subwep_Left'):
            k=c[q]
            if k>0 and k not in G['wep'] and k in W_: G['wep'][k]=dict(name='',**pk(W_[k],WMAP)); worn.append(k)
    print('things only the remake has',new,'worn by people, without a name',worn)
REMAKE()
IC=json.load(open('E:/DemonsSouls/source/nexus_ue/export_bol/item/icons.json',encoding='utf-8'))
for a,b in(('wep','weapon'),('arm','armor_m'),('ring','ring'),('goods','goods'),('magic','magic')):
    for k,v in G[a].items():
        q=IC[b].get(str(k),{}).get('file')
        if q: v['img']=q.split('/')[-1][:-4]
print('items without icon',{a:sum('img' not in v for v in G[a].values()) for a in('wep','arm','ring','goods','magic')},'shop',G['shop'][:60])
used_npc=set(); models=set()
OFF=0
X=lambda p:[round(-p[0]*100,1),round(p[2]*100,1),round((p[1]-OFF)*100,1)]; Y=lambda a:round((a-90+180)%360-180,1)
for f,key,off in(('m02_00_00_00','Boletaria',0),('m01_00_00_00','Nexus',480),('m08_00_00_00','Tutorial',0),('m08_01_00_00','Tutorial',0)):
    OFF=off; b,S=sections(f); P=[]; M=G['maps'].setdefault(key,{'enemies':[],'treasure':[],'points':[]})
    for e in S['PARTS_PARAM_ST']:
        q,t=struct.unpack_from('<QI',b,e); n=nm(b,e,q); v=struct.unpack_from('<6f',b,e+0x20); o1,o2=struct.unpack_from('<QQ',b,e+0x68); P.append((n,t,v,struct.unpack_from('<i',b,e+o1)[0]))
        if t==2:
            d=struct.unpack_from('<12i',b,e+o2); M['enemies'].append(dict(n=n,npc=d[3],chara=d[6],talk=d[4],ent=P[-1][3],pos=X(v),yaw=Y(v[4])))
            if not n.startswith('c0000'): used_npc.add(d[3]); models.add(n[:5])
    for e in S['EVENT_PARAM_ST']:
        h=struct.unpack_from('<QIII',b,e)
        if h[2]!=4: continue
        o=struct.unpack_from('<QQ',b,e+0x18); base=e+o[1]; a=struct.unpack_from('<16i',b,base); pi=a[2] if 0<=a[2]<len(P) else -1; lots=[x for x in a[4:14:2] if x>0]
        if pi>=0: M['treasure'].append(dict(part=P[pi][0],pos=X(P[pi][2]),yaw=Y(P[pi][2][4]),lots=lots,ent=P[pi][3]))
    for e in S['POINT_PARAM_ST']:
        q=struct.unpack_from('<Q',b,e)[0]; sh=struct.unpack_from('<I',b,e+16)[0]; v=struct.unpack_from('<6f',b,e+20); o=struct.unpack_from('<4Q',b,e+0x30); ent=struct.unpack_from('<i',b,e+o[3])[0]; dm=[round(x,2) for x in struct.unpack_from('<3f',b,e+o[2])] if sh in(2,3,5) else []
        M['points'].append(dict(n=nm(b,e,q),ent=ent,shape=sh,dim=dm,pos=X(v),yaw=Y(v[4])))
    print(key,len(M['enemies']),'enemies',len(M['treasure']),'treasures',len(M['points']),'points')
C={r:None for r in models}
for k in sorted(used_npc):
    r=npc.get(k)
    if not r: continue
    t=think.get(r['aiThinkId'],{}); G['npc'][k]=dict(nm=txt('NPC名',r['nameId']),**pk(r,dict(hp='hp',soul='getSoul',var='behaviorVariationId',stam='stamina',stamrec='staminaRecoverBaseVel',turn='turnVellocity',h='hitHeight',r='hitRadius',wt='weight',dp='def_phys',dsl='def_slash',dbl='def_blow',dth='def_thrust',dm='def_mag',df='def_fire',gp='physGuardCutRate',gm='magGuardCutRate',gf='fireGuardCutRate',gs='staminaGuardDef',poise='superArmorLimitDamage',poiset='superArmorLimitTime',aoff='animIdOffset',move='moveAnimId',team='teamType')),lots=[r['itemLotId_%d'%j] for j in range(1,7) if r['itemLotId_%d'%j]>0],mask=[r['modelDispMask%d'%j] for j in range(16)],sp=[r['spEffectID%d'%j] for j in range(5) if r['spEffectID%d'%j]>0],
        goal=t.get('battleGoalID',0),think=pk(t,dict(near='nearDist',mid='midDist',far='farDist',out='outDist',eye='eye_dist',ex='eye_angX',ey='eye_angY',ear='ear_dist',start='BattleStartDist',home='backhomeDist',maxhome='maxBackhomeDist',forget='SightTargetForgetTime')) if t else {})
    G.setdefault('nbeh',{})[r['behaviorVariationId']]={j:[q['bulletParamId'] if q['refType']==1 else q['atkParamId'],q['stamina'],q['refType']] for j,q in BN.get(r['behaviorVariationId'],{}).items()}
used={a for d in G['nbeh'].values() for a,_,_ in d.values()}|{q['atkId_Bullet'] for q in L('Bullet')}; G['atk']={a:pk(an[a],ATK) for a in used if a in an}
for a in GOODS_ATK():
    if a not in an and a in ap: G['atk'][a]=pk(ap[a],ATK)
for m in sorted(models):
    f=R+'%s/%s.anibnd'%(m,m)
    if not os.path.exists(f): print('no timings',m); continue
    for k,b in bnd(f).items():
        if k.endswith('.tae'): G['moves'][k[:-4]]={i:timing(e) for i,e in events(b).items() if timing(e)}
SP={x['id']:x for x in L('SpEffectParam')}; G['sp']={s:dict(fire=SP[s]['fireAttackPower'],mag=SP[s]['magicAttackPower'],phys=SP[s]['physicsAttackPower'],fx=SP[s]['bpFXType'],info=SP[s]['stateInfo']) for s in sorted({s for v in G['npc'].values() for s in v.get('sp',[])}) if s in SP}
json.dump(G,open(O+'game.json','w',encoding='utf-8'),ensure_ascii=False,separators=(',',':')); print('game.json',os.path.getsize(O+'game.json'))
print({k:len(v) for k,v in G.items()}); print(G['moves']['a23'].get(3000),G['moves']['a00'].get(700),G['moves']['c2000'].get(3000)); print(G['npc'][200012]); print(G['nbeh'][20001]); print(G['classes'][1]); print(G['goods'][1000]); print(G['lots'].get(210000))
d=bnd('E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/m02.luabnd')
for _b in('m08','m01'):
    for _n,_t in bnd('E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/%s.luabnd'%_b).items(): d.setdefault(_n,_t)
goals=sorted({v['goal'] for v in G['npc'].values() if v['goal']}); fs=['goal_list.lua','ai_define.lua','event_list.lua','common_func.lua','common_func2.lua']+['%06d_battle.lua'%g for g in goals]
out=[]
for f in fs:
    if f not in d: print('no script',f); continue
    s=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',d[f].decode('shift_jis','replace'),flags=re.S); out.append('\n'.join(x.rstrip() for x in s.split('\n') if x.strip()))
s='\n'.join(out); s=''.join(c if ord(c)<128 else '?' for c in s); open(O+'ai.lua','w',newline='\n').write(s); print('ai.lua',len(s),goals,re.findall(r'REGISTER_GOAL\(([^)]*)\)',s))
import runpy; _fd=os.path.join(os.path.dirname(os.path.abspath(__file__)),'fight_data.py')
runpy.run_path(_fd) if os.path.exists(_fd) else runpy.run_module('fight_data',run_name='__main__')
