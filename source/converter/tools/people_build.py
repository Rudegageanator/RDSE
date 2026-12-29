import json,sys,os,struct
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; O=R+'export_bol/talk/'; sys.path.insert(0,R+'tools'); from map_data import sections,nm
L=lambda n:{r['id']:r for r in json.load(open(R+'export_bol/data/%s.json'%n,encoding='utf-8'))}
NPC,CH,LOT,SHOP,SP,TH,FACE,WEP=map(L,('NpcParam','CharaInitParam','ItemLotParam','ShopLineupParam','SpEffectParam','NpcThinkParam','FaceGenParam','EquipParamWeapon'))
G=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf-8')); TK=json.load(open(O+'talk.json',encoding='utf-8')); TX=json.load(open(R+'export_bol/data/text.json',encoding='utf-8'))
def curve(row,x):
    v=G['curve'][str(row)]; x=min(max(x,v[0]),v[4])
    for i in range(4):
        if x<=v[i+1]: t=(x-v[i])/(v[i+1]-v[i]) if v[i+1]>v[i] else 1; a=v[10+i]; t=t**a if a>0 else 1-(1-t)**-a; return v[5+i]+(v[6+i]-v[5+i])*t
KIND={0:'wep',1:'arm',2:'ring',3:'goods'}
def item(kind,i,n=1):
    k=KIND[kind]; r=G[k].get(str(i)); return {'kind':k,'id':i,'name':r['name'] if r else '','n':n}
CAT={0:0,0x10000000:1,0x20000000:2,0x40000000:3}
def lot(i):
    r=LOT[i]; o=[]
    for k in range(1,9):
        if r['lotItemNum0%d'%k]>0 and r['lotItemCategory0%d'%k] in CAT: o.append({**item(CAT[r['lotItemCategory0%d'%k]],r['lotItemId0%d'%k],r['lotItemNum0%d'%k]),'weight':r['lotItemBasePoint0%d'%k]})
    if r['hostOnlyItemNum']>0: o.append({**item(CAT[r['hostOnlyItemCate']],r['hostOnlyItemId'],r['hostOnlyItemNum']),'host_only':1})
    q={'lot':i,'items':o}
    if r['eventId']>0: q['taken_flag']=r['eventId']
    return q
C0='animations/characters/c0000_main/animation/'; N=C0+'npc/_cmn/'; C2='animations/characters/c2000_dregling/animation/'
def two(a,t=1): return {'idle':N+a+'_idle.cani',**({'talk':N+a+'_talk.cani'} if t else {})}
STAY={7600:('NPCIdleCrouching',two('bp00_npcidlecrouching')),7605:('YuriaIdle',two('bp200_yuria')),7610:('NPCIdleSquatting',two('bp00_npcidlesquatting')),7615:('NPCIdleLegsDangling',two('bp00_npcidlelegsdangling_a')),
 7620:('WorshipperOfGodIdle',two('bp200_worshipperofgod')),7625:('NPCIdleSitting',{'idle':C0+'a00/_cmn/a00_7625.cani'}),7635:('NPCIdleLegsCrossed',two('bp00_idlelegscrossed')),7640:('NPCIdleLeaning',two('bp00_npcidleleaning')),
 7645:('MephistophelesIdle',two('bp200_mephistopheles'))}
NAMED={'611':(7701,two('bp00_crecentfallen_warrior')),'617':(7706,two('bp00_sagefreke')),'683':(7703,two('bp00_discipleofgod')),'687':(7700,two('bp00_stockpile_thomas')),'688':(7705,two('bp00_ostravaidlelegsdangling')),
 '690':(7710,{'idle':N+'bp00_urbaindlecrouching_idle.cani','talk':N+'bp00_urbainidlecrouching_talk.cani'}),'693':(7708,two('bp00_patchesidlesquatting')),'682':(7715,two('bp00_acolyte_idleleaning'))}
HEAD={27:'fc_m_0000_head_oldkingdoran',22:'fc_m_0000_head_sagefreke',12:'fc_m_0000_head_sainturbain',13:'fc_m_0000_head_patches',15:'fc_m_0000_head_crestfallenwarrior',18:'fc_m_0000_head_biorrofthetwinfangs',26:'fc_f_0000_head_yuriathewitch',
 28:'fc_m_0000_head_frekesapprentice',29:'fc_m_0000_head_disciple01_acolyteofgod',30:'fc_m_0000_head_disciple02_discipleofgod',31:'fc_f_0000_head_disciple03_worshipperofgod',34:'fc_m_0000_head_stockpilethomas',36:'fc_f_0000_head_mephistopheles'}
TEAM={0:'enemy of the player (all ordinary enemies and both Miraldas have 0)',2:'friend, does not fight (all talking people have 2)',3:'only Old King Doran has 3: can be fought, does nothing while his AI is off',7:'only the travelling helpers Ostrava and Biorr have 7: they fight enemies, not the player'}
IDLE={(0,0):'a00/_cmn/a00_0000.cani',(2,0):'a02/_cmn/a02_0000.cani',(3,0):'a03/_cmn/a03_0000.cani',(0,1):'a200/_cmn/bp200_0000_idle.cani',(2,1):'a202/_cmn/bp202_0000_idle.cani',(3,1):'a203/_cmn/bp203_0000_idle.cani'}
def people(f,key):
    b,S=sections(f); out={}
    for e in S['PARTS_PARAM_ST']:
        q,t=struct.unpack_from('<QI',b,e); n=nm(b,e,q)
        if t!=2: continue
        o1,o2=struct.unpack_from('<QQ',b,e+0x68); d=struct.unpack_from('<20i',b,e+o2); ent=struct.unpack_from('<i',b,e+o1)[0]
        if not(n.startswith('c0000') or d[4]>0): continue
        g=next(x for x in G['maps'][key]['enemies'] if x['n']==n); r=NPC[d[3]]; c=CH.get(d[6])
        p={'name':TX['NPC名'].get(str(r['nameId']),'').strip('\u3000 '),'entity':ent,'part':n,'npc':d[3],'chara':d[6],'talk':d[4],'pos':g['pos'],'yaw':g['yaw']}
        sp=[r[k] for k in('spEffectID0','spEffectID1','spEffectID2','spEffectID3','spEffectID4') if r.get(k,0)>0]; rate=1
        for s in sp: rate*=SP.get(s,{}).get('maxHpRate',1)
        if c:
            st=dict(zip(('vit','wil','end','str','dex','mag','fai','luc'),(c[k] for k in('baseVit','baseWil','baseEnd','baseStr','baseDex','baseMag','baseFai','baseLuc'))))
            p['hp']=round((r['hp'] or curve(100,st['vit']))*rate); p['stats']=st; p['female']=int(c['npcPlayerSex']==0)
            eq=lambda k,a:item(a,c[k]) if c[k]>0 else None
            wr={'right':eq('equip_Wep_Right',0),'right2':eq('equip_Subwep_Right',0),'left':eq('equip_Wep_Left',0),'left2':eq('equip_Subwep_Left',0),'head':eq('equip_Helm',1),'body':eq('equip_Armer',1),'arms':eq('equip_Gaunt',1),'legs':eq('equip_Leg',1),'ring':eq('equip_Accessory01',2),'ring2':eq('equip_Accessory02',2)}
            p['wears']={k:v for k,v in wr.items() if v}
            if c['equip_Helm']==190400:
                p['wears']['head'].update(name="Ostrava's own Fluted Helmet",model='models/parts/m_8010_fluted_armor/_cmn/hd_m_8010_fluted_og.cmdl',
                    note='NOT the player helm 100700 (mesh hd_m_8010_fluted). Row 190400 has no name, model 9910, weight 4.6, defence 14/8/10; script hd_a_9910_fluted_og.cgpr loads the _og mesh. Missing in game.json and in export_bol/armor')
            p['carries']=[item(3,c['item_%02d'%k],max(1,c['itemNum_%02d'%k])) for k in range(1,11) if c['item_%02d'%k]>0]
            p['magic']=[{'id':c['equip_Spell_%02d'%k],'name':G['magic'].get(str(c['equip_Spell_%02d'%k]),{}).get('name','')} for k in range(1,8) if c['equip_Spell_%02d'%k]>0]
            fg=FACE.get(c['npcPlayerFaceGenId'],{}); h=HEAD.get(d[6]); gen='fc_%s_0000_head'%('mf'[p['female']])
            p['face']={'head':h or gen,'own_face':int(bool(h)),'script':'other/scripts/cp11/parts/_cmn/%s.cgpr'%(h or gen),'ps3_face_row':c['npcPlayerFaceGenId'],'ps3_hair_style':fg.get('hairStyle'),'ps3_hair_rgb':[fg.get('hairColor_%s '%x) for x in 'RGB']}
        else: p['hp']=round(r['hp']*rate); p['defence']={k:r[v] for k,v in dict(physical='def_phys',magic='def_mag',fire='def_fire').items()}
        p['effects']=[{'id':s,**{k:round(v,3) for k,v in SP[s].items() if (k.endswith(('Rate','Speed')) and v not in(0,1)) or (k=='soulStealRate' and v==0)}} for s in sp if s in SP]
        p['souls']=r['getSoul']; p['team_param']=r['teamType']; p['team']=TEAM.get(r['teamType'],''); p['loot']=[lot(r['itemLotId_%d'%k]) for k in range(1,7) if r['itemLotId_%d'%k]>0]
        th=TH.get(c['npcPlayerThinkId'] if c else r['aiThinkId'],{}); p['think']={'id':th.get('id',-1),'logic':th.get('logicId',0),'battle_goal':th.get('battleGoalID',0),**{k:th.get(v) for k,v in dict(near='nearDist',mid='midDist',far='farDist',see='eye_dist',see_angle='eye_angX',home='backhomeDist').items()}}
        s=d[12]; p['stay_id']=s; p['damage_id']=d[13]
        if n.startswith('c2005'):
            p['anim']={'idle':C2+'_cmn/a00_0020.cani','talk':C2+'_cmn/bp00_dregling_merchant_talk.cani','face':C2+'dialogue/_cmn/bp00_dregling_merchant_idle_face.cani',
                'why':'placement stay id 20 = IdleSpecial = a00_0020 in c2000_dregling.caws; talk clip by name in the same file; face loop is named in c2000_dregling_merchant.cgpr'}
            p['model']='models/characters/c2000_dregling/_cmn/c2000_dregling_merchant.cmdl'
        elif s in STAY: p['anim']={**STAY[s][1],'state':STAY[s][0],'why':'placement stay id %d, names from animationimportdefinitions_c0000_anims.csv'%s}
        elif c:
            w=max(0,WEP.get(c['equip_Wep_Right'],{}).get('wepmotionOneHandId',0))
            p['anim']={'idle':C0+IDLE.get((w,p['female']),IDLE[0,0]),'why':'no stay id: normal standing idle of the weapon class (wepmotionOneHandId %d, %s)'%(w,'female' if p['female'] else 'male')}
        if ent==624: p['anim_help']={**two('bp00_ostravabol1',0),'id':7716,'why':'state 16000, Lua line 2871. No talk body clip exists for this pose: idle goes on, only the face and additive clips of the line play; line 11100 plays motion 6845 instead'}
        if key=='Nexus' and str(ent) in NAMED: p['anim_named']={'id':NAMED[str(ent)][0],**NAMED[str(ent)][1],'sure':ent==611}
        sh={(x['first'],x['last']) for v in TK['talks'].get(str(d[4]),{}).get('states',{}).values() for x in v['do'] if x['do'] in('open_shop','open_learn')}; p['shop']=[]
        for a,z in sorted(sh):
            gs=[]
            for k,x in sorted(SHOP.items()):
                if not a<=k<=z: continue
                y=item(x['equipType'],x['equipId']) if x['equipType'] in KIND else {'kind':'magic' if str(x['equipId']) in G['magic'] else 'type%d'%x['equipType'],'id':x['equipId'],'name':G['magic'].get(str(x['equipId']),{}).get('name','')}
                y.pop('n',None); y.update(row=k,price=x['value'],stock=x['sellQuantity'])
                for kk,vv in(('flag','eventFlag'),('needs_tendency','qwcId'),('material','mtrlId')):
                    if x[vv]>0: y[kk]=x[vv]
                gs.append(y)
            p['shop'].append({'rows':[a,z],'goods':gs})
        out[str(ent)]=p
    return out
def main():
    J={'about':'Positions and yaw are in the units of game.json (cm, same axes). wep/arm/ring/goods ids are the ids of game.json. hp = player vitality curve x effect rates where NpcParam has no own hp. loot: the host_only items are missing in game.json lots, they are the fixed drop of a person. stock -1 = unlimited. Clip, model and script paths are below E:/DemonsSouls/data/.',
       'Boletaria':people('m02_00_00_00','Boletaria'),'Nexus':people('m01_00_00_00','Nexus')}
    J['Boletaria']['691']['name']='Dregling Merchant'; miss=set(); noname=set()
    def walk(x):
        if isinstance(x,dict):
            if x.get('name')=='' and 'kind' in x: noname.add((x['kind'],x['id']))
            for v in x.values(): walk(v)
        elif isinstance(x,list):
            for v in x: walk(v)
        elif isinstance(x,str) and x.startswith(('animations/','models/','other/')) and not os.path.exists(D+x): miss.add(x)
    walk(J); json.dump(J,open(O+'people.json','w',encoding='utf-8'),ensure_ascii=False,indent=1); print('missing files',miss,'items without name',noname)
    for m in('Boletaria','Nexus'):
        for k,p in J[m].items(): print(m,k,p['name'],p['hp'],p.get('anim',{}).get('idle','-').split('/')[-1],[y['name'] for x in p['loot'] for y in x['items']],sum(len(x['goods']) for x in p['shop']))
if __name__=='__main__': main()
