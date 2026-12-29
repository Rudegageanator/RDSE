import sys,os,re,json,math,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
import cgpr, struct
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; C=R+'NexusUE/Content/Ds/corpse/'
F='E:/DemonsSouls/data/other/scripts/worlds/m08_02_00_00/_cmn/m08_02_00_00_legacy_instances.cgpr'
TM=bytes.fromhex('bbab82ad30')
def tr(q): i=q.find(TM); return [v for v in struct.unpack_from('<12f',q,i+5)] if i>=0 else None
deg=lambda a,b: math.degrees(math.atan2(a,b))
def rotator(x,y):
    p,w=deg(x[2],math.hypot(x[0],x[1])),deg(x[1],x[0]); c,s=math.cos(math.radians(w)),math.sin(math.radians(w)); z=[x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]]; return [round(p,3),round(w,3),round(deg(z[0]*-s+z[1]*c,y[0]*-s+y[1]*c),3)]
def axes(r):
    p,w,l=[math.radians(v) for v in r]; sp,cp,sy,cy,sr,cr=math.sin(p),math.cos(p),math.sin(w),math.cos(w),math.sin(l),math.cos(l); return [[cp*cy,cp*sy,sp],[sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp],[-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp]]
V=lambda a:[a[0],a[2],a[1]]
b=open(F,'rb').read(); c,E,_=cgpr.entities(b); E=[(n,par,b''.join(b[c[i][1]:c[i][1]+c[i][2]] for i in ix)) for n,fl,ix,par in E]
found={}
for i,(n,par,q) in enumerate(E):
    if par>=0 or not re.match(r'o050\d_\d{4}$',n): continue
    t=tr(q); k=next((x for x in E if x[1]==i and x[0]=='generic_dead_body'),None)
    if not t or not k: print('no transform or body',n); continue
    md=re.search(rb'/([a-z0-9_]+)\.cmdl',k[2]).group(1).decode(); cl=re.search(rb'/a00_(\d{4})\.cani',k[2]).group(1).decode()
    md=re.sub(r'^o0500_','',md); x,y,z=V(t[0:3]),V(t[6:9]),V(t[3:6])
    found[n]=dict(mesh='/Game/Ds/corpse/SM_%s_%s'%(md,cl),pos=[round(v*100,2) for v in V(t[9:12])],rot=rotator(x,y),ax=x,ay=y,az=z)
Bo=json.load(open(D+'bodies.json')); G=json.load(open(D+'game.json',encoding='utf8'))
ref={}
for m,v in Bo['maps'].items():
    if m=='TutorialDragon': continue
    for e in v['treasure']:
        if e.get('mesh') and e.get('body'): ref.setdefault(e['mesh'],e)
def turned(r,v,b):
    a=axes(r['rot']); loc=[sum(v[i]*a[k][i] for i in range(3)) for k in range(3)]; return [round(sum(loc[k]*b[k][j] for k in range(3)),2) for j in range(3)]
treasure=[]; place=[]; lost=[]
tre={x['part']:x for x in G['maps']['TutorialDragon']['treasure']}
for n,f in sorted(found.items()):
    have=os.path.exists(C+f['mesh'].split('/')[-1]+'.uasset')
    if not have: lost.append(f['mesh'])
    if n in tre:
        r=ref.get(f['mesh']); B=axes(f['rot'])
        if not r: print('no measured glow for',f['mesh'],'- glow over the middle'); glow,use=[0,0,35],[0,0,5]
        else: glow,use=turned(r,r['glow'],B),turned(r,r['use'],B)
        treasure.append(dict(ent=tre[n]['ent'],mesh=f['mesh'] if have else '',pos=f['pos'],rot=f['rot'],glow=glow,use=use,rar=max(Bo['rar'].get(str(l),1) for l in tre[n]['lots']),body=1 if have else 0))
    elif have: place.append(dict(mesh=f['mesh'],pos=f['pos'],ax=f['ax'],ay=f['ay'],az=f['az'],s=[1,1,1]))
print('bodies',len(found),'with treasure',len(treasure),'only lying there',len(place),'pose meshes the port does not have yet',lost)
if not os.path.exists(D+'bodies.json.before_dragon'): shutil.copy2(D+'bodies.json',D+'bodies.json.before_dragon')
Bo['maps']['TutorialDragon']=dict(treasure=treasure,place=place,hide=[])
json.dump(Bo,open(D+'bodies.json.new','w'),separators=(',',':')); os.replace(D+'bodies.json.new',D+'bodies.json')
for e in treasure: print(e['ent'],e['mesh'].split('/')[-1],e['pos'],e['rot'],e['glow'])
