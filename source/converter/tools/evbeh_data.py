import sys,os,json,struct; T=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,T)
from tae_data import tae
D='E:/DemonsSouls/source/nexus_ue/export_bol/data/'; LIVE='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'; OB='E:/DemonsSouls/data/other/cp11demonssouls/dvdroot/obj/'
L=lambda n:json.load(open(D+n+'.json',encoding='utf-8'))
ATK=dict(phys='atkPhys',mag='atkMag',fire='atkFire',stam='atkStam',lvl='dmgLevel',poise='atkSuperArmor',rad='hit0_Radius',d1='hit0_DmyPoly1',d2='hit0_DmyPoly2',cp='atkPhysCorrection',cm='atkMagCorrection',cf='atkFireCorrection',cs='atkStamCorrection',push='knockbackVellocity',rep='guardAtkRate',crep='guardAtkRateCorrection',rdef='guardBreakRate',csa='atkSuperArmorCorrection')
BU=dict(atk='atkId_Bullet',life='life',dist='dist',gi='gravityInRange',go='gravityOutRange',v0='initVellocity',vm='maxVellocity',r='hitRadius',n='numShoot',next='HitBulletID')
pk=lambda r,m:{k:(round(r[v],4) if isinstance(r[v],float) else r[v]) for k,v in m.items()}
AN={r['id']:r for r in L('AtkParam_Npc')}; BL={r['id']:r for r in L('Bullet')}; G=json.load(open(LIVE+'game.json',encoding='utf-8'))
beh={r['id']:[r['refType'],r['atkParamId'],r['bulletParamId']] for r in L('BehaviorParam') if r['variationId']==0 and r['ezStateBehaviorType_old']==0}
atks=set(); buls=set(); todo=[b for f,a,b in beh.values() if f==1]
atks|={a for f,a,b in beh.values() if f==0}
while todo:
    x=todo.pop()
    if x in buls or x not in BL: continue
    buls.add(x); atks.add(BL[x]['atkId_Bullet']); todo.append(BL[x]['HitBulletID'])
out={'beh':beh,'atk':{},'bullet':{},'objshot':{}}
for a in sorted(atks):
    if a in AN and str(a) not in G['atk']:
        q=AN[a]; v=pk(q,ATK); v['h']=[[q['hit%d_Radius'%n],q['hit%d_DmyPoly1'%n],q['hit%d_DmyPoly2'%n]] for n in range(4) if q['hit%d_Radius'%n]>0 and q['hit%d_DmyPoly1'%n]>=0]; out['atk'][a]=v
for b in sorted(buls):
    if str(b) not in G['bullet']: out['bullet'][b]=pk(BL[b],BU)
def bndb(b):
    fm,n=struct.unpack_from('<I',b,12)[0],struct.unpack_from('<I',b,0x10)[0]; st=24 if fm&4 else 20; o={}
    for i in range(n):
        _,sz,off,_,no=struct.unpack_from('<5I',b,0x20+i*st); o[b[no:b.index(b'\0',no)].decode('shift_jis').replace('/','\\').split('\\')[-1]]=b[off:off+sz]
    return o
def shots(b):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); o={}
    for k,p in tae(b).items():
        n=u('I',p)[0]; e=u('Q',p+16)[0]; s=[]
        for i in range(n):
            a,c,d=u('QQQ',e+i*32); ty,q=u('QQ',d)
            if ty==3 and q+8<=len(b):
                bh,dm=u('2i',q)
                if bh>0 and bh in beh: s.append([round(u('f',a)[0],3),bh,dm&0xffff])
        if s: o[k]=sorted(s)
    return o
for f in sorted(os.listdir(OB)):
    if not f.endswith('.objbnd'): continue
    try:
        d=bndb(open(OB+f,'rb').read()); m=f[:-7]
        if m+'.anibnd' not in d: continue
        for k,v in bndb(d[m+'.anibnd']).items():
            if k.endswith('.tae'):
                s=shots(v)
                if s: out['objshot'][m]=s
    except Exception as x: print('skip',f,x)
json.dump(out,open(LIVE+'evbeh.json','w',encoding='utf-8',newline='\n'),ensure_ascii=False,separators=(',',':'))
print('evbeh.json beh',len(beh),'atk new',sorted(out['atk']),'bullet new',sorted(out['bullet']),'things that shoot',len(out['objshot']))
for i in (5006,10161,10320,10330,10340,10160,10170,10130,5200,1011): print(' ',i,beh.get(i), 'atk in game.json' if str(i) in G['atk'] else '')
for m in ('o3600','o4080'): print(' ',m,out['objshot'].get(m))
