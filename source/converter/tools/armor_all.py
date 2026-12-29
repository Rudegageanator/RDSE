import sys,os,json,re,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cmsh, char_mesh as C, char_export as X
from multiprocessing.dummy import Pool
O='E:/DemonsSouls/source/nexus_ue/export_bol/armor/'; M=C.M; os.makedirs(O+'tex',exist_ok=True); rep=[]; _sl=C.slots
def slots(c):
    d=_sl(c); f=c[:-5]+'.cmsh'; f=f if os.path.exists(f) else c[:-5]+'_instalod0.cmsh'
    for n,*_ in cmsh.read(f)['subs']:
        if n not in d:
            k=[x for x in d if x.endswith(n)]
            if len(k)==1: d[n]=d[k[0]]
            else: rep.append((os.path.basename(c),'SLOT NOT FOUND',n,list(d)))
    return d
C.slots=slots
SETS=[(g,n,'%s_%s'%(g,s)) for g in 'mf' for n,s in((0,'0000_barbarian'),(5000,'5000_shaman'),(5010,'5010_wizard'),(6000,'6000_blackleather'),(6010,'6010_leather'),(7000,'7000_chainmail'),(7010,'7010_mirdanscalemail'),(8000,'8000_coatofplate'),(8010,'8010_fluted'),(8020,'8020_brushwood'),(8110,'8110_gloom'),(8130,'8130_saintrobes'))]
SETS+=[('m',7100,'m_7100_venerablesagerobe'),('m',8100,'m_8100_darksilver'),('m',9902,'m_8120_ancientking'),('m',8120,'m_bindedcross'),('f',8120,'f_8120_bindedcross'),('f',7100,'f_7100_oldraggedyrobes'),('f',8100,'f_8100_dullgold'),('f',9901,'f_5000_rogue'),('m',9020,'a_fatofficial'),('f',9020,'am_f_9020_silverbracelet'),('m',9500,'hd_m_9500_monkscollar')]
b=open(X.OUT+'char_knight.glb','rb').read(); n=struct.unpack_from('<I',b,12)[0]; G=json.loads(b[20:20+n]); base=[G['nodes'][i]['name'] for i in G['skins'][0]['joints']]
def put(out,L):
    try:
        P=X.parts(L); kp=set(X.keepset([P]))|{X.N.index(x) for x in base}; X.build(O+out+'.glb',P,sorted(kp)); rep.append((out,sum(len(m['idx'])//3 for _,m,_,_ in P),len(L),'extra bones',len(kp)-len(base)))
    except Exception as e: rep.append((out,'FAIL',repr(e)[:140]))
for g,num,s in SETS:
    D=[x.replace('\\','/') for x in glob.glob(M+'parts/%s*/_cmn/*.cmdl'%s)]; D=sorted(x for x in D if '_og' not in os.path.basename(x)); by={}; D=[x for x in D if not(x.endswith('_simulation.cmdl') and x.replace('_simulation.','_display.') in D)]
    if not D: rep.append((s,'NO FOLDER')); continue
    for x in D:
        q=os.path.basename(x); sl='helm' if q[:3]=='hd_' or 'hatrim' in q else 'arms' if q[:3]=='am_' else 'legs' if q[:3]=='lg_' or 'bootflap' in q else 'body'; y=x[len(M):-5]+'.cmsh'
        if num==9020 and sl not in(('helm',) if g=='m' else ('arms',)): continue
        if os.path.exists(M+y): by.setdefault(sl,[]).append(y)
        else: rep.append((q,'no mesh'))
    if num==9500: by={'helm':sum(by.values(),[])}
    for sl,L in by.items(): put('%s_%04d_%s_%s'%(g,num,re.sub(r'^[amf]+_(f_)?(\d{4}_)?','',s.replace('hd_m_','m_')),sl),L)
for g in 'mf': put('%s_naked'%g,['parts/%s_base/_cmn/%s_%s_base.cmsh'%(g,x,g) for x in('bd','am','lg')]+['parts/heads/_cmn/fc_%s_0000_head.cmsh'%g])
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
for k,h,r in(('cc_m_head','head_01','head_01_rgh_0e9bc74e'),('cc_f_head','head_02','head_02_rgh_00060b02')):
    mt[k]['tex']=[]
    for n,q in((h+'_col','color'),(h+'_nml','normal'),(r,'roughness')):
        x=T.one('$/parts/cc_textures/heads/****/'+n+'.ctxr'); mt[k]['tex'].append({'ctxr':x[0],'png':'tex/'+n+'.png','role':q,'size':x[2]}); print(x)
json.dump(mt,open(O+'materials.json','w'),indent=1)
