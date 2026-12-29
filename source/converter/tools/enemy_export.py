import sys,os,re,json,glob,csv,io; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cmsh, cgpr, bol_convert, char_skel as K, char_anim as A, char_mesh as C, char_export as X, char_tex as TX
from multiprocessing import Pool
from PIL import Image
R='E:/DemonsSouls/data/'; OUT='E:/DemonsSouls/source/nexus_ue/export_bol/enemy/'; SCR=R+'other/scripts/cp11/characters/_cmn/'
CH={'c2000':dict(s='c2000_dregling_v01',wb={'broken':'sword'},mask={'c2000_mask':(2,'order'),'c2000_pads':(3,'order')},also=['c2000_dregling_merchant']),
 'c2010':dict(s='c2010_boletariasoldier_v01',wb={'shield':'l_weapon','':'r_weapon'},mask=dict(c2010_sword=(0,'sure'),c2010_bowgun=(1,'sure'),c2010_spear=(2,'sure'),c2010_axe=(3,'sure'),c2010_halberd=(4,'sure'),c2010_shield=(5,'sure'),c2010_helmet_visor=(6,'order'),c2010_helmet=(7,'order'),c2010_helmet_brim=(8,'order'),c2010_leather_helmet=(9,'order'))),
 'c2020':dict(s='c2020_boletariaknight_blueeyes',wb={'shield':'seeld','':'sword'},mask=dict(c2020_sword=(0,'sure'),c2020_claymore=(1,'sure'),c2020_spear=(2,'sure'),c2020_shield=(3,'sure'),c2020_helmet_deco=(4,'order')),also=['c2020_boletariaknight_redeyes']),
 'c5000':dict(s='c5000_phalanxhoplite'),'c5001':dict(s='c5001_phalanx'),'c3110':dict(s='c3110_chrystallizard'),'c5120':dict(s='c5120_bluedragon'),'c5130':dict(s='c5130_reddragon'),
 'c5010':dict(s=None,own='c5010_towerknight',parts=['c5010_towerknight','c5010_towerknight_dynamic_parts','c5010_towerknight_innerskirt_cloth_display','c5010_towerknight_l_bottom_calfarmor_instalod0','c5010_towerknight_l_top_calfarmor_instalod0','c5010_towerknight_r_bottom_calfarmor_instalod0','c5010_towerknight_r_top_calfarmor_instalod0']),
 'c1030':dict(s='c1030_vanguard_tutorial'),
 'c7080':dict(s='c7080_monumental'),'c7130':dict(s='c7130_blacksmithboldwin'),'c7150':dict(s='c7150_maideninblack'),'c4000':dict(s='c4000_kingallant'),'c7230':dict(s='c7230_falsekingallant')}
_steady=X.steady; X.steady=lambda a:_steady(a) if 'lower_root' in X.N and 'upper_root' in X.N else (a['quat'].copy(),a['trans'].copy())
def mname(c): n=c.split('/')[-1].split('.')[0].lower().replace("'",''); X.MATS[n]=c; return n
X.mname=mname
def build_anim(path,keep,name,a):
    g=X.GLB(); nodes,ix=X.skel_nodes(keep); b=next((i for i in keep if X.N[i].endswith('pelvis')),keep[min(1,len(keep)-1)]); p=K.world(K.mats(X.SK['scale'],X.SK['quat'],X.SK['trans']),X.PAR)[b,:3,3]
    pos=(p+np.array([[0,0,0],[.001,0,0],[0,.001,0]])).astype('<f4'); jt=np.zeros((3,4),'<u2'); jt[:,0]=ix[b]
    at={'POSITION':g.add(pos,5126,'VEC3',34962,True),'JOINTS_0':g.add(jt,5123,'VEC4',34962),'WEIGHTS_0':g.add(np.tile([1.,0,0,0],(3,1)).astype('<f4'),5126,'VEC4',34962)}
    sk=X.skin(g,keep); nodes.append({'name':'anim_marker','mesh':0,'skin':0})
    g.save({'scenes':[{'nodes':[0,len(nodes)-1]}],'nodes':nodes,'meshes':[{'name':'anim_marker','primitives':[{'attributes':at,'indices':g.add(np.arange(3,dtype='<u4'),5125,'SCALAR',34963)}]}],'skins':[sk],'animations':[X.anim(g,a,keep,ix,name)]},path)
def script(n):
    b=open(SCR+n+'.cgpr','rb').read(); c,e,_=cgpr.entities(b); out=[]
    for i,(nm,fl,ix,par) in enumerate(e):
        k=par; top=nm
        while k>0: top=e[k][0]; k=e[k][3]
        for j in ix:
            for x in re.findall(rb'\$/[ -~]*?\.cmdl',b[c[j][1]:c[j][1]+c[j][2]]):
                x=x.decode()
                if 'debug' not in x and not (top!=nm and i and 'cmdl' not in x): out.append((top if i else 'body',x))
    return out
def slotfix(sl,subs):
    o={}
    for n in subs:
        k=[n] if n in sl else [x for x in sl if x.endswith(n)]
        if not k: k=[x for x in sl if n[:24] in x]
        o[n]=sl[k[0]] if k else '$/unknown/'+re.sub(r'_mat\d*$','',n.split('_geo_')[-1]).lower()+'.cmat'
    return o
def borrow(o,f):
    g={re.sub(r'\d+$','',k):v for x in glob.glob(os.path.dirname(f)+'/*.cmdl') for k,v in C.slots(x).items()}
    return {k:(g.get(re.sub(r'\d+$','',k),v) if 'unknown' in v else v) for k,v in o.items()}
def resolve(p): return R+'models/'+p[2:].replace('/****/','/_cmn/')
def alt(f):
    if os.path.exists(f): return f
    g=glob.glob(f[:-5]+'*.cmsh'); return g[0] if g else f
def mat_files(MATS,out):
    L=set(); mt={}
    for n,c in MATS.items():
        f=R+'materials/'+c[2:].replace('/****/','/_cmn/'); b=open(f,'rb').read() if os.path.exists(f) else b''
        mt[n]={'cmat':c,'found':bool(b),'tex':[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]}; L|=set(mt[n]['tex'])
    return mt,L
def tex(a):
    p,out=a; f=R+'textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'; n=os.path.basename(f)[:-4]
    if os.path.exists(out+'tex/'+n+'.png'):
        im=Image.open(out+'tex/'+n+'.png'); return p,n,im.size,None
    try:
        b=bytearray(open(f,'rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128])
        im=Image.open(io.BytesIO(bytes(b))); im.load()
        if im.mode not in('RGB','RGBA','L'): im=im.convert('RGB')
        if im.mode=='RGBA' and im.getextrema()[3]==(255,255): im=im.convert('RGB')
        im.save(out+'tex/'+n+'.png',compress_level=1); return p,n,im.size,None
    except Exception as e: return p,n,None,repr(e)[:90]
def names(ch):
    g={}; s={}
    for r in csv.DictReader(open(R+'other/misc/animationnamemappings/animationimportdefinitions.csv',encoding='utf-8-sig')):
        c=int(r['Category'] or 0); v=(r['Name'],r['Loop']=='TRUE')
        if r['Character']==ch: s[c,int(r['ID'])]=v
        elif not r['Character']: g.setdefault((c,int(r['ID'])),v)
    return {**g,**s}
def clips(ch,folder):
    nm=names(ch); L=[]; skip=[]
    for f in sorted(glob.glob(R+'animations/characters/'+folder+'/animation/_cmn/a??_????.cani')):
        c,i=int(os.path.basename(f)[1:3]),int(os.path.basename(f)[4:8]); n,lp=nm.get((c,i)) or ((nm[0,i][0]+'_a%02d'%c,nm[0,i][1]) if (0,i) in nm else ('Clip%04d'%i,False))
        if n.startswith('_UNUSED'): skip.append('%02d_%04d %s'%(c,i,n)); continue
        L.append((c,i,n,lp,f))
    return L,skip
def run(ch):
    cf=CH[ch]; folder=os.path.basename(glob.glob(R+'animations/characters/'+ch+'_*')[0]); out=OUT+ch+'/'; os.makedirs(out+'anim',exist_ok=True); os.makedirs(out+'tex',exist_ok=True)
    SK=K.load(glob.glob(R+'animations/characters/'+folder+'/_cmn/*.cskl')[0]); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1; X.IB=IB; X.MATS.clear(); X.SCALED.clear(); N=SK['name']
    if cf['s']: P=script(cf['s'])
    else: P=[('body','$/characters/%s/****/%s.cmdl'%(cf['own'],p)) for p in cf['parts']]
    for a in cf.get('also',[]): P+=[(('alt_' if k=='body' else '')+k,p) for k,p in script(a) if p not in [q for _,q in P]]
    if ch=='c5010': P.append(('spear','$/characters/c5010_towerknight/****/c5010_towerknight_spear.cmdl'))
    if ch=='c5000': P.append(('spear','$/characters/c5000_phalanxhoplite/****/c5000_phalanxhoplitespear.cmdl'))
    S=[];W=[]; warn=[]
    for k,p in dict.fromkeys(P):
        f=alt(resolve(p)[:-5]+'.cmsh')
        try: m=C.read(f)
        except Exception as e: warn.append('%s: %r'%(p,e)); continue
        q=resolve(p); q=q if os.path.exists(q) else (glob.glob(q[:-5]+'*.cmdl') or [''])[0]
        if not q: q=resolve('$/characters/%s/****/%s.cmdl'%(folder,folder))
        sl=slotfix(C.slots(q),[x[0] for x in m['subs']]); sl=borrow(sl,f); un=[a for a,b in sl.items() if 'unknown' in b]
        if un: warn.append('material not found: %s %s'%(os.path.basename(f),un))
        (S if 'bi' in m else W).append((k,os.path.basename(f)[:-5],m,sl))
    none=lambda m:np.zeros(len(m['pos']),bool)
    used=set()
    for _,_,m,_ in S: used|=set(np.unique(m['bi'][m['bw']>0]).tolist())
    for n in ['sword','seeld','l_weapon','r_weapon','l_hand','r_hand','head','l_foot','r_foot']+[x for x in N if re.search('weapon|_head$|_hand$|_foot$|mouth|jaw|spine|pelvis',x) and 'psd' not in x]:
        if n in N: used.add(N.index(n))
    for i in list(used):
        while SK['parent'][i]>=0: i=SK['parent'][i]; used.add(i)
    keep=sorted(used); parts=[]; mk=cf.get('mask',{})
    body=[x for x in S if x[0]=='body']; groups={}
    for x in S:
        if x[0]!='body': groups.setdefault((x[0],x[1]),[]).append(x)
    X.build(out+'mesh.glb',[(b,m,sl,none(m)) for _,b,m,sl in body],keep); parts.append(dict(file='mesh.glb',always=True,models=[x[1] for x in body]))
    for (k,b),v in groups.items():
        X.build(out+'part_'+b+'.glb',[(b,m,sl,none(m)) for _,b,m,sl in v],keep); parts.append(dict(file='part_'+b+'.glb',entity=k,skinned=True,mask=mk.get(k,(None,''))[0],mask_source=mk.get(k,(None,''))[1]))
    for k,b,m,sl in W:
        bone=None
        for a,q in cf.get('wb',{}).items():
            if a in b: bone=q; break
        if k=='spear': bone=None
        bol_convert.glb(m,{a:X.mname(q) for a,q in sl.items()},out+'wp_'+b+'.glb'); parts.append(dict(file='wp_'+b+'.glb',entity=k,skinned=False,bone=bone,mask=mk.get(k,(None,''))[0],mask_source=mk.get(k,(None,''))[1]))
    L,skip=clips(ch,folder); info=[]; fail=[]; root=next((N.index(x) for x in('bone_root','master') if x in N),0)
    for c,i,n,lp,f in L:
        try:
            a=A.load(f)
            if a['quat'].shape[1]!=SK['n']: raise A.Unknown('tracks %d bones %d'%(a['quat'].shape[1],SK['n']))
            key='a%02d_%04d_%s'%(c,i,n); build_anim(out+'anim/'+key+'.glb',keep,key,a)
        except Exception as e: fail.append((os.path.basename(f),repr(e)[:90])); continue
        t=a['trans'][:,root]; d=t[-1]-t[0]; q=K.qmat(a['quat'][[0,-1],root]); r=q[1]@q[0].T
        info.append(dict(name=key,source=f,loop=lp,frames=a['n'],fps=a['fps'],seconds=round((a['n']-1)/a['fps'],4),root_move=d.round(4).tolist(),root_distance=round(float(np.hypot(d[0],d[2])),4),root_turn_deg=round(float(np.degrees(np.arctan2(r[0,2],r[2,2]))),1)))
    json.dump(dict(note='metres, Y up, faces -Z; root motion in bone '+N[root],skipped_unused=skip,failed=fail,clips=info),open(out+'clips.json','w'),indent=1)
    json.dump(dict(skeleton=folder,bones=[N[i] for i in keep],parts=parts,warnings=warn),open(out+'parts.json','w'),indent=1)
    mt,T=mat_files(X.MATS,out); bad=[]; Rr={}
    for x in (map(tex,[(t,out) for t in sorted(T)])):
        Rr[x[0]]=x
        if x[3]: bad.append((x[1],x[3]))
    for v in mt.values(): v['tex']=[{'ctxr':t,'png':'tex/'+Rr[t][1]+'.png' if Rr[t][2] else None,'role':TX.role(Rr[t][1]),'size':Rr[t][2]} for t in v['tex']]
    json.dump(mt,open(out+'materials.json','w'),indent=1)
    return '%s bones %d/%d parts %d clips %d skipped %d failed %s | materials %s | textures %d bad %s | scaled bones in %d clips | warnings %s'%(ch,len(keep),SK['n'],len(parts),len(info),len(skip),fail[:6],'no colour: %s of %d'%([k for k,v in mt.items() if not any(t['role']=='color' for t in v['tex'])],len(mt)),len(T),bad[:6],len(X.SCALED),warn)
def safe(c):
    try: return run(c)
    except Exception:
        import traceback; return c+' FAILED '+traceback.format_exc()[-900:]
if __name__=='__main__':
    with Pool(4) as p:
        for r in p.imap(safe,sys.argv[1:] or list(CH),1): print(r,flush=True)
