import json,os,re,copy
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; O=R+'out/merged_worlds_bodies/'; os.makedirs(O,exist_ok=True)
J=lambda p:json.load(open(p,encoding='utf8')); NM=J(R+'tools/lv_names.json'); B12=os.environ.get('LVC_B12','1')=='1'
WORLDS=[('Boletaria',['m02_02','m02_03']),('Stonefang',['m06_00','m06_01','m06_02']),('Latria',['m04_00','m04_01','m04_02']),('Storms',['m03_00','m03_01','m03_02','m03_03']),('Valley',['m05_00','m05_01','m05_02'])]
live=J(D+'bodies.json'); out=copy.deepcopy(live); C=J(R+'export_corpse_worlds/corpses.json'); BD=J(R+'export_corpse_worlds/body/bodies.json'); MS=J(R+'export_corpse_worlds/meshes.json')
LOT={r['id']:r['lotItem_Rarity'] for r in J(R+'export_bol/data/ItemLotParam.json')}
def treasure_of(lv):
    g=R+'export_%s/game/'%lv; t=J(g+'game_add.json')['maps'][NM[lv]].get('treasure',[])
    return t+(J(g+'treasure_add.json') if os.path.exists(g+'treasure_add.json') else [])
def tre(e):
    o=lambda k:e.get(k) or [0,0,35]; rr=[r for r in (e.get('rarity') or []) if r]
    return dict(ent=e['ent'],mesh=e['mesh'] or '',pos=e['pos'],rot=e['rot'],glow=o('glow_offset'),use=o('use_offset') if e['mesh'] else [0,0,5],rar=e.get('loot_level') or max(rr or [1]),body=1 if e['mesh'] else 0)
pl=lambda e:dict(mesh=e['mesh'],pos=e['pos'],ax=e['axis_x'],ay=e['axis_y'],az=e['axis_z'],s=[1,1,1])
REP=dict(per_world={},per_part={},left_out_blank_pose=[],treasure_on_corpse_part_without_corpse=[],corpse_missing_body_or_pose=[],mesh_not_exported=[],ent_twice=[],b12_added=0)
def add(W,K,T,P,H):
    for k in (W,K) if K else (W,):
        m=out['maps'].setdefault(k,dict(treasure=[],place=[],hide=[])); m['treasure']+=T; m['place']+=P; m['hide']+=H
for W,parts in WORLDS:
    for lv in parts:
        K=NM[lv]; TR=treasure_of(lv); ents={t['ent'] for t in TR}; T=[]; P=[]; got=set()
        for e in C.get(K,[]):
            if e.get('pose')=='a00_bind': REP['left_out_blank_pose'].append((K,e['ent'],e['part'],e['body'])); continue
            if e.get('mesh') and e['mesh'].split('/')[-1] not in MS: REP['mesh_not_exported'].append((K,e['mesh']))
            if e['ent'] in ents: T.append(tre(e)); got.add(e['ent'])
            elif e.get('mesh'): P.append(pl(e))
            for l,r in zip(e['lots'],e.get('rarity') or []):
                if r is not None: out['rar'][str(l)]=r
        for e in C['others'].get(K,[]):
            if e.get('pose')=='a00_bind': REP['left_out_blank_pose'].append((K,0,e['part'],e['body'])); continue
            P.append(pl(e))
        for t in TR:
            if re.match(r'o050\d',t['part']) and not any(q['ent']==t['ent'] and q['body'] for q in T): REP['treasure_on_corpse_part_without_corpse'].append((K,t['ent'],t['part']))
            if t['ent'] not in got: T.append(dict(ent=t['ent'],mesh='',pos=t['pos'],rot=[0,t.get('yaw',0),0],glow=[0,0,35],use=[0,0,5],rar=max([LOT.get(l) or 0 for l in t['lots']] or [1]) or 1,body=0)); got.add(t['ent'])
            for l in t['lots']:
                if LOT.get(l) is not None: out['rar'].setdefault(str(l),LOT[l])
        for e in C.get(K,[])+C['others'].get(K,[]):
            if e.get('mesh') and (not e.get('body') or not e.get('pose')): REP['corpse_missing_body_or_pose'].append((K,e['ent'],e['part']))
        L=BD['levels'].get(K,dict(place=[],hide=[])); P+=L['place']; add(W,K,T,P,L['hide'])
        REP['per_part'][K]=dict(world=W,treasure=len(T),treasure_with_body=sum(q['body'] for q in T),place_corpses=len(P)-len(L['place']),place_room_bodies=len(L['place']),hide=len(L['hide']))
if B12:
    c=J(R+'export_bol/corpse/corpses.json'); have={q['ent'] for q in out['maps']['Boletaria']['treasure']}; T=[tre(e) for e in c.get('Boletaria12',[]) if e['ent'] not in have and not e.get('event')]
    P=[pl(e) for e in c['others'].get('Boletaria12',[])]; add('Boletaria',None,T,P,[]); REP['b12_added']=[len(T),len(P)]
    for e in c.get('Boletaria12',[]):
        for l,r in zip(e['lots'],e.get('rarity') or []):
            if r is not None: out['rar'].setdefault(str(l),r)
for W,_ in WORLDS:
    m=out['maps'][W]; e=[q['ent'] for q in m['treasure']]; d=sorted({x for x in e if e.count(x)>1})
    if d: REP['ent_twice'].append((W,d))
    REP['per_world'][W]=dict(treasure=len(m['treasure']),with_body=sum(q['body'] for q in m['treasure']),place=len(m['place']),hide=len(m['hide']),
        meshes=len({q['mesh'] for q in m['treasure'] if q['mesh']}|{q['mesh'] for q in m['place']}))
json.dump(out,open(O+'bodies.json','w'),separators=(',',':')); json.dump(REP,open(O+'report.json','w'),indent=1)
print(json.dumps(REP['per_world'])); print('blank pose left out',len(REP['left_out_blank_pose']),'treasure on corpse part w/o corpse',REP['treasure_on_corpse_part_without_corpse'],'missing body/pose',REP['corpse_missing_body_or_pose'],'ent twice',REP['ent_twice'],'1-2 added',REP['b12_added'],'mesh not exported',REP['mesh_not_exported'])
print('live maps kept:',{k:len(v['treasure']) for k,v in live['maps'].items()},'rar',len(live['rar']),'->',len(out['rar']))
