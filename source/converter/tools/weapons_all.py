import sys,os,json,re,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cmsh, char_mesh as C, char_export as X, bol_convert, item_tex as T
from multiprocessing.dummy import Pool
O='E:/DemonsSouls/source/nexus_ue/export_bol/weapon/'; M=C.M; os.makedirs(O+'tex',exist_ok=True); _sl=C.slots; rep=[]
def slots(c,f):
    d=_sl(c)
    for n,*_ in cmsh.read(f)['subs']:
        if n not in d:
            k=[x for x in d if x.endswith(n)]
            if len(k)==1: d[n]=d[k[0]]
            else: rep.append((os.path.basename(c),'SLOT NOT FOUND',n,list(d)))
    return d
g=json.load(open('E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['wep']; used=sorted({w['model'] for w in g.values()}); X.MATS.clear(); own={}
for w in used:
    D=sorted(glob.glob(M+'weapons/wp_a_%04d_*'%w)); ok=False
    for d in D:
        k=os.path.basename(d); c=d.replace('\\','/')+'/_cmn/'+k+'.cmdl'; n=re.sub(r"[^\w]",'',k)
        if not os.path.exists(c):
            l=sorted(glob.glob(d+'/_cmn/*.cmdl'),key=len); 
            if not l: continue
            c=l[0].replace('\\','/')
        f=c[:-5]+'_instalod0.cmsh'; f=next((x for x in (f,c[:-5]+'_lod0.cmsh') if os.path.exists(x)),c[:-5]+'.cmsh')
        try:
            b0=set(X.MATS); m=cmsh.read(f); bol_convert.glb(m,{a:X.mname(v) for a,v in slots(c,f).items()},O+n+'.glb'); own[n]=[X.mname(v) for v in slots(c,f).values()]; ok=True; rep.append((n,len(m['idx'])//3))
        except Exception as e: rep.append((k,'FAIL',repr(e)[:120]))
    if not ok: rep.append((w,'NO MODEL',[x['name'] for x in g.values() if x['model']==w][:3],D))
T.E=O; mt={}; use=('color','normal','roughness','alpha')
for n,c in X.MATS.items():
    f='E:/DemonsSouls/data/materials/'+c[2:].replace('/****/','/_cmn/'); f=f if os.path.exists(f) else f.replace('/materials/_cmn/','/textures/materials/_cmn/'); b=open(f,'rb').read() if os.path.exists(f) else b''; mt[n]={'cmat':c,'found':bool(b),'tex':[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]}
L=sorted({t for v in mt.values() for t in v['tex'] if T.role(t.split('/')[-1][:-5]) in use})
def one(c):
    n=c.split('/')[-1][:-5]
    if os.path.exists(O+'tex/'+n+'.png'): return c,n,(1,1),None,None
    return T.one(c)
with Pool(5) as p: R={x[0]:x for x in p.map(one,L)}
for v in mt.values():
    v['tex']=[{'ctxr':c,'png':'tex/'+R[c][1]+'.png','role':T.role(R[c][1])} for c in v['tex'] if c in R and R[c][2]]
    if sum(t['role']=='color' for t in v['tex'])>1:
        for t in v['tex']:
            if t['png'].endswith('_rgb.png'): t['role']='masks'
json.dump(mt,open(O+'materials.json','w'),indent=1); json.dump(own,open(O+'own.json','w'),indent=1)
for r in rep:
    if len(r)>2: print(*r)
print('models',len(own),'materials',len(mt),'not found',[k for k,v in mt.items() if not v['found']],'no colour',[k for k,v in mt.items() if not any(t['role']=='color' for t in v['tex'])],'textures',len(R),'failed',[x[1:] for x in R.values() if x[4]])
