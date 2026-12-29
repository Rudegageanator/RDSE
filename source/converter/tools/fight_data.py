import sys,os,json,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd,tae,R
D='E:/DemonsSouls/source/nexus_ue/export_bol/data/'; O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/game.json'
L=lambda n:json.load(open(D+n+'.json',encoding='utf-8')); I=lambda n:{r['id']:r for r in L(n)}
G=json.load(open(O,encoding='utf-8'))
def events(b):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); o={}
    for k,p in tae(b).items():
        n=u('I',p)[0]; e=u('Q',p+16)[0]; ev=[]
        for i in range(n):
            a,c,d=u('QQQ',e+i*32); ty,q=u('QQ',d); ev.append((round(u('f',a)[0],3),round(u('f',c)[0],3),ty,u('8i',q) if q+32<=len(b) else (0,)*8))
        o[k]=ev
    return o
def guards(f):
    out={}
    for k,b in bnd(f).items():
        if not k.endswith('.tae'): continue
        for i,ev in events(b).items():
            w=[[s,e] for s,e,ty,a in ev if ty==0 and a[0]==3]
            if w: out.setdefault(k[:-4],{})[str(i)]=w[0]
    return out
gw=guards(R+'c0000/c0000.anibnd')
for m in G['moves']:
    if m.startswith('c'):
        f=R+'%s/%s.anibnd'%(m,m)
        if os.path.exists(f): gw.update(guards(f))
n=0
for m,clips in gw.items():
    if m not in G['moves']: continue
    for i,w in clips.items():
        G['moves'][m].setdefault(i,{})['guard']=w; n+=1
an,ap=I('AtkParam_Npc'),I('AtkParam_Pc')
for key,src in(('atk',an),('patk',ap)):
    for a,v in G[key].items():
        r=src.get(int(a)) or (ap.get(int(a)) if key=='atk' else None)
        if r: v.update(rep=r['guardAtkRate'],crep=round(r['guardAtkRateCorrection'],4),rdef=r['guardBreakRate'],csa=round(r['atkSuperArmorCorrection'],4))
W=I('EquipParamWeapon')
for k,v in G['wep'].items():
    r=W.get(int(k))
    if r: v.update(rep=r['attackBaseRepel'],grep=r['guardBaseRepel'])
NP=I('NpcParam')
for k,v in G['npc'].items():
    r=NP.get(int(k))
    if r: v['sp']=[r['spEffectID%d'%j] for j in range(5) if r['spEffectID%d'%j]>0]
SP=I('SpEffectParam')
G['sp']={s:dict(fire=SP[s]['fireAttackPower'],mag=SP[s]['magicAttackPower'],phys=SP[s]['physicsAttackPower'],fx=SP[s]['bpFXType'],info=SP[s]['stateInfo']) for s in sorted({s for v in G['npc'].values() for s in v.get('sp',[])}) if s in SP}
BUL=I('Bullet')
for k,v in G['bullet'].items():
    r=BUL.get(int(k)); se=[r['spEffectId%d'%j] for j in range(5) if r and r['spEffectId%d'%j]>0]
    if se: v['se']=se
    else: v.pop('se',None)
def refs(f):
    out={}
    for k,b in bnd(f).items():
        if not k.endswith('.tae'): continue
        fam=int(k[1:3]) if k[0]=='a' and k[1:3].isdigit() else 0
        for i,p in tae(b).items():
            q=struct.unpack_from('<Q',b,p+0x28)[0]
            if q+16<=len(b) and struct.unpack_from('<Q',b,q)[0]==1:
                r=struct.unpack_from('<ii',b,struct.unpack_from('<Q',b,q+8)[0])[1]
                if r: out[str(fam*10000+i)]=r if r>=10000 or fam==0 else fam*10000+r
    return out
G['alias']={}
for m in sorted(G['moves']):
    if m.startswith('c'):
        f=R+'%s/%s.anibnd'%(m,m)
        if os.path.exists(f):
            a=refs(f)
            if a: G['alias'][m]=a
G['alias']['knight']=refs(R+'c0000/c0000.anibnd')
G['alias'].setdefault('c2010',{}).update({'7001':900005,'7030':900026})
json.dump(G,open(O,'w',encoding='utf-8'),ensure_ascii=False,separators=(',',':'))
print('alias',{k:len(v) for k,v in G['alias'].items()},'c5130',G['alias'].get('c5130'),'bullet se',{k:v['se'] for k,v in G['bullet'].items() if 'se' in v});print('guard windows',n,'sp',G['sp'],'c5000 0',G['moves']['c5000'].get('0'),'c2000 9100',G['moves']['c2000'].get('9100'))
