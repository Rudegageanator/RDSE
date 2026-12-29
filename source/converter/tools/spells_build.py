import sys,os,re,json,struct,collections,glob
H=os.path.dirname(os.path.abspath(__file__)); B=os.path.dirname(H).replace('\\','/')+'/'; sys.path.insert(0,H); sys.path.insert(0,B+'out')
import snd_build as SB
D='E:/DemonsSouls/data/'; L=lambda n: json.load(open(B+'export_bol/data/'+n+'.json',encoding='utf8'))
T=L('text'); rows=lambda n: {r['id']:r for r in L(n)}
MAG,BEH,BUL,ATK,SPE,WEP,ACC,NPC,THINK=[rows(n) for n in('Magic','BehaviorParam','Bullet','AtkParam_Pc','SpEffectParam','EquipParamWeapon','EquipParamAccessory','NpcParam','NpcThinkParam')]
rd=lambda v: round(v,4) if isinstance(v,float) else v

NAME={1000:'soularrow',1001:'flametoss',1002:'relief',1003:'enchantweapon',1004:'cursedweapon',1005:'soulthirst',1006:'poisoncloud',1007:'demonsprank',1008:'fireball',1009:'ignite',1010:'soulray',1011:'homingsoularrow',1012:'cloak',1013:'protection',1014:'lightweapon',1015:'waterveil',1016:'deathcloud',1017:'firespray',1018:'soulsucker',1019:'acidcloud',1020:'warding',1021:'firestorm',2000:'godswrath',2001:'antimagicfield',2002:'recovery',2003:'secondchance',2004:'regeneration',2005:'resurrection',2006:'cure',2007:'hiddensoul',2008:'evacuate',2009:'banish',2010:'heal',2011:'antidote'}
OLD={0:((6210,6410),(6200,6400)),1:((6260,6460),(6260,6460)),2:((6230,6430),(6220,6420)),3:((6240,6340,6440),(6240,6340,6440)),4:((6520,6521,6522),(6510,6511,6512)),5:((6212,6412),(6202,6402)),6:((6213,6413),(6203,6403)),7:((6480,),(6470,)),8:((6481,),(6471,)),9:((6482,),(6472,)),10:((6483,),(6473,)),11:((6500,),(6490,))}
KIND={0:'projectile',1:'weapon buff',2:'body buff',4:'spray',5:'projectile',6:'lure',7:'homing arrows',8:'touch',9:'cloud',10:'storm',11:'touch'}
A0=D+'animations/characters/c0000_main/animation/a00/_cmn/'

w=SB.Caws('c0000_main'); raw=w.b; O=w.o; tail=raw[O[-1][3]:]
need={g for i in range(len(O)) for h,g in w.ref[i] if h=='d71b3a34'}; GR={}
for i in range(4,len(tail)-19):
    k=tail[i:i+16]
    if k in need:
        c=struct.unpack_from('<I',tail,i-4)[0]
        if 1<=c<=12 and i+20*c<=len(tail):
            q=[struct.unpack_from('<I',tail,i+20*j+16)[0] for j in range(c)]
            if all(x<len(O) for x in q): GR[k]=q
EF=w.effects(); f4=lambda q,h: struct.unpack('<f',q[h])[0] if h in q and len(q[h])==4 else 0.
def first(x):
    i=0
    while i<len(x)-2:
        n=x[i]
        if 3<n<60 and i+1+n<=len(x) and all(32<c<127 for c in x[i+1:i+1+n]): return x[i+1:i+1+n].decode()
        i+=1
    return ''
TL=collections.defaultdict(list)
for i in range(len(O)):
    ty,d=w.ob(i)
    if ty!='94f3662a': continue
    r=collections.defaultdict(list)
    for h,g in w.ref[i]: r[h].append(w.G.get(g))
    cl=[x for x in r['bd96a5a8'] if x is not None]
    if not cl: continue
    _,c=w.ob(cl[0]); m=re.search(rb'([a-z0-9_]+)\.cani',c.get('726eaa19',b'')); k=m[1].decode() if m else ''
    if not re.match(r'bp00_|a00_6[2-7]',k): continue
    for x in r['bdb6a3ab']:
        if x is None: continue
        _,q=w.ob(x)
        for h,g in w.ref[x]:
            if h!='d71b3a34': continue
            comp=[j for j in (GR.get(g) or [w.G.get(g)]) if j is not None]
            if not comp: continue
            _,P=w.ob(comp[0]); strs=b''; bone=''; path=[]; cast=[]
            for j in comp:
                h2,a,p,e=O[j]; s=raw[p:e]; ch=s[:4].hex()
                path+=[m.group(1).decode() for m in re.finditer(rb'\$/([ -~]+?\.(?:cprt|cgpr))',s)]
                if ch=='e7c8165c' or (ch=='7426bc6e' and not bone): bone=first(s[4:])
                cast+=[m.group(1).decode() for m in re.finditer(rb'((?:Start|gods_wrath)_[A-Za-z0-9_]+)',s)]
            TL[k].append(dict(t=round(f4(q,'04e4e4df'),3),d=round(f4(q,'2d49c7d4'),3),name=SB.st(P.get('1cb7c72f',b'')) or '',bone=bone,path=path,say=cast,snd=[tuple(s) for s in EF.get(comp[0],['',[]])[1]]))
for v in TL.values(): v.sort(key=lambda r:r['t'])
JNT=re.compile(r'^(r_|l_|spine|head|pelvis|root|bone_root|hip|neck|tongue)')
SKIN={'Start_Antidote_01_Skinned':[('player_antidote_01_skinned','')],'Start_Cure_01_Skinned':[('player_cure_01_skinned','')],'Start_Body_Electricity_Skinned':[('anti_magic_body_embers_01','spine1')],
      'gods_wrath_01_alt_vfx_start':[('gods_wrath_hand','l_hand'),('gods_wrath_hand','r_hand'),('gods_wrath_runes','')],'gods_wrath_03_vfx_start':[('gods_wrath_blast','')]}

SND=json.load(open(B+'export_bol/snd/snd.json',encoding='utf8')); sc=SND.get('c',SND); SN=list(sc) if isinstance(sc,dict) else [x[0] if isinstance(x,list) else x.get('n') for x in sc]; SN={x for x in SN if x}
for k in('magic_spells','magic_spells_buffs','magic_miracles'):
    bk=SB.Bank(SB.B+'magic_spells/'+k+'.bnk')
    for n,i in bk.N.items():
        if not SB.NO.search(n) and n[0] not in'_;' and (bk.S[bk.p(i)+0x10] or bk.graph(i)): SN.add(n)
PS=json.load(open(B+'NexusUE/Content/Ds/Data/snd.json',encoding='utf8'))['c']; PS=set(PS if isinstance(PS,dict) else [x[0] if isinstance(x,list) else x for x in PS])
NORM={x.replace('_',''):x for x in SN if '~' not in x and '@' not in x}; AUD=D+'other/characters/c0000_main/effects/audio/_cmn/'; LOST=collections.Counter()
def cue(n):
    if n in SN: return n
    p=AUD+n+'.cgpr'
    if os.path.exists(p):
        for m in re.finditer(rb'(?:mg|vo|se)_[a-z0-9_]+',open(p,'rb').read()):
            x=m.group().decode()
            for y in (x,x[:-1]):
                if y in SN: return y
    n2=n.replace('_','')
    if n2 in NORM: return NORM[n2]
    LOST[n]+=1; return ''
KIND_OF=collections.defaultdict(set)
PRE={}
def inside(n):
    if not PRE: PRE.update({f[:-5]:r+'/'+f for r,_,fs in os.walk(D+'other/particles/magic') for f in fs if f.endswith('.cgpr')})
    if n in PRE:
        if 1:
            x=open(PRE[n],'rb').read(); o=[]
            for m in re.finditer(rb'mg_[a-z0-9_]+',x):
                q=m.group().decode(); q=next((y for y in(q,q[:-1],q[:-6],q[:-7]) if y in SN and (y==q or y==q[:-1] or q[len(y):len(y)+6]=='_local')),'')
                if q in SN and q not in o: o.append(q)
            return o
    return []

BOTH={'soul_arrow_electricity_hand_01'}
def plain(s,x): n=s.split(' ')[0]; n+='_prefab' if x=='cgpr' and n in BOTH else ''; KIND_OF[n].add((x,s)); return n
def play(c):
    o=dict(fx=[],snd=[],hide=[],rel=-1,win={})
    for e in TL.get(c,[]):
        n=e['name']; b=e['bone'] if JNT.match(e['bone']) else ''
        if n=='Magic': o['rel']=e['t']; o['relEnd']=round(e['t']+e['d'],3)
        for k,s in (('roll','kCP11ChrCtrlFlagType_StepMoveAnimCancel'),('next','kCP11ChrCtrlFlagType_AttackAnimCancel'),('move','kCP11ChrCtrlFlagType_MoveCancel')):
            if n==s: o['win'].setdefault(k,[e['t'],round(e['t']+e['d'],3)])
        if n in('RightWeaponRender','LeftWeaponRender'): o['hide'].append([n[0],max(0,e['t']),round(e['t']+e['d'],3)])
        for s in e['snd']:
            if re.match(r'mg_|vo_',s[0] or ''):
                q=cue(s[0])
                if q and [e['t'],q] not in [x[:2] for x in o['snd']]: o['snd'].append([e['t'],q,s[1] or ''])
        for p in e['path']:
            s,x=p.split('/')[-1].rsplit('.',1)
            if p.startswith('particles/'):
                o['fx'].append([e['t'],e['d'],plain(s,x),b])
                if x=='cgpr': o['snd']+=[[e['t'],q,b] for q in inside(s)]
            elif '/audio/' in p and not e['snd']:
                q=cue(s)
                if q: o['snd'].append([e['t'],q,b])
        for s in e['say']:
            for a,b2 in SKIN.get(s,[]):
                x=[e['t'],e['d'],a,b2]
                if x not in o['fx']: o['fx'].append(x)
    o['fx']=[list(x) for x in dict.fromkeys(tuple(x) for x in o['fx'])]
    return o

os.chdir(B+'out'); import fx2_eff as FX; os.chdir(B)
def effect(i):
    if i in(None,-1,0): return ''
    m=re.search(r'([^/|]+)\.(cprt|cgpr)',str(FX.E.get(i) or '')); return plain(m[1],m[2]) if m and 'rainbow' not in m[1] else ''
def bullet(i):
    b=BUL[i]; g=lambda k: rd(b[k]); o=dict(atk=b['atkId_Bullet'] if b['atkId_Bullet']>5 else 0,next=b['HitBulletID'],sfx=b['sfxId_Bullet'],hit=b['sfxId_Hit'],fx=effect(b['sfxId_Bullet']),hfx=effect(b['sfxId_Hit']),pos=b['EmittePosType'],follow=b['FollowType'],endless=b['isEndlessHit'],life=g('life'),dist=g('dist'),n=b['numShoot'],gap=g('shootInterval'),ang=b['shootAngle'],angs=b['shootAngleInterval'],up=b['shootAngleXZ'],gi=g('gravityInRange'),go=g('gravityOutRange'),lim=b['lockShootLimitAng'],v0=g('initVellocity'),ai=g('accelInRange'),ao=g('accelOutRange'),vmax=g('maxVellocity'),vmin=g('minVellocity'),at=g('accelTime'),hom=b['homingAngle'],homat=g('homingBeginDist'),r=g('hitRadius'),rmax=g('hitRadiusMax'),spread=g('spreadTime'),pen=b['isPenetrate'],mat=b['Material_AttackMaterial'],how=b['Material_AttackType'],both=b['isHitBothTeam'],owner=b['isHitOwner'],shooter=b['spEffectIDForShooter'],think=b['autoSearchNPCThinkID'],se=[b[f'spEffectId{k}'] for k in range(5) if b[f'spEffectId{k}']>0])
    o['snd']=(inside(o['fx']) if o['fx'] else []); o['hsnd']=(inside(o['hfx']) if o['hfx'] else [])
    if o['think']: o['find']=THINK[o['think']]['eye_dist']
    return o
def attack(i): a=ATK[i]; return dict(phys=a['atkPhys'],mag=a['atkMag'],fire=a['atkFire'],stam=a['atkStam'],lvl=a['dmgLevel'],push=rd(a['knockbackVellocity']),obj=a['atkObj'])
MODE={k:collections.Counter(str(r[k]) for r in SPE.values()).most_common(1)[0][0] for k in next(iter(SPE.values()))}
def speff(i): return {k:rd(v) for k,v in SPE[i].items() if str(v)!=MODE[k] and k not in('id','name')}
def speffc(i):
    s=SPE[i]; g=lambda k: rd(s[k]); o=dict(icon=s['iconId'],state=s['stateInfo'],sec=g('effectEndurance'),every=g('motionInterval'),cat=s['category'],pri=s['priority'],self=s['effectTargetSelf'],friend=s['effectTargetFriend'],enemy=s['effectTargetEnemy'],mag=s['bAdjustMagicAblity'],faith=s['bAdjustFaithAblity'],hpr=g('changeHpRate'),hp=s['changeHpPoint'],cut=[g('physicsDamageCutRate'),g('magicDamageCutRate'),g('fireDamageCutRate')],rate=[g('physicsAttackRate'),g('magicAttackRate'),g('fireAttackRate')],add=[s['physicsAttackPower'],s['magicAttackPower'],s['fireAttackPower']],souls=g('soulRate'),sight=s['sightSearchEnemyCut'],hear=s['hearingSearchEnemyCut'],poison=s['poizonAttackPower'],plague=s['registIllness'],stam=g('staminaRecoverChangeSpeed'),heal=g('hpRecoverRate'))
    return {k:v for k,v in o.items() if v not in(0,0.0,[0,0,0]) and not(k in('cut','rate') and v==[1.0,1.0,1.0]) and not(k in('souls','heal') and v==1.0)}
def gear():
    o={}
    for kind,tab,key in(('w',WEP,'residentSpEffectBehaviorId'),('r',ACC,'behaviorId')):
        for i,x in tab.items():
            b=BEH.get(x[key]) if x[key]>0 else None; s=SPE.get(b['spEffectId']) if b and b['spEffectId']>0 else None
            if not s: continue
            e={}
            if s['maxMpRate']!=1: e['mp']=rd(s['maxMpRate'])
            if s['magParamChange'] and s['magicAttackPowerRate']!=1: e['mag']=rd(s['magicAttackPowerRate'])
            if s['miracleParamChange'] and s['magicAttackPowerRate']!=1: e['mir']=rd(s['magicAttackPowerRate'])
            if s['magicDiffenceRate']!=1: e['def']=rd(s['magicDiffenceRate'])
            if s['changeMpPoint']: e['mps']=rd(-s['changeMpPoint']/s['motionInterval'])
            if e and s['conditionHp']>=0: e['below']=s['conditionHp']
            if e: o[kind+str(i)]=e
    return o
def npcs():
    o={}
    for i,n in NPC.items():
        z=[SPE[n[f'spEffectID{k}']] for k in range(5) if n[f'spEffectID{k}']>0 and n[f'spEffectID{k}'] in SPE]; steal=1.0
        for s in z: steal*=s['soulStealRate']
        o[i]=[n['resist_poison'],n['resist_desease'],rd(steal),int(any(s['sightSearchCutIgnore'] for s in z)),int(any(s['hearingSearchCutIgnore'] for s in z)),int(any(s['antiMagicIgnore'] for s in z))]
    return o
BODY={1004:([('protection_warding_persist_leg_l','l_thigh'),('protection_warding_persist_leg_r','r_thigh'),('protection_warding_persist_torso','spine2')],'mg_spell_protection_lp'),1006:([('protection_warding_persist_leg_l','l_thigh'),('protection_warding_persist_leg_r','r_thigh'),('protection_warding_persist_torso','spine2')],'mg_spell_warding_lp'),
      1005:([('magic_water_veil_condition_021112','spine4'),('magic_water_veil_body_01','spine4')],'mg_spell_waterveil_lp'),1510:([('regeneration_body_01','spine1'),('regeneration_body_embers_05','spine1')],'mg_miracle_regen_lp'),1518:([('anti_magic_body_embers_01','spine1')],'mg_miracle_antimagic_field_lp'),
      1012:([],'mg_spell_cloak_lp'),1512:([],'mg_miracle_hidden_soul_lp'),1013:([],'mg_spell_soul_thirst_lp'),1000:([('enchant_weapon_size','weapon')],'mg_spell_enchant_weapon_lp'),1001:([('light_weapon_size','weapon')],'mg_spell_light_weapon_lp'),1002:([('curse_weapon_size','weapon')],'mg_spell_cursed_weapon_lp'),
      1007:([('magic_poison_cloud_status_021718','spine1')],''),3011:([('turpentine_size','weapon')],''),3012:([('black_turpentine_size','weapon')],''),3013:([('sticky_white_slime_weapon_size','weapon')],''),
      1009:([('magic_death_cloud_status_022425','spine1')],''),1014:([('soul_sucker_body_effect_022222','spine1')],'')}

OWN=json.load(open(B+'NexusUE/Content/Ds/Data/spells.json',encoding='utf8')).get('own',[]) if os.path.exists(B+'NexusUE/Content/Ds/Data/spells.json') else []
full={}; comp={}; clips=[]; miss=[]; needfx=set(); needsnd=set(); usedb=set(); useds=set()
have=set(); 
for r,_,fs in os.walk(B+'NexusUE/Content/Ds/knight'): have|={f[:-7] for f in fs if f.endswith('.uasset')}
def chain(i):
    while i>0 and i in BUL and i not in usedb:
        usedb.add(i); b=BUL[i]; useds.update(b[f'spEffectId{k}'] for k in range(5) if b[f'spEffectId{k}']>0)
        if b['spEffectIDForShooter']>0: useds.add(b['spEffectIDForShooter'])
        i=b['HitBulletID']
for i,m in sorted(MAG.items()):
    if i not in NAME: continue
    b=BEH[m['behaviorId']]; mir=i>=2000; ref=m['refType']; kind=KIND.get(ref,''); n=NAME[i]
    if mir: kind={2000:'blast',2001:'field',2005:'area',2009:'area',2002:'heal',2010:'heal',2006:'cure',2011:'cure',2008:'warp'}.get(i,'body buff')
    if b['refType']==1: chain(b['bulletParamId'])
    else: useds.add(b['spEffectId'])
    parts={}
    for hand in('rh','lh'):
        seq=[]
        P=['into','loop','outof'] if ref in(3,4) else ['into','outof'] if ref in(0,1,2,5,6) else ['']
        old=OLD[ref][hand=='lh']
        for k,p in enumerate(P):
            q=[f'bp00_{n}_{hand}'+('_'+p if p else ''),f'bp00_{n}'+('_'+p if p else ''),f'bp00_{n}_lh'+('_'+p if p else '')]; src=next((x for x in q if os.path.exists(A0+x+'.cani')),None)
            num=((500 if mir else 0)+i%1000)*10+k+(2000 if hand=='lh' else 0); a='a97_%04d'%num
            s=play(src) if src else {}; o=play('a00_%04d'%old[k])
            if ref==3 and k<2: o.update(rel=-1,relEnd=-1); s.update(rel=-1,relEnd=-1)
            if s.get('rel',-1)<0: s['rel']=o['rel']; s['relEnd']=o.get('relEnd',-1)
            seq.append(dict(part=p or 'whole',clip=a,key=970000+num,source=src,old=old[k],oldClip='a00_%04d'%old[k],oldImported='a00_%04d'%old[k] in have,oldRelease=o['rel'],oldReleaseEnd=o.get('relEnd',-1),**{k2:v for k2,v in s.items()}))
            if src: clips.append((a,src,n,hand,p or 'whole'))
            needfx|={x[2] for x in s.get('fx',[])}; needsnd|={x[1] for x in s.get('snd',[])}
        parts[hand]=seq
    full[i]=dict(id=i,name=T['魔法名'][str(i)],info=T['魔法説明'].get(str(i)),kind=kind,miracle=mir,mp=b['mp'],stamina=b['stamina'],slots=m['slotLength'],faithToLearn=m['faithForGet'],needs='talisman (enableMiracle)' if mir else 'catalyst (enableMagic)',enchant=m['isEnchant'],offline=not(m['disableOffline'] or m['enable_multi_only']),usableBy={k:m['enable_'+k] for k in('live','gray','white','black')},askText=m['yesNoDialogMessageId'],buyWith=m['mtrlItemId'],refType=ref,behavior=m['behaviorId'],bullet=b['bulletParamId'] if b['refType']==1 else 0,spEffect=b['spEffectId'] if b['refType']==2 else 0,effectVariation=b['sfxVariationId'],moves=parts)
    comp[i]=dict(n=full[i]['name'],k=kind,mp=b['mp'],slots=m['slotLength'],ref=ref,off=int(full[i]['offline']),b=full[i]['bullet'],s=full[i]['spEffect'],
        **{h2:[dict(k=s['key'],o=s['old'],r=[s['rel'],s['relEnd']],q=[s['oldRelease'],s['oldReleaseEnd']],w=[*s.get('win',{}).get('roll',[-1,-1]),*s.get('win',{}).get('next',[-1,-1]),*s.get('win',{}).get('move',[-1,-1])],fx=s.get('fx',[]),sn=s.get('snd',[]),h=s.get('hide',[])) for s in parts[h1]] for h1,h2 in(('rh','R'),('lh','L'))})
for i in full:
    b=BEH[MAG[i]['behaviorId']]; full[i]['chain']=[]; j=full[i]['bullet']
    while j>0: full[i]['chain'].append(dict(id=j,**bullet(j),attack=attack(BUL[j]['atkId_Bullet']) if BUL[j]['atkId_Bullet']>5 else None)); j=BUL[j]['HitBulletID']
    ss=[full[i]['spEffect']] if full[i]['spEffect'] else []
    for c in full[i]['chain']: ss+=c['se']+([c['shooter']] if c['shooter']>0 else [])
    full[i]['spEffects']={s:speff(s) for s in ss}; full[i]['onBody']={s:dict(effects=BODY[s][0],loop=BODY[s][1]) for s in ss if s in BODY}
useds.update(b[f'spEffectId{k}'] for b in BUL.values() for k in range(5) if b[f'spEffectId{k}']>0)
GOODS=rows('EquipParamGoods'); useds.update(BEH[g['behaviorId']]['spEffectId'] for g in GOODS.values() if g['behaviorId'] in BEH and BEH[g['behaviorId']]['refType']==2 and BEH[g['behaviorId']]['spEffectId']>0)
for lp in glob.glob(D+'scripts/cp11demonssouls/dvdroot/script/*.lua'):
    src=open(lp,'rb').read().decode('latin1'); loc=dict(re.findall(r'local\s+(\w+)\s*=\s*(\d+)\s*;',src))
    for a in re.findall(r'(?:Set|Erase)EventSpecialEffect(?:_2)?\s*\(\s*[^,]+,\s*(\w+)\s*\)',src): useds.add(int(a) if a.isdigit() else int(loc.get(a,0)))
useds.discard(0); useds&=set(SPE)
bul={i:bullet(i) for i in sorted(usedb)}; needfx|={x for v in bul.values() for x in(v['fx'],v['hfx']) if x}; needsnd|={x for v in bul.values() for x in v['snd']+v['hsnd']}
for fx,s in BODY.values(): needfx|={a+(str(k) if a.endswith('_size') else '') for a,_ in fx for k in((2,3,4) if a.endswith('_size') else (0,))}; needsnd|={s} if s else set()
LO=['a00_6760','a00_6750','a00_6450']+sorted({'a00_%04d'%x for a in OLD.values() for h in a for x in h}); LO=[c for c in dict.fromkeys(LO) if c not in have]
fxg=''.join(open(B+'NexusUE/Content/Ds/Data/'+f,encoding='utf8').read() for f in('fxg.txt','fxg_magic.txt') if os.path.exists(B+'NexusUE/Content/Ds/Data/'+f)); got={m for m in re.findall(r'^(?:C g:|K )(\S+)',fxg,re.M)}
NEED=dict(effects=sorted(x for x in needfx if x not in got),sounds=sorted(x for x in needsnd if x not in PS))
RULES={'proven from the files':['MP, slots, catalyst, learning faith, moves, release moments, all bullet / attack / effect numbers, rings and catalysts (gear), resistances of creatures (npc: poison, plague, share of soul steal, ignores sight cut, ignores hearing cut, ignores anti-magic)','meaning and unit of each field: text inside paramdef.paramdefbnd (homing = degrees a second, begins so many metres from the target; dist = where damping starts; rate fields = percent of maximum a second; sec -1 = for ever, 0 = one moment)','casting costs no stamina (BehaviorParam.stamina 0); no ring or catalyst changes the MP cost, the Silver Catalyst multiplies maximum MP by 1.2 and the Insanity Catalyst by 0.5'],
 'not stated by the files':['power of a spell = attack x (1 + correctMagic/100 x curve(correctType, magic)/100): the weapon rule of the tables used for catalysts; faith for miracles and bAdjustFaithAblity','same category: the newer effect replaces the older one','a bullet whose life ends also starts its HitBulletID (107, 119, 121 and 123 have no speed and could start nothing otherwise)','one MP cost per release window (fire spray: per turn of the loop, 4 shots)','places of the pillars of Firestorm, of the five waiting Homing Soul Arrows, reach of the noise of Demon\'s Prank','hidden weapons during a cast are read from events called RightWeaponRender / LeftWeaponRender']}
json.dump(dict(rules=RULES,spells=full,gear=gear(),catalysts={i:dict(name=T['武器名'].get(str(i)),magic=x['enableMagic'],miracle=x['enableMiracle'],correctMagic=x['correctMagic'],correctFaith=x['correctFaith'],curve=x['correctType'],needs=[x['properStrength'],x['properAgility'],x['properMagic'],x['properFaith']]) for i,x in WEP.items() if x['enableMagic'] or x['enableMiracle']},creatures=npcs(),notYetInPort=NEED,calledAs={k:sorted(map(list,v)) for k,v in sorted(KIND_OF.items())},soundNamesNotFound=dict(LOST)),open(B+'export_void/spells.json','w',encoding='utf8',newline='\n'),ensure_ascii=False,indent=1)
json.dump(dict(spell=comp,bul=bul,atk={b['atk']:attack(b['atk']) for b in bul.values() if b['atk']},se={i:speffc(i) for i in sorted(useds)},body={i:dict(fx=[list(x) for x in v[0]],sn=v[1]) for i,v in BODY.items()},own=OWN,gear=gear(),ricon={i:SPE[BEH[x['behaviorId']]['spEffectId']]['iconId'] for i,x in ACC.items() if x['behaviorId'] in BEH and BEH[x['behaviorId']]['spEffectId'] in SPE and SPE[BEH[x['behaviorId']]['spEffectId']]['iconId']>0},cat={i:x['correctType'] for i,x in WEP.items() if x['enableMagic'] or x['enableMiracle']},npc=npcs()),open(B+'NexusUE/Content/Ds/Data/spells.json','w',encoding='utf8',newline='\n'),ensure_ascii=False,separators=(',',':'))
with open(B+'export_void/spell_clips.txt','w',encoding='utf8',newline='\n') as f:
    f.write('# asset name | file under data/animations/characters/c0000_main/animation/ | what\n# 1) the moves the PS5 game uses, one set for each spell (family 97 is free; DsMagic.cpp looks for these first). a97_2xxx = catalyst in the left hand\n')
    for a,s,n,h,p in clips: f.write(f'{a} | a00/_cmn/{s}.cani | {n} {p} {"right" if h=="rh" else "left"}\n')
    f.write('# 2) the older shared moves (used while a set above is missing) that are not imported yet; 6760 / 6750 = cannot cast\n')
    for c in LO: f.write(f'{c} | a00/_cmn/{c}.cani | {"exists" if os.path.exists(A0+c+".cani") else "NOT IN THE FILES"}\n')
print(len(full),'spells;',len(bul),'bullets;',len(useds),'effects;',len(clips),'moves +',len(LO),'old'); print('effects missing in port',len(NEED['effects']),'sounds',len(NEED['sounds'])); print('sound names not found',dict(LOST))
for i,s in comp.items(): print(i,s['n'],s['k'],s['mp'],[(p['k'],p['o'],p['r'],p['q']) for p in s['R']])
