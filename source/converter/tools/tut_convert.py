import sys,os,json,struct,re,hashlib; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import numpy as np, cmsh, cgpr
import tut_scene as scene
OUT='E:/DemonsSouls/source/nexus_ue/export_tut/'; os.makedirs(OUT+'mesh',exist_ok=True)
def nm(p): return re.sub(r'[^a-z0-9_]','_',p.split('/')[-1].rsplit('.',1)[0].lower())
def uniq(p,d):
    n=nm(p); k=n
    if d.get(k,p)!=p: k=n+'_'+hashlib.md5(p.encode()).hexdigest()[:8]
    d[k]=p; return k
def glb(m,slots,path):
    n,t,s=cmsh.frame(m['qut']); tan=np.concatenate([t,-s[:,None]],1).astype('<f4')
    blobs=[]; views=[]; acc=[]; off=0
    def add(a,tgt,ct,ty,mm=False):
        nonlocal off
        d=a.tobytes(); d+=b'\0'*(-len(d)%4); views.append({'buffer':0,'byteOffset':off,'byteLength':len(d),'target':tgt}); blobs.append(d); off+=len(d)
        x={'bufferView':len(views)-1,'componentType':ct,'count':len(a),'type':ty}
        if mm: x['min']=[float(v) for v in a.min(0)]; x['max']=[float(v) for v in a.max(0)]
        acc.append(x); return len(acc)-1
    P=add(m['pos'].astype('<f4'),34962,5126,'VEC3',True); N=add(n.astype('<f4'),34962,5126,'VEC3'); TG=add(tan,34962,5126,'VEC4'); U=add(m['uv0'].astype('<f4'),34962,5126,'VEC2')
    prims=[]; mats=[]; by={}
    for name,a,c,_ in m['subs']: by.setdefault(slots.get(name,'m_default'),[]).append(m['idx'][a:a+c])
    for mat,ix in by.items():
        mats.append({'name':mat}); I=add(np.concatenate(ix).astype('<u4').reshape(-1,1),34963,5125,'SCALAR')
        prims.append({'attributes':{'POSITION':P,'NORMAL':N,'TANGENT':TG,'TEXCOORD_0':U},'indices':I,'material':len(mats)-1})
    base=os.path.basename(path)[:-4]
    j={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'mesh':0,'name':base}],'meshes':[{'name':base,'primitives':prims}],'materials':mats,'buffers':[{'byteLength':off}],'bufferViews':views,'accessors':acc}
    js=json.dumps(j).encode(); js+=b' '*(-len(js)%4); bn=b''.join(blobs)
    open(path,'wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bn)
    return list(by)

def val(s,h):
    i=s.find(bytes.fromhex(h))
    if i<0: return None
    z=s[i+4]; return list(struct.unpack_from('<%df'%(z//4),s,i+5)) if z in(4,8,12,16) else (s[i+5] if z==1 else None)

def objlist_path(r):
    wdir=scene.WDIRS.get(r, scene.W0)
    p=wdir+r+'/_cmn/'+r+'.cgpr'
    return p if os.path.exists(p) else wdir+'_cmn/'+r+'.cgpr'

def objlist_room(r):
    p=objlist_path(r)
    if not os.path.exists(p): return []
    b=open(p,'rb').read(); c,E,o=cgpr.entities(b); out=[]
    for name,fl,ix,par in E:
        ms=[c[i] for i in ix if c[i][0]=='fae88582']
        if not ms: continue
        t,s=None,(1,1,1)
        for i in ix:
            h,p2,z=c[i]
            if h=='c1a69458':
                q=b[p2:p2+z]; k=q.find(scene.T); j=q.find(scene.S)
                if k>=0: t=struct.unpack_from('<12f',q,k+5)
                if j>=0: s=struct.unpack_from('<3f',q,j+5)
        for h,p2,z in ms:
            m=re.search(rb'\$/[ -~]*?\.cmdl',b[p2:p2+z]); out.append((m.group(0).decode() if m else None,t,s,r,name,fl,E[par][0] if par>=0 else ''))
    return out

def others(r):
    p=objlist_path(r)
    if not os.path.exists(p): return [],[],[]
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b); L=[];DC=[];F=[]
    for name,fl,ix,par in E:
        t=None; s=[1,1,1]
        for i in ix:
            h,p2,z=c[i]
            if h=='c1a69458':
                q=b[p2:p2+z]; k=q.find(scene.T); j=q.find(scene.S)
                if k>=0: t=list(struct.unpack_from('<12f',q,k+5))
                if j>=0: s=list(struct.unpack_from('<3f',q,j+5))
        if t is None: continue
        for i in ix:
            h,p2,z=c[i]; q=b[p2:p2+z]
            if h=='cff8d28a': L.append({'n':name,'fl':fl,'kind':{'31efa8ea':'point','9dabaca5':'spot'}.get(q[:4].hex(),q[:4].hex()),'t':t,'col':val(q,'f83cb4e5'),'i':val(q,'4a3284f8'),'range':val(q,'d311813a'),'cone':val(q,'89d23b44'),'rad':val(q,'d6ab3c0b'),'room':r})
            elif h=='4e7910b0':
                m=re.search(rb'\$/[ -~]*?\.cmat',q); DC.append({'n':name,'fl':fl,'mat':m.group(0).decode(),'t':t,'s':s,'room':r}) if m else None
            elif h=='bc448068':
                m=re.search(rb'\$/[ -~]*?\.cprt',q); F.append({'n':name,'fl':fl,'fx':m.group(0).decode(),'t':t,'s':s,'room':r}) if m else None
    return L,DC,F

if __name__=='__main__':
    from leave import thing
    inst=[]; L=[]; DC=[]; F=[]
    for r in scene.ROOMS:
        with thing(r):
         inst+=objlist_room(r); a,b_,c_=others(r); L+=a; DC+=b_; F+=c_
    for er in ('m08_00_00_00_everywhere', 'm08_01_00_00_everywhere'):
        with thing(er):
         wdir = scene.W0 if '08_00' in er else scene.W1
         scene.WDIRS[er] = wdir
         inst+=objlist_room(er); a,b_,c_=others(er); L+=a; DC+=b_; F+=c_
    print('raw instances',len(inst),'lights',len(L),'decals',len(DC),'flames',len(F))

    mn={}; tn={}; gn={}; mats={}; models={}; bad=[]; tris=0; tot=0
    def mat(c):
        q=uniq(c,mn)
        if q not in mats:
            f=scene.res(c,'materials')
            if not os.path.exists(f): mats[q]={'cmat':c,'tex':[],'shader':''}; return q
            b=open(f,'rb').read(); tx=[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]; sh=re.search(rb'/([a-z]+)/([0-9a-f]{8})/\*\*\*\*/bundled',b)
            mats[q]={'cmat':c,'tex':[uniq(t,tn) for t in tx],'shader':sh.group(0).decode()[:14] if sh else ''}
        return q
    for p in dict.fromkeys(x[0] for x in inst if x[0]):
        f=scene.res(p,'models')
        if not os.path.exists(f): bad.append((p,'model file missing')); continue
        g,mt,_=scene.model(f)
        if not g: bad.append((p,'helper, no shape')) if 'collision' not in p else None
        g=g or (_[0] if _ and 'collision' in p else None)
        if not g: continue
        gf=scene.res(g,'models')
        if not os.path.exists(gf): bad.append((p,'mesh file missing: '+g)); continue
        k=uniq(p,gn); slots={s:mat(c) for s,c in mt.items()}
        try: m=cmsh.read(gf)
        except (ValueError,OSError,struct.error) as e:
            alt=re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',gf)
            if alt!=gf and os.path.exists(alt):
                try: m=cmsh.read(alt)
                except (ValueError,OSError,struct.error) as e2: bad.append((p,str(e2)+' (alt)')); continue
            else: bad.append((p,str(e))); continue
        f=OUT+'mesh/'+k+'.glb'; glb(m,slots,f); models[p]=k; t=len(m['idx'])//3; tris+=t; tot+=t*sum(1 for x in inst if x[0]==p)
    out=[{'m':models[x[0]],'t':[float(v) for v in x[1]],'s':[float(v) for v in x[2]],'r':x[3],'fl':x[5],'n':x[4]} for x in inst if x[0] in models and x[1] is not None]
    for d in DC:
        try: d['m']=mat(d['mat'])
        except: pass
    json.dump({'inst':out,'mats':mats,'tex':tn},open(OUT+'scene.json','w')); json.dump({'lights':L,'decals':DC,'fx':F},open(OUT+'others.json','w'))
    print('models',len(models),'pieces',len(out),'materials',len(mats),'textures',len(tn),'| triangles in models',tris,'placed',tot,'| lights',len(L),'decals',len(DC),'flames',len(F)); print('left out',len(bad)); [print('  ',b) for b in bad[:20]]
