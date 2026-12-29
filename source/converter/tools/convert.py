import sys,os,json,struct,re,hashlib; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import numpy as np, cmsh, scene, objlist, cgpr
OUT='E:/DemonsSouls/source/nexus_ue/export/'; os.makedirs(OUT+'mesh',exist_ok=True)
def nm(p): return re.sub(r'[^a-z0-9_]','_',p.split('/')[-1].rsplit('.',1)[0].lower())
def uniq(p,d):
    n=nm(p); k=n
    if d.get(k,p)!=p: k=n+'_'+hashlib.md5(p.encode()).hexdigest()[:6]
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
    prims=[]; mats=[]; seen={}; by={}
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
def others(r):
    b=open(objlist.path(r),'rb').read(); c,E,_=cgpr.entities(b); L=[];DC=[];F=[]
    for name,fl,ix,par in E:
        t=None; s=[1,1,1]
        for i in ix:
            h,p,z=c[i]
            if h=='c1a69458':
                q=b[p:p+z]; k=q.find(scene.T); j=q.find(scene.S)
                if k>=0: t=list(struct.unpack_from('<12f',q,k+5))
                if j>=0: s=list(struct.unpack_from('<3f',q,j+5))
        if t is None: continue
        for i in ix:
            h,p,z=c[i]; q=b[p:p+z]
            if h=='cff8d28a': L.append({'n':name,'fl':fl,'kind':{'31efa8ea':'point','9dabaca5':'spot'}.get(q[:4].hex(),q[:4].hex()),'t':t,'col':val(q,'f83cb4e5'),'i':val(q,'4a3284f8'),'range':val(q,'d311813a'),'cone':val(q,'89d23b44'),'rad':val(q,'d6ab3c0b'),'room':r})
            elif h=='4e7910b0':
                m=re.search(rb'\$/[ -~]*?\.cmat',q); DC.append({'n':name,'fl':fl,'mat':m.group(0).decode(),'t':t,'s':s,'room':r}) if m else None
            elif h=='bc448068':
                m=re.search(rb'\$/[ -~]*?\.cprt',q); F.append({'n':name,'fl':fl,'fx':m.group(0).decode(),'t':t,'s':s,'room':r}) if m else None
    return L,DC,F
def sealplace():
    import map_data as M, cmsh, glob; b,S=M.sections('m01_00_00_00'); v=next(struct.unpack_from('<3f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if M.nm(b,e,struct.unpack_from('<Q',b,e)[0])=='o1450_0000')
    P=cmsh.read(sorted(p for p in glob.glob('E:/DemonsSouls/data/models/props/deco/o1450_nx_portal/_cmn/o1450_nx_portal*.cmsh') if 'collision' not in p)[0])['pos']; return round(-v[0],2),round(v[1],2),round(float(P[:,2].min()+P[:,2].max())/2,2)
if __name__=='__main__':
    from leave import thing
    inst=[]; L=[]; DC=[]; F=[]
    for r in scene.ROOMS:
        with thing(r):
         inst+=objlist.room(r); a,b_,c_=others(r); L+=a; DC+=b_; F+=c_
    for m in ('o1450_nx_portal/****/o1450_nx_portal','o1450_nx_portal/****/o1450_nx_portal_collision','o1450_symbols/****/o1450_symbols'): inst.append(('$/props/deco/'+m+'.cmdl',scene.I12 if 'portal' in m else (1,0,0,0,1,0,0,0,1,*sealplace()),(1,1,1),'seal',m.split('/')[-1],4,''))
    mn={}; tn={}; gn={}; mats={}; models={}; bad=[]; tris=0; tot=0
    def mat(c):
        q=uniq(c,mn)
        if q not in mats:
            b=open(scene.res(c,'materials'),'rb').read(); tx=[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]; sh=re.search(rb'/([a-z]+)/([0-9a-f]{8})/\*\*\*\*/bundled',b)
            mats[q]={'cmat':c,'tex':[uniq(t,tn) for t in tx],'shader':sh.group(0).decode()[:14] if sh else ''}
        return q
    for p in dict.fromkeys(x[0] for x in inst if x[0]):
        g,mt,_=scene.model(scene.res(p,'models'))
        if not g: bad.append((p,'helper, no shape')) if 'collision' not in p else None
        g=g or (_[0] if 'portal_collision' in p else None)
        if not g: continue
        k=uniq(p,gn); slots={s:mat(c) for s,c in mt.items()}
        try: m=cmsh.read(scene.res(g,'models'))
        except (ValueError,OSError,struct.error) as e: bad.append((p,str(e))); continue
        f=OUT+'mesh/'+k+'.glb'; glb(m,slots,f); models[p]=k; t=len(m['idx'])//3; tris+=t; tot+=t*sum(1 for x in inst if x[0]==p)
    out=[{'m':models[x[0]],'t':[float(v) for v in x[1]],'s':[float(v) for v in x[2]],'r':x[3],'fl':x[5],'n':x[4]} for x in inst if x[0] in models]
    for d in DC: d['m']=mat(d['mat'])
    json.dump({'inst':out,'mats':mats,'tex':tn},open(OUT+'scene.json','w')); json.dump({'lights':L,'decals':DC,'fx':F},open(OUT+'others.json','w'))
    print('models',len(models),'pieces',len(out),'materials',len(mats),'textures',len(tn),'| triangles in models',tris,'placed',tot,'| lights',len(L),'decals',len(DC),'flames',len(F)); print('left out',len(bad)); [print('  ',b) for b in bad]
