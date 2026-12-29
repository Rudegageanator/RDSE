import sys,os,re,json,math,struct,glob,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out')
import lt_dump as L,lt_vol as V,lt_lights as Q, bc6h, cmsh, brk_props as P, bol_scene as S, b12_scene as B
D='E:/DemonsSouls/data/'; SCR=D+'other/scripts/'
WORLDS={'Storms':('m03',['m03_00','m03_01','m03_02','m03_03'],'sky_shrine_01'),'Latria':('m04',['m04_00','m04_01','m04_02'],'sky_tower_01'),
        'Valley':('m05',['m05_00','m05_01','m05_02'],'sky_valley_01'),'Stonefang':('m06',['m06_00','m06_01','m06_02'],None)}
WN=sys.argv[1]; WID,PARTS,SKYP=WORLDS[WN]; PARTS=[p for p in PARTS if glob.glob(D+'lighting/globalillumination/worlds/%s_00_00/**/*.cgpd'%p,recursive=True)]; OUTS=R+'export_light/sky_'+WN+'/'; os.makedirs(OUTS,exist_ok=True)
def ents(f):
    for x in P.tree(f):
        raw=b''.join(c.b[c.o:c.e] for c in x.c); m=re.search(rb'\$/[ -~]*?\.cmdl',raw)
        if m: yield x,m.group(0).decode()
skyfile=SCR+'sky/_cmn/'+SKYP+'.cgpr' if SKYP else SCR+'worlds/m06_00_00_00/_cmn/m06_00_everywhere.cgpr'
dome=None; parts=[]
for x,p in ents(skyfile):
    if 'sky/' not in p: continue
    f=S.res(p,'models'); g,mt,al=B.model(f); t,s=P.xform(x)
    for slot,cm in mt.items():
        c=open(S.res(cm,'materials'),'rb').read(); tx=[q.decode() for q in re.findall(rb'\$/[ -~]*?\.ctxr',c)]; i=c.rfind(b'.ctxr'); n=struct.unpack_from('<I',c,i+5)[0]; k=list(struct.unpack_from('<%df'%(min(n,len(c)-i-9)//4),c,i+9))
        parts.append(dict(ent=x.n,model=p,mesh=g,slot=slot,cmat=cm,tex=tx,k=k[4] if len(k)>4 else None,t=t,s=s))
        if dome is None and re.search(r'/sky_(shrine|tower|stonefang|boletarian)_0\d\.cmat$',cm) and 'background' not in cm and 'moon' not in cm: dome=parts[-1]
assert dome,('no dome in',skyfile)
pic=dome['tex'][0].split('/')[-1][:-5]; K=dome['k']; AX=(dome['t'][0],dome['t'][2])
print(WN,'dome',dome['ent'],dome['cmat'].split('/')[-1],'picture',pic,'nits per 1',K,'axis',AX)
dds=glob.glob(D+'textures_dds/sky/*/textures/_ps5/'+pic+'.dds')[0]; b=open(dds,'rb').read(); h,w=struct.unpack_from('<II',b,12); off=148; mip=4
for i in range(mip): off+=max(4,w>>i)*max(4,h>>i)
W4,H4=w>>mip,h>>mip; T=np.zeros((H4,W4,3),'f4'); o=off
for y in range(H4//4):
    for x in range(W4//4): T[y*4:y*4+4,x*4:x*4+4]=bc6h.block(b[o:o+16]).reshape(4,4,3); o+=16
TEXM=[round(float(v),4) for v in T.reshape(-1,3).mean(0)]; np.save(OUTS+pic+'_mip4.npy',T)
M=cmsh.read(S.res(dome['mesh'],'models')); MP,MU,MI=M['pos'],M['uv0'],M['idx'].reshape(-1,3)
import lt_sky as SK
def nits_dir(yaw,el):
    a,bb=AX; y,e=np.radians(yaw),np.radians(el); d=np.array([np.cos(y)*np.cos(e),np.sin(e),np.sin(y)*np.cos(e)]); q=np.array([d[0]*a+d[2]*bb,d[1],-d[0]*bb+d[2]*a]); uv=SK.ray(MP,MU,MI,q)
    if uv is None: return np.full(3,np.nan)
    return T[int(uv[1]*H4)%H4,int(uv[0]*W4)%W4]*K
el=np.arange(0,90,5); ya=np.arange(-180,180,10); G=np.array([[nits_dir(y,e) for y in ya] for e in el]); wgt=np.cos(np.radians(el))[:,None]*np.ones(len(ya)); ok=~np.isnan(G[...,0])
UPM=(np.nansum(G*wgt[...,None],(0,1))/wgt[ok].sum()) if ok.any() else np.zeros(3)
print('upper half mean at strength 1',UPM.round(1),'directions hit',int(ok.sum()),'of',ok.size)
GL=lambda p:'worlds/%s_00_00/**/*.cgpr'%p
for i,p in enumerate(PARTS):
    V.WORLD[p]=([ 'worlds/%s/**/*.cgpr'%WID] if i==0 else [])+[GL(p)]; Q.G[p]=GL(p)
vs=V.volumes(PARTS[0]); play=[v for v in vs if not v['fl']&1 and not v['fl']&4 and not v['cutscene']]
main=max(play,key=lambda v:v['size'][0]*v['size'][1]*v['size'][2] if v['size'][0]<9e3 else 0) if play else None
SKYI=float(((main['set'].get('SkyProperties') or {}).get('Intensity',1.)) if main and (main['set'].get('SkyProperties') or {}).get('EnableOverride') else 1.)
print('main volume',main['name'] if main else None,'sky intensity',SKYI,'volumes',len(vs))
src=open(R+'out/lt_export.py',encoding='utf8').read()
def sub(a,b_):
    global src
    assert a in src,a; src=src.replace(a,b_)
sub("LEV={'m08_00'","LEV={%s}\n_LEV={'m08_00'"%','.join("%r:(%r,%r,[%r])"%(p,p,GL(p),p+'_00_00') for p in PARTS))
sub("import skydome as SD\n",'')
import skydome as SD0
class SD:
    dome=staticmethod(lambda lev: dict(key=pic,picture=pic,nits=K,axis=AX,mean=TEXM,up=[float(x) for x in UPM]) if lev==PARTS[0] else None); strength=staticmethod(lambda lev: SKYI)
    cloud=staticmethod(lambda lev: SD0.cloud('m02_00' if 'soft' in SUNGOBO() else 'm08_00'))
def SUNGOBO():
    for w in [w for i,p in enumerate(PARTS) for w in [GL(p)]+[sky_glob]*(i==0 and bool(sky_glob))]:
        for f,x,d,q in g2['comps'](w,'Light','Sun'):
            if not x.fl&1: return q.get('GoboTexture') or ''
    return ''
sky_glob='sky/**/%s.cgpr'%SKYP if SKYP else None
sub("+([] if lev!='m02_00' else [q for q in comps('sky/**/*boletarian*.cgpr','Light','Sun')])","+([] if lev!=PARTS[0] or not SKY_GLOB else [q for q in comps(SKY_GLOB,'Light','Sun')])")
sub("+([] if lev!='m02_00' else list(comps('sky/**/*boletarian*.cgpr','IBL','Distant')))","+([] if lev!=PARTS[0] or not SKY_GLOB else list(comps(SKY_GLOB,'IBL','Distant')))")
sub("act=[r for r in rows if not r['disabled'] and not r['cut'] and r['t']]","act=[r for r in rows if not r['disabled'] and not r['cut'] and r['t'] and r['candela'] is not None]; [print('lamp without a constant brightness, left out:',lev,r['name'],r['room']) for r in rows if not r['disabled'] and not r['cut'] and r['t'] and r['candela'] is None]")
sub("open(O+'light.json','w')","open(O+'light_%s.json'%WN,'w')")
g2={'__name__':'lv','SD':SD,'PARTS':PARTS,'SKY_GLOB':sky_glob,'WN':WN}; exec(compile(src,'lt_export_'+WN,'exec'),g2)
J=json.load(open(R+'export_light/light_%s.json'%WN,encoding='utf8'))['levels']
for p in PARTS: print(p,{k:(len(v) if hasattr(v,'__len__') else v) for k,v in J[p].items() if k in('render_volumes','sun','fog_boxes','gi_emissive_boxes','ambient_boxes','probe_files','lights')})
json.dump(dict(world=WN,dome=dict(ent=dome['ent'],cmat=dome['cmat'],picture=pic,nits_per_1=K,axis=AX,texture_mean=TEXM,upper_half_mean=[float(x) for x in UPM],sky_intensity=SKYI),parts=[{k:v for k,v in q.items() if k not in('t','s')} for q in parts]),open(OUTS+'sky.json','w'),indent=1)
_rows=Q.rows; Q.rows=lambda lev:[dict(r,disabled=True) if r['candela'] is None else r for r in _rows(lev)]
os.chdir(R); src=open(R+'tools/look_export.py',encoding='utf8').read()
sub("J=json.load(open('export_light/light.json',encoding='utf8'))['levels']","J=json.load(open('export_light/light_%s.json',encoding='utf8'))['levels']"%WN)
sub("run('Tutorial',['m08_00','m08_01']); run('Boletaria',['m02_00'])","run(%r,%r)"%(WN,PARTS))
i=src.index("        s=D['sun'][0]"); j=src.index("        for b in D['fog_boxes']")
blk=src[i:j].rstrip('\n').split('\n'); src=src[:i]+"        if D['sun'] and 'sky_dome' in D:\n"+''.join('    '+x+'\n' for x in blk)+src[j:]
exec(compile(src,'look_export_'+WN,'exec'),{'__name__':'lv','UPM':UPM})
