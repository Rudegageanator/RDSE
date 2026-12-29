import sys,os,json,re,struct; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'
NM=json.load(open(T+'lv_names.json')); G=json.load(open(LIVE+'game.json',encoding='utf8')); LP={r['id']:r for r in json.load(open(R+'export_bol/data/ItemLotParam.json',encoding='utf8'))}
NP={r['id']:r for r in json.load(open(R+'export_bol/data/NpcParam.json',encoding='utf8'))}
KIND={0:'wep',1:'arm',2:'ring',4:'goods'}
RT={}
for k,f in (('wep','weapon_name'),('arm','protector_name'),('ring','accessory_name'),('goods','goods_name')):
    q='E:/DemonsSouls/data/text/text/ds/_cmn/%s.en.ctxt'%f
    if os.path.exists(q): RT[k]={int(m[1]):m[2] for m in re.finditer(r'(?m)^[A-Z_]+_(\d+):[0-9A-F]+=(.*)$',open(q,encoding='utf-8-sig').read())}
LOTF=['82880c6e','b0740c4f','acd83064','5221a38d','2caa9002']
def fields(q): return {q[i:i+4][::-1].hex():struct.unpack_from('<i',q,i+5)[0] for i in range(len(q)-8,-1,-1) if q[i+4]==4}
def one(lv):
    import obj_export as X
    KEY=NM[lv]; OUT=R+'export_%s/game/'%lv; A=json.load(open(OUT+'game_add.json',encoding='utf8')); M=A['maps'][KEY]
    lots={**G['lots'],**A.get('lots',{})}; items={k:{**G[k],**A.get(k,{})} for k in KIND.values()}; add={}
    def res(l,src):
        r=dict(lot=l,src=src); row=lots.get(str(l))
        if row is None and l in LP:
            p=LP[l]; row=[[(p['lotItemCategory%02d'%j]&0xffffffff)>>28,p['lotItemId%02d'%j],p['lotItemNum%02d'%j],p['lotItemBasePoint%02d'%j] or 100] for j in range(1,9) if p['lotItemNum%02d'%j]>0]
            add[str(l)]=row; r['from']='ItemLotParam (game.json lacks it)'
        if row is None: r['unresolved']='no lot row anywhere'; return r
        r['items']=[]
        for c,i,n,w in row:
            if c==15: r['items'].append(dict(kind='nothing',weight=w)); continue
            k=KIND.get(c); it=items.get(k,{}).get(str(i)) if k else None
            e=dict(kind=k or 'category%d'%c,id=i,n=n,weight=w,name=it['name'] if it else None)
            if not it: e['unresolved']='no %s row %d in game.json'%(k,i); e['name_in_remake_text']=RT.get(k,{}).get(i); r.setdefault('unresolved_items',[]).append([k,i,e['name_in_remake_text']])
            r['items'].append(e)
        p=LP.get(l,{})
        if p.get('eventId',0)>0: r['taken_flag']=p['eventId']
        if p.get('hostOnlyItemNum',0)>0: r['host_only']=[p['hostOnlyItemCate'],p['hostOnlyItemId'],p['hostOnlyItemNum']]
        return r
    out={'treasure':[],'people':[],'drops':[],'bp':[]}
    for t in M['treasure']: out['treasure'].append(dict(part=t['part'],ent=t['ent'],lots=[res(l,'map treasure') for l in t['lots']]))
    if os.path.exists(OUT+'people.json'):
        for e,p in json.load(open(OUT+'people.json',encoding='utf8')).items(): out['people'].append(dict(ent=int(e),name=p['name'],lots=[res(x['lot'],'person loot') for x in p['loot']]))
    seen=set()
    for e in M['enemies']:
        r=NP.get(e['npc'])
        if not r or e['npc'] in seen or e['n'].startswith('c0000'): continue
        seen.add(e['npc']); L=[r['itemLotId_%d'%k] for k in range(1,7) if r.get('itemLotId_%d'%k,0)>0]
        if L: out['drops'].append(dict(npc=e['npc'],part=e['n'],lots=[res(l,'drop') for l in L]))
    F=lv+'_00_00'; E=X.ents(X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F)); TB={}; holders={}; TA=[]
    for n,par,q in E:
        f=fields(q)
        if n.startswith('BP - Treasure'): TB[f.get('14be322c')]=dict(name=n,lots=[f[h] for h in LOTF if f.get(h,-1)>0])
        elif f.get('577fc591') and f.get('16774b52',-1)>0 and re.match(r'o0\d{3}|o4040',n):
            t=X.tr(q); p=X.place(t) if t else None; holders.setdefault(f['577fc591'],[]).append(dict(part=n,ent=f['16774b52'],pos=p['ue_pos_cm'] if p else None,yaw=round(__import__('math').degrees(__import__('math').atan2(p['ue_axis_x'][1],p['ue_axis_x'][0])),1) if p else None))
    for tid,b in TB.items():
        h=holders.get(tid,[]); out['bp'].append(dict(treasure=tid,name=b['name'],held_by=h,lots=[res(l,'remake treasure') for l in b['lots']]))
        for x in h: TA.append(dict(part=x['part'],pos=x['pos'],yaw=x['yaw'],lots=b['lots'],ent=x['ent'],bp_treasure=tid))
    allr=[r for g in out.values() for x in g for r in x['lots']]
    bad=[(r['src'],r['lot'],r.get('unresolved') or r.get('unresolved_items')) for r in allr if r.get('unresolved') or r.get('unresolved_items')]
    out['summary']=dict(lots=len(allr),resolved=len(allr)-len(bad),unresolved=bad,from_param_only=sorted(add),treasures=len(M['treasure']),bp_treasures=len(TB),bp_without_holder=[t for t in TB if t not in holders])
    json.dump(out,open(OUT+'items.json','w',encoding='utf8'),ensure_ascii=False,indent=1); json.dump(TA,open(OUT+'treasure_add.json','w'),indent=0); json.dump(add,open(OUT+'lots_add.json','w'),separators=(',',':'))
    print(lv,KEY,out['summary']); [print('  BP',b['treasure'],b['name'],[x['ent'] for x in b['held_by']],[(i['name'],i['n']) for r in b['lots'] for i in r.get('items',[])]) for b in out['bp']]
    return out
if __name__=='__main__':
    for lv in sys.argv[1:] or ['m04_00','m04_01','m04_02']: one(lv)
