import sys,os,json,re,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cmsh, char_mesh as C, char_export as X
from multiprocessing.dummy import Pool
O='E:/DemonsSouls/source/nexus_ue/export_bol/hair/'; M=C.M; os.makedirs(O+'tex',exist_ok=True); rep=[]; _sl=C.slots
def slots(c):
    d=_sl(c); f=c[:-5]+'.cmsh'; f=f if os.path.exists(f) else c[:-5]+'_instalod0.cmsh'
    for n,*_ in cmsh.read(f)['subs']:
        if n not in d:
            k=[x for x in d if x.endswith(n)]
            if len(k)==1: d[n]=d[k[0]]
            else: rep.append((os.path.basename(c),'SLOT NOT FOUND',n,list(d)))
    return d
C.slots=slots
b=open(X.OUT+'char_knight.glb','rb').read(); n=struct.unpack_from('<I',b,12)[0]; G=json.loads(b[20:20+n]); base=[G['nodes'][i]['name'] for i in G['skins'][0]['joints']]
def put(out,L):
    try:
        P=X.parts(L); kp=set(X.keepset([P]))|{X.N.index(x) for x in base}; X.build(O+out+'.glb',P,sorted(kp)); rep.append((out,sum(len(m['idx'])//3 for _,m,_,_ in P),len(L),'extra bones',len(kp)-len(base)))
    except Exception as e: rep.append((out,'FAIL',repr(e)[:140]))
for x in sorted(glob.glob(M+'parts/hair/*/_cmn/*.cmdl')):
    q=os.path.basename(x)[:-5]; y=x.replace('\\','/')[len(M):-5]+'.cmsh'
    if os.path.exists(M+y) and 'hairstyle_01' not in q and not q.endswith('hat2'): put(q,[y])
import item_tex as T; T.E=O; mt={}
for n,c in X.MATS.items():
    f='E:/DemonsSouls/data/materials/'+c[2:].replace('/****/','/_cmn/'); b=open(f,'rb').read() if os.path.exists(f) else b''; mt[n]={'cmat':c,'found':bool(b),'tex':[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]}
use=('color','normal','roughness','alpha'); L=sorted({t for v in mt.values() for t in v['tex'] if T.role(t.split('/')[-1][:-5]) in use})
with Pool(6) as p: R={x[0]:x for x in p.map(T.one,L)}
for v in mt.values():
    v['tex']=[{'ctxr':c,'png':'tex/'+R[c][1]+'.png','role':T.role(R[c][1]),'size':R[c][2]} for c in v['tex'] if c in R and R[c][2]]
    if sum(t['role']=='color' for t in v['tex'])>1:
        for t in v['tex']:
            if t['png'].endswith('_rgb.png'): t['role']='masks'
json.dump(mt,open(O+'materials.json','w'),indent=1)
for r in rep: print(*r)
print('materials',len(mt),'not found',[k for k,v in mt.items() if not v['found']],'no colour',[k for k,v in mt.items() if not any(t['role']=='color' for t in v['tex'])]); print('textures',len(R),'failed',[x for x in R.values() if x[4]])
