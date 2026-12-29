import json; R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
c=json.load(open(R+'export_bol/corpse/corpses.json')); b=json.load(open(R+'export_bol/body/bodies.json')); O={'maps':{},'rar':{}}
for m in('Boletaria','Tutorial','Nexus'):
    t=[]; B=[]
    for e in c[m]:
        v=e.get('event'); o=lambda k:(v or {}).get(k+'_after',e.get(k)) or [0,0,35]
        t.append(dict(ent=e['ent'],mesh='' if v else (e['mesh'] or ''),pos=e['pos'],rot=e['rot'],glow=o('glow_offset'),use=o('use_offset') if e['mesh'] else [0,0,5],rar=e.get('loot_level',max(e.get('rarity') or [1])),body=1 if e['mesh'] else 0))
        for l,r in zip(e['lots'],e.get('rarity') or []): O['rar'][str(l)]=r
    def far(p,q): return sum((a-z)**2 for a,z in zip(p,q))**.5>30
    for e in c['others'].get(m,[]): B.append(dict(mesh=e['mesh'],pos=e['pos'],ax=e['axis_x'],ay=e['axis_y'],az=e['axis_z'],s=[1,1,1]))
    L=b['levels'].get(m,dict(place=[],hide=[])); B+=L['place']; O['maps'][m]=dict(treasure=t,place=B,hide=L['hide'])
for r in json.load(open(R+'export_bol/data/ItemLotParam.json',encoding='utf8')): O['rar'].setdefault(str(r['id']),r['lotItem_Rarity'])
try: O['maps']['TutorialDragon']=json.load(open(D+'bodies.json'))['maps']['TutorialDragon']
except (OSError,KeyError): pass
json.dump(O,open(D+'bodies.json','w'),separators=(',',':'))
e=json.load(open(D+'ev.json',encoding='utf8'))
for o in e['levels']['Boletaria']['obj']:
    if o['id'] in(10240,10241): o['n']='o0500_daughter' if o['id']==10240 else 'o0500_wife'
json.dump(e,open(D+'ev.json','w',encoding='utf8'),ensure_ascii=False,separators=(',',':')); print({m:(len(v['treasure']),len(v['place']),len(v['hide'])) for m,v in O['maps'].items()},len(O['rar']))
