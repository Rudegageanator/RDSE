import sys,json
STAT=["Vitality","Intelligence","Endurance","Strength","Dexterity","Magic","Faith","Luck"]
import re
BAD=('UNUSED','DUMMY','MENU','(FOR','TEST','DO NOT','DELETE','SAMPLE','NOT USED','DLC')
def real(d,key='name'):
    n=(d.get(key) or '').strip(); u=n.upper()
    return bool(n) and n not in ('?','-') and not any(b in u for b in BAD)
def base(n):
    return re.sub(r'\s*\+\d+$','',n).strip()
def main(src,out,icons=None):
    g=json.load(open(src,encoding='utf8')); C=[]
    ID2FILE={}
    if icons:
        import os
        I=json.load(open(icons,encoding='utf8'))
        for tb in I.values():
            for i,rec in tb.items():
                f=rec.get('file')
                if f: ID2FILE[str(i)]='icons/'+os.path.basename(f)
    def ic(k): return ID2FILE.get(str(k))
    def nm(table,i):
        d=g.get(table,{}).get(str(i)) or g.get(table,{}).get(i); return d.get('name') if d and real(d) else None
    def gearname(i):
        return nm('wep',i) or nm('arm',i) or nm('goods',i) or nm('ring',i)
    SLOTLBL={'equip_Wep_Right':'Right hand','equip_Subwep_Right':'Right hand 2','equip_Wep_Left':'Left hand','equip_Subwep_Left':'Left hand 2','equip_Helm':'Head','equip_Armer':'Body','equip_Gaunt':'Hands','equip_Leg':'Legs','equip_Bolt':'Ammo','equip_Accessory01':'Ring','equip_Accessory02':'Ring'}
    for c in g.get('classes',[]):
        st=c.get('stat',[]); gear=[]
        for slot,lbl in SLOTLBL.items():
            v=c.get('gear',{}).get(slot)
            if v and v>0:
                n=gearname(v)
                if n: gear.append([lbl,n])
        C.append(dict(name=c.get('name',''),soul=c.get('soul',0),stats=dict(zip(STAT,st)),gear=gear,icon=ic(c.get('gear',{}).get('equip_Helm')) or ic(c.get('gear',{}).get('equip_Wep_Right')),
            level=sum(st)-80 if st else 0))
    def weps():
        seen={}; 
        for k,w in g.get('wep',{}).items():
            if not real(w): continue
            n=base(w['name'])
            if n in seen or w.get('phys',0)==0 and w.get('mag',0)==0 and w.get('fire',0)==0: continue
            seen[n]=1; yield dict(name=n,kind={0:'Dagger',1:'Sword',2:'Thrusting Sword',3:'Curved Sword',4:'Axe',5:'Hammer',6:'Spear',7:'Polearm',8:'Catalyst',9:'Fist',10:'Bow',11:'Crossbow',12:'Shield',13:'Arrow',14:'Bolt'}.get(w.get('cat'),'Weapon'),wt=w.get('wt'),phys=w.get('phys'),mag=w.get('mag'),fire=w.get('fire'),dur=w.get('dur'),guard=w.get('guard'),poise=w.get('poise'),need=dict(Str=w.get('st'),Dex=w.get('rD'),Mag=w.get('rM'),Faith=w.get('rS')),icon=ic(k))
    def arms():
        seen={}
        for k,a in g.get('arm',{}).items():
            if (a.get('slot',0) or 0)>=4: continue
            nm=base(a['name'])
            if not real(a) or nm in seen: continue
            seen[nm]=1; yield dict(name=nm,kind=['Helm','Chest','Gauntlets','Leggings'][a.get('slot',0)],wt=a.get('wt'),phys=a.get('phys'),mag=a.get('mag'),fire=a.get('fire'),slash=a.get('slash'),blow=a.get('blow'),thrust=a.get('thrust'),poison=a.get('poison'),bleed=a.get('bleed'),icon=ic(k))
    def rings():
        seen={}
        for k,r in g.get('ring',{}).items():
            if not real(r): continue
            nm=base(r['name'])
            if nm in seen: continue
            seen[nm]=1; yield dict(name=nm,kind='Ring',wt=r.get('wt'),desc=(r.get('desc') or '').strip(),icon=ic(k))
    def spells():
        for k,m in g.get('magic',{}).items():
            if not real(m): continue
            yield dict(name=m['name'],kind='Magic' if m.get('kind',0)==0 else 'Miracle',slots=m.get('slots'),desc=(m.get('desc') or '').strip(),icon=ic(k))
    def items():
        for k,it in g.get('goods',{}).items():
            if not real(it): continue
            yield dict(name=it['name'],kind='Item',desc=(it.get('desc') or '').strip(),icon=ic(k))
    J=dict(classes=C,items=list(weps())+list(arms())+list(rings())+list(spells())+list(items()),stat_order=STAT)
    json.dump(J,open(out,'w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
    print('classes',len(C),'items',len(J['items']),'%.0f KB'%(__import__('os').path.getsize(out)/1024))
if __name__=='__main__':
    main(sys.argv[1],sys.argv[2],sys.argv[3] if len(sys.argv)>3 else None)
