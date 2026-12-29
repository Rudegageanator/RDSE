import sys,os,json,re,collections,struct
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'; G=R+'export_nexusdeep/game/'
import gw_m04_events as W4
E=W4.E; OFF=48000.0
def cut():
    s,need=E.script('m01_00_00_00'); F,_=E.funcs(s); I=F['Initialize_m01_00_00_00']; L=I.split('\n')
    at=lambda t,a=0:next(i for i in range(a,len(L)) if re.search(t,L[i]))
    a=at(r'IsCompleteEvent\( *40 *\).*false'); b=at(r'LuaCall\( *4000 *,')-1
    assert 'NotNetMessage_begin' in L[b],L[b]
    c=b; d=at(r'IsCompleteEvent\( *20 *\).*true',c); e=d
    while L[e].strip()!='end': e+=1
    g0=at(r'SingleReset\(proxy, *422\)')-1; assert re.search(r'IsCompleteEvent\( *70 *\).*false',L[g0]),L[g0]; g1=g0
    while L[g1].strip()!='end': g1+=1
    blk=L[a:b]+L[c:e+1]+L[g0:g1+1]
    body='\n'.join(blk); dep=lambda x:len(re.findall(r'\b(?:function|if|do|repeat)\b',re.sub(r'"[^"]*"','',x)))-len(re.findall(r'\b(?:end|until)\b',re.sub(r'"[^"]*"','',x))); assert dep(body)==0,dep(body)
    live=open(LIVE+'ev_Nexus.lua',encoding='utf8').read(); assert body.split('\n')[0] not in live.split('function Initialize_m01_00_00_00')[1].split('\nfunction ')[0],'the live Initialize has it already'
    return 'function Initialize_NexusDeep(proxy)\n'+body+'\nend\n',live,s
def reach(own,live):
    FF,_=E.funcs(live+'\n'+own); todo=['Initialize_NexusDeep']; seen=[]
    while todo:
        x=todo.pop()
        if x in seen or x not in FF: continue
        seen.append(x); todo+=[n for n in re.findall(r'\w+',FF[x]) if n in FF]
    missing=sorted({n for x in seen for n in re.findall(r'"(\w+)"',FF[x]) if re.match('OnEvent|Check|Lua|Boss|Second',n) and n not in FF})
    return FF,seen,missing
def verbs(FF,seen):
    u=collections.Counter(v for x in seen for v in re.findall(r'(?:proxy|param) *[:.] *(\w+) *\(',FF[x])); V=[]
    for n,c in u.most_common():
        h=W4.HAVE.get(n); V.append(dict(verb=n,times=c,where=h[0] if h else None,does_nothing=n in W4.NOOP,code=h[1][:160] if h else None,used_in=[x for x in seen if re.search(r'[:.] *%s *\('%n,FF[x])][:12]))
    return V
def X(v): return [round(-v[0]*100,1),round(v[2]*100,1),round((v[1]*100)-OFF,1)]
def level():
    import map_data as M
    b,o=M.sections('m01_00_00_00'); nm=lambda e:b[e+struct.unpack_from('<Q',b,e)[0]:].split(b'\0',1)[0].decode('cp932','replace'); OB=[]; DM=[]
    END={1030+i for i in range(29)}|{1100,1130,1131,1140,1141,1145,1146,1190,1200,1201,1202,1203,1999}
    for e in o['PARTS_PARAM_ST']:
        t=struct.unpack_from('<I',b,e+8)[0]; v=struct.unpack_from('<9f',b,e+0x20); o1,o2=struct.unpack_from('<QQ',b,e+0x68); ent=struct.unpack_from('<i',b,e+o1)[0]; n=nm(e)
        if t==1 and ent>0 and (ent in END or v[1]<-400): OB.append(dict(id=ent,n=n[:5],part=n,pos=X(v),rot=[round(x,2) for x in v[3:6]],yaw=round((v[4]-90+180)%360-180,1)))
        if t==10: DM.append(dict(part=n,model=n[:5],ent=ent,pos=X(v),yaw=round((v[4]-90+180)%360-180,1),raw=list(struct.unpack_from('<12i',b,e+o2))))
    RG=[]
    for e in o['POINT_PARAM_ST']:
        sh=struct.unpack_from('<I',b,e+16)[0]; v=struct.unpack_from('<6f',b,e+20); q=struct.unpack_from('<4Q',b,e+0x30); ent=struct.unpack_from('<i',b,e+q[3])[0]
        if v[1]<-400: RG.append(dict(id=ent,sh=sh,name=nm(e),pos=X(v),yaw=round(v[4],2),dim=[round(x,3) for x in struct.unpack_from('<3f',b,e+q[2])] if sh in(2,3,5) else []))
    return OB,DM,RG
def game(DM):
    D=R+'export_bol/data/'; L=lambda n:json.load(open(D+n+'.json',encoding='utf-8')); I=lambda n:{r['id']:r for r in L(n)}
    NP,SP,GA=I('NpcParam'),I('SpEffectParam'),I('GameAreaParam'); GL=json.load(open(LIVE+'game.json',encoding='utf-8'))
    boss=next(x for x in GL['maps']['Nexus']['enemies'] if x['ent']==821); n=NP[400000]; cs=n['GameClearSpEffectID']; rates=lambda s:{k:round(v,3) for k,v in SP[s].items() if k.endswith('Rate') and v not in(0,1.0,-1)}
    ng={str(s):rates(s) for s in sorted({r['GameClearSpEffectID'] for r in NP.values() if r['GameClearSpEffectID']>0})}
    lots={k:GL['lots'].get(k) for k in('10730','10900','10901','10902','10860','10740','10850','10741')}
    def iname(c,i): return GL[{0:'wep',1:'arm',2:'ring',4:'goods'}.get(c,'goods')].get(str(i),{}).get('name')
    return dict(
     boss=dict(note='READ: map m01_00_00_00 PARTS type 2, already in the live game.json maps.Nexus (game_build.py reads type 2 only); npc row in the live game.json npc 400000',
       part=boss,npc=GL['npc']['400000'],name='King Allant (NpcParam 400000 nameId text; the Old King below the Nexus)',model='c4000 (characters/c4000_kingallant)',
       battle_goal='400000 narisoko400000Battle: already in the live ai.lua (m02.luabnd has the same 400000_battle.lua as m01.luabnd)',think=827,
       attacks={k:GL['atk'].get(str(v[0])) for k,v in GL['nbeh'].get('40000',{}).items()},moves=GL['moves'].get('c4000'),
       soul='getSoul 0, itemLotId_1..6 -1 (READ NpcParam): nothing drops from him. The Soul Brand (wp 20900 Soulbrandt, lot 10730) is object 1130 o1700 in his body: event 141 (OnEvent_141_1 GetRateItem 10730)',
       clear_bonus=dict(gamearea_id=100,name=GA[100]['name'],souls_single=GA[100]['bonuｓSoul_single'],souls_multi=GA[100]['bonusSoul_multi'],
         note='READ: OnEvent_450 SetClearBonus(SekiClearBossId = CustomLuaCall param 2 from 821); GameAreaParam 100 is the only Nexus row (石柱_なりそこない = stone pillar, the failed one). ASSUMED: param 2 = 100'),
       ng_plus_speffect=cs,boss_gauge_text=4000,music='M29 (OnEvent_422 BP_StartMusic), boss gauge SetBossGauge(821,0,4000)'),
     dummies=dict(note='READ: map m01_00_00_00 PARTS type 10 (not read by game_build.py): 24 x c4000 (the King\'s lying husks along the beach path) and c7230_0000 (False King body, same place and entity 821 as the boss). '
       'Entities 830..832 are demon_id_list_m01_00_00_00 (ValidCharactor on player death, InvalidCharactor on revive: OnEvent 20 / PlayerDeath_m01_00_00_00). The 12 ints of the type 10 record are not decoded (raw). ASSUMED: drawn standing still in their idle (a00_9010 IdleGrounded of c4000), no fight.',
       parts=DM),
     drops={k:dict(lot=v,items=[iname(c,i) for c,i,_,_ in (v or [])]) for k,v in lots.items()},
     drops_note='READ ev_Nexus.lua: 10730 Soul Brand (141); after an ending, on the next cycle OnEvent_30_RemoFinish: IsClearItem and GOODEND -> 10900, BADEND -> 10901 and 10902 if no Red Eye Stone; 304 / 305: 10740 10850 10741; 37: 10860. Names: the live game.json (as they stand there)',
     ending=dict(bad=dict(event=80,trigger='OnCharacterDead(80, 615): the player kills the Maiden after film 3',state='CLEAR_STATE_BADEND = 2',flag=9998,film=4,trophy='TROPHY_SEEKESTSOULPOWER',movie='credits_bad_ending.bk2'),
       good=dict(event=81,trigger='OnPlayerActionInRegionAttribute(81, 2010, help 10010405): the player walks out through 2010 after film 3',state='CLEAR_STATE_GOODEND = 1',flag=9997,film=5,movie='credits_good_ending.bk2'),
       both='AddClearCount(); LastRemoveEquip (goods 9993 8 9 10 11 12 13 14 35 36 39 40 41 42 43 44 taken away); InvalidSfx 1991; OnEndFlow -> RequestRemo(film) -> RemoFinish -> RequestEnding()'),
     ng_plus=dict(note='READ: NpcParam.GameClearSpEffectID names a SpEffectParam row 7400..7415 (bGameClearBonus); these multiply the creature in a cleared game. One row per creature: the files hold one NG+ step, no per-cycle table was found (ASSUMED: the same for every cycle after the first). Counts: tools nd_events.py',
       rows=ng,count_by_row=dict(collections.Counter(str(r['GameClearSpEffectID']) for r in NP.values()))))
if __name__=='__main__':
    os.makedirs(G+'_build',exist_ok=True); own,live,orig=cut(); open(G+'ev_NexusDeep_own.lua','w',encoding='utf8',newline='\n').write(own)
    FF,seen,missing=reach(own,live); V=verbs(FF,seen); json.dump(V,open(G+'_build/verbs.json','w'),indent=0); open(G+'_build/funcs.txt','w',encoding='utf8',newline='\n').write('\n'.join(seen)+'\n')
    open(G+'_build/ev_joined.lua','w',encoding='utf8',newline='\n').write(live+'\n'+own)
    miss=[v for v in V if not v['where']]; print('own lines',len(own.split('\n')),'functions reached',len(seen),'named but nowhere',missing); print('verbs',len(V),'missing in C++',len(miss),', '.join('%s %d'%(v['verb'],v['times']) for v in miss))
    print('do nothing in C++',[v['verb'] for v in V if v['does_nothing']])
    OB,DM,RG=level(); ev=dict(note='levels.Nexus additions, Unreal cm WITH the Nexus offset (z - 48000). obj: the end game\'s map objects; reg: every region of the deep (original y < -400). The live ev.json Nexus regions lack the offset (README).',
        levels={'Nexus':dict(obj=OB,reg=RG)},text={})
    EVL=json.load(open(LIVE+'ev.json',encoding='utf8')); used=set(re.findall(r'\b(10010\d{3})\b','\n'.join(FF[x] for x in seen)))
    for l in open(E.D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read().split('\n'):
        m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
        if m and m[1] in used and m[1] not in EVL['text']: ev['text'][m[1]]=m[2].replace('\\n','\n')
    json.dump(ev,open(G+'ev_add.json','w',encoding='utf8'),ensure_ascii=False,indent=0)
    print('objects',len(OB),sorted({o['n'] for o in OB}),'regions',len(RG),'dummies',len(DM),'new prompt texts',ev['text'],'prompts not anywhere',sorted(x for x in used if x not in EVL['text'] and x not in ev['text']))
    src=open(T+'events_build.py',encoding='utf8').read(); a=src.index('def port()'); b=src.index('def core()'); g=dict(vars(E))
    fs=src[a:b].replace("'E:/DemonsSouls/source/nexus_ue/export_bol/obj/objects.json'",repr(G+'obj/objects.json')).replace("    for o in J['fog']:","    for o in []:"); exec(fs,g); OBJ,_=g['port']()
    LO=json.load(open(LIVE+'objects.json')); add={k:v for k,v in OBJ.items() if k not in LO}
    f=json.load(open(G+'obj/objects.json'))['fog'][0]; w,h=f['card_width_height_m']; add['o1500']={'marks':{},'size':[w*100,20,h*100],'effect':f['effect']}
    json.dump(add,open(G+'objects_add.json','w'),separators=(',',':')); print('objects_add',sorted(add))
    json.dump(game(DM),open(G+'game_add.json','w',encoding='utf8'),ensure_ascii=False,indent=1); print('ND_EVENTS FINISHED')
