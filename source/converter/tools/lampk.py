import sys,os,json,glob,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out'); import lt_lights as Q, lt_names
W={'02':'Boletaria','03':'Storms','04':'Latria','05':'Valley','06':'Stonefang'}; H=lambda n:'#%08x'%lt_names.fnv(n)
GI={'#d9c0a09f':1,'#efdac3e0':2,'#77b18fc2':0,1:1,2:2}
def get(C,n,d):
    v=C.get(n,C.get(H(n),d)); return d if v is None else float(v)
KEEP={'Storms':(933,-39329,10683,7500),'Latria':(-58000,-16500,20643,6000)}
kept=[]; o=set(); D=R+'NexusUE/Content/Ds/Data/'; DRY=os.environ.get('DRY')
for f in sorted(glob.glob(R+'export_light/lights_*.json')):
    lev=os.path.basename(f)[7:-5]; p=lev.lstrip('m'); w=W.get(p[:2]) or ('TutorialDragon' if p=='08_02' else 'Tutorial' if p[:2]=='08' else None)
    if not w: continue
    Q.G.setdefault(lev,'worlds/%s_00_00/**/*.cgpr'%lev); live=collections.defaultdict(list)
    for l in open(D+'look_%s.txt'%w,encoding='utf8'):
        if l.startswith('L '): a=l.split(); live[a[23]].append([float(x) for x in a[6:9]]+[float(a[15]),float(a[16])])
    n=collections.Counter(); ex=[]
    for r in Q.rows(lev):
        if r['disabled'] or r['cut'] or not r['t']: continue
        C=r['d'].get('#fd4b7b3d') or {}; gi=GI.get(C.get('GlobalIllumination'),0); fog=get(C,'AffectFog',1)*get(C,'FogMultiplier',1); par=get(C,'AffectParticles',1)*get(C,'ParticleMultiplier',1)*(get(C,'ExcludeEnv',0)==0)
        t=r['t']; q=[t[9]*100,t[11]*100,t[10]*100]; nm=r['name'].replace(' ','_'); hit=[k for k in live.get(nm,[]) if max(abs(k[i]-q[i]) for i in range(3))<1.5]
        n['all']+=1; n['in the port']+=bool(hit); n['only']+=gi==1; n['fog x']+=fog not in(0,1); n['par 0']+=par==0; n['par x']+=par not in(0,1)
        if gi==1 and hit: n['only, shines now']+=1; ex.append((nm,round(hit[0][3]),round(hit[0][4])))
        if w in KEEP and abs(q[2]-KEEP[w][2])<3000 and sum((q[i]-KEEP[w][i])**2 for i in range(3))**.5<KEEP[w][3]:
            if hit and (gi==1 or fog not in(0,1)): kept.append((nm,[round(v) for v in q],gi==1,fog))
            gi=0; fog=min(fog,1)
        if hit and (gi==1 or fog not in(0,1) or par!=1): o.add('%s %s %.1f %.1f %.1f %d %g %g'%(w,nm,*q,gi==1,fog,par))
    print(lev,w,dict(n),sorted(ex,key=lambda e:-e[1])[:6])
import lt_dump as L
FL=collections.defaultdict(list)
for k,f in json.load(open(D+'film.json',encoding='utf8')).items():
    for r in f.get('lamp') or []:
        a=r[2].split()
        if len(a)>23 and len(r)<6: FL[a[23]].append(([float(x) for x in a[6:9]],k))
nf=collections.Counter(); FILES=L.files
for p in sorted(glob.glob('E:/DemonsSouls/data/other/scripts/worlds/**/*everywhere*.cgpr',recursive=True)+glob.glob('E:/DemonsSouls/data/worlds/m0*_00_00/**/*everywhere*.cgpr',recursive=True)):
    L.files=lambda g:[p]; Q.G['x']='x'
    try: rows=Q.rows('x')
    except Exception as e: print('not read',os.path.basename(p),repr(e)[:80]); continue
    finally: L.files=FILES
    for r in rows:
        nm=r['name'].replace(' ','_')
        if nm not in FL or not r['t']: continue
        t=r['t']; q=[t[9]*100,t[11]*100,t[10]*100]; C=r['d'].get('#fd4b7b3d') or {}; gi=GI.get(C.get('GlobalIllumination'),0); fog=get(C,'AffectFog',1)*get(C,'FogMultiplier',1); par=get(C,'AffectParticles',1)*get(C,'ParticleMultiplier',1)*(get(C,'ExcludeEnv',0)==0)
        for b,k in FL[nm]:
            if max(abs(b[i]-q[i]) for i in range(3))<2: nf[k,'found']+=1; nf[k,'par 0']+=par==0; nf[k,'only']+=gi==1; nf[k,'fog x']+=fog not in(0,1); (gi==1 or fog not in(0,1) or par!=1) and o.add('* %s %.1f %.1f %.1f %d %g %g'%(nm,*b,gi==1,fog,par))
print('films',dict(nf)); print('kept as approved',kept)
if not DRY: open(D+'lampk.txt','w',newline='\n').write('\n'.join(sorted(o))+'\n')
print(len(o),'rows'+(' (dry)' if DRY else ''))
if os.environ.get('NEAR'):
    a=os.environ['NEAR'].split(); p=[float(x) for x in a[1:4]]
    for r in sorted(o):
        q=r.split()
        if q[0]==a[0] and sum((float(q[2+i])-p[i])**2 for i in range(3))**.5<float(a[4])*100: print('near:',r)
