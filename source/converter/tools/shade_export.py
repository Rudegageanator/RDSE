import os,sys,re,json,glob,struct,collections
os.environ.setdefault('LV','m02_02'); R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
import lv_scene as B, cutrule, numpy as np
S,C=B.S,B.C; OUT=R+'export_shade/'; LVN=json.load(open(R+'tools/lv_names.json')); PART={**LVN,'m02_00':'Boletaria','m02_01':'Boletaria12','m08_00':'Tutorial','m08_01':'Tutorial','m08_02':'TutorialDragon','m01_00':'Nexus'}
WORLD={'02':'Boletaria','03':'Storms','04':'Latria','05':'Valley','06':'Stonefang'}; W0=B.D+'other/scripts/worlds/'
def two(c):
    f=S.res(c,'materials') if c else ''
    if not os.path.exists(f): f=S.res(c,'models') if c else ''
    try: return struct.unpack_from('<I',open(f,'rb').read(32),0x14)[0]==2
    except (OSError,struct.error): return None
def sides(m,skip=()):
    P=m['pos']; o=np.zeros(6)
    for s in m['subs']:
        if s[0] in skip: continue
        X=m['idx'][s[1]:s[1]+s[2]].reshape(-1,3); n=np.cross(P[X[:,1]]-P[X[:,0]],P[X[:,2]]-P[X[:,0]])/2
        o+=[np.maximum(n[:,a]*q,0).sum() for a in range(3) for q in(1,-1)]
    return o
CUT={}
def cut(c):
    if c not in CUT:
        try: r=cutrule.of(c); CUT[c]=isinstance(r[0],list)
        except Exception as e: CUT[c]=False
    return CUT[c]
def dots(m,step,most):
    P=m['pos'].astype('f8'); X=np.concatenate([m['idx'][s[1]:s[1]+s[2]].reshape(-1,3) for s in m['subs']]) if m['subs'] else np.zeros((0,3),int); A=P[X[:,0]]; U=P[X[:,1]]-A; V=P[X[:,2]]-A; N=np.cross(U,V); L=np.linalg.norm(N,axis=1); ok=L>1e-9; N[ok]/=L[ok,None]
    n=np.clip(np.ceil(L/2/step**2),1,most).astype(int); n[~ok]=0; t=np.repeat(np.arange(len(X)),n); r=np.random.default_rng(5); u=r.random(len(t)); v=r.random(len(t)); f=u+v>1; u[f]=1-u[f]; v[f]=1-v[f]
    return A[t]+U[t]*u[:,None]+V[t]*v[:,None],N[t],t,X,N
def closing(a,b):
    C3=0.3; key=lambda c,d: ((c[:,0]+4000)*8001+(c[:,1]+4000))*8001*6+(c[:,2]+4000)*6+d
    P,N,_,_,_=dots(a,0.15,4000); c=np.floor(P/C3).astype('i8'); K=[]
    for ax in range(3):
        for q,sg in ((0,1),(1,-1)):
            w=N[:,ax]*sg>0.45; K.append(key(c[w],np.full(w.sum(),ax*2+q)))
    K=np.unique(np.concatenate(K)) if K else np.zeros(0,'i8')
    P,N,t,X,TN=dots(b,0.25,400); d=np.argmax(np.abs(N),axis=1); d=d*2+(N[np.arange(len(N)),d]<0); c=np.floor(P/C3).astype('i8'); hit=np.zeros(len(P),bool)
    for dx in(-1,0,1):
        for dy in(-1,0,1):
            for dz in(-1,0,1):
                k=key(c+np.array([dx,dy,dz]),d); i=np.searchsorted(K,k); i[i>=len(K)]=0; hit|=(K[i]==k) if len(K) else False
    n=np.bincount(t,minlength=len(X)); h=np.bincount(t,weights=hit,minlength=len(X)); cov=np.where(n>0,h/np.maximum(n,1),1.0); keep=cov<0.95; part=cov>0.05
    pos=[]; subs=[]; o=0; at=0
    for s in b['subs']:
        T=np.arange(at,at+s[2]//3); at+=s[2]//3; T=T[keep[T]]
        if not len(T): continue
        q=b['pos'][X[T]].astype('f8')-(TN[T]*0.04*part[T][:,None])[:,None,:]; pos.append(q.reshape(-1,3)); subs.append((s[0],o,len(T)*3,0)); o+=len(T)*3
    if not subs: return None,0
    pos=np.concatenate(pos).astype('f4'); nv=len(pos); area=np.linalg.norm(np.cross(pos[1::3]-pos[0::3],pos[2::3]-pos[0::3]),axis=1).sum()/2
    return dict(pos=pos,qut=None,uv0=np.zeros((nv,2),'f4'),idx=np.arange(nv),subs=subs),float(area)
def flat(m,slots,path):
    P=m['pos'][m['idx']]; n=np.cross(P[1::3]-P[0::3],P[2::3]-P[0::3]); n/=np.maximum(np.linalg.norm(n,axis=1),1e-9)[:,None]; n=np.repeat(n,3,axis=0).astype('<f4'); by={}
    for s in m['subs']: by.setdefault(slots[s[0]],[]).append(np.arange(s[1],s[1]+s[2]))
    blobs=[]; views=[]; acc=[]; off=0
    def add(x,tgt,ct,ty,mm=False):
        nonlocal off
        d=x.tobytes(); d+=b'\0'*(-len(d)%4); views.append({'buffer':0,'byteOffset':off,'byteLength':len(d),'target':tgt}); blobs.append(d); off+=len(d); y={'bufferView':len(views)-1,'componentType':ct,'count':len(x),'type':ty}
        if mm: y['min']=[float(v) for v in x.min(0)]; y['max']=[float(v) for v in x.max(0)]
        acc.append(y); return len(acc)-1
    p=add(P.astype('<f4'),34962,5126,'VEC3',True); q=add(n,34962,5126,'VEC3'); u=add(np.zeros((len(P),2),'<f4'),34962,5126,'VEC2'); prims=[]; mats=[]
    for k,ix in sorted(by.items()): mats.append({'name':k}); prims.append({'attributes':{'POSITION':p,'NORMAL':q,'TEXCOORD_0':u},'indices':add(np.concatenate(ix).astype('<u4').reshape(-1,1),34963,5125,'SCALAR'),'material':len(mats)-1})
    base=os.path.basename(path)[:-4]; j={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'mesh':0,'name':base}],'meshes':[{'name':base,'primitives':prims}],'materials':mats,'buffers':[{'byteLength':off}],'bufferViews':views,'accessors':acc}
    js=json.dumps(j).encode(); js+=b' '*(-len(js)%4); bn=b''.join(blobs); open(path,'wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bn)
def look(p):
    f=S.res(p,'models')
    if not os.path.exists(f) or 'virtgeo' in p: return None
    g,mt,al=B.model(f); sc={s for s,c in mt.items() if re.match(r'shadow_?caster',os.path.basename(c))}
    mk=lambda m: {s[0]:'shade2' if (two(mt.get(s[0])) or '2sided' in os.path.basename(mt.get(s[0],''))) else 'shade' for s in m['subs']}
    if sc and len(sc)==len(mt):
        m,_=B.mesh(S.res(g or al[0],'models')); return ('blocker',m,mk(m),'%d triangles'%(len(m['idx'])//3))
    sh=[x for x in al if re.search('shadow',os.path.basename(x))]
    if not g or not sh: return None
    a,_=B.mesh(S.res(g,'models'))
    if np.ptp(a['pos'],0).max()<4: return None
    b,_=B.mesh(S.res(sh[0],'models')); A=sides(a); D=sides(b); d=D-A; k=int(np.argmax(d))
    if not (d[k]>4 and D[k]>1.15*A[k]): return None
    b['subs']=[s for s in b['subs'] if s[0] in sc or not mt.get(s[0]) or not cut(mt[s[0]])]
    if not b['subs']: return None
    m,ar=closing(a,b)
    if m is None or ar<4: return None
    return ('own shadow',m,mk(m),'%sside %d: %.0f m2, picture %.0f; %.0f m2 (%d of %d triangles) close it'%('shadow_caster, ' if sc else '',k,D[k],A[k],ar,len(m['idx'])//3,len(b['idx'])//3))
def one(p):
    B.low()
    try: return p,look(p),None
    except Exception as e: return p,None,repr(e)[:120]
def places(lvs):
    rows=[]; bad=[]
    for lv in lvs:
        W=W0+lv+'_00_00/'; B.world(W); fs=sorted({os.path.basename(p)[:-5] for p in glob.glob(W+'*/_cmn/*.cgpr')+glob.glob(W+'_cmn/*.cgpr')}); off=0
        for room in fs:
            if room.endswith(('_low','_collision','_legacy_instances')): continue
            try: I=C.objlist_room(room)
            except Exception as e: bad.append((room,repr(e)[:90])); continue
            for i in I:
                if not i[0]: continue
                if i[5]&1 and not i[5]&4: off+=1; continue
                rows.append((lv,room,i[0],[float(v) for v in i[1]],[float(v) for v in i[2]],i[4]))
        print(lv,PART[lv],len(fs),'rooms',len(rows),'pieces so far,',off,'switched off',flush=True)
    return rows,bad
if __name__=='__main__':
    import multiprocessing as mp
    os.makedirs(OUT+'mesh',exist_ok=True); [os.remove(f) for f in glob.glob(OUT+'mesh/*.glb')]; rows,bad=places(sys.argv[1:] or sorted(PART)); ms=sorted({r[2] for r in rows}); print(len(ms),'models',flush=True); got={}
    with mp.Pool(int(os.environ.get('NP','6'))) as P:
        for p,r,e in P.imap_unordered(one,ms,8):
            if e: bad.append((p,e))
            if r: got[p]=r
    names={}; n=collections.Counter()
    for p,r in sorted(got.items()):
        k=re.sub(r'[^a-z0-9_]','_',os.path.basename(p)[:-5].lower()); k='sh_'+k; q=k; j=2
        while q in names: q='%s_%d'%(k,j); j+=1
        names[q]=p; flat(r[1],r[2],OUT+'mesh/'+q+'.glb'); got[p]=(r[0],None,None,r[3],q); n[r[0]]+=1; print(r[0],q,r[3],sorted({r[2][x[0]] for x in r[1]['subs']}))
    out=[dict(w=WORLD.get(lv[1:3]) or {'m08_02':'TutorialDragon','m01_00':'Nexus'}.get(lv,'Tutorial'),part=PART[lv],r=room,m=got[p][4],t=t,s=s,k=got[p][0],n=nm) for lv,room,p,t,s,nm in rows if p in got]
    json.dump(out,open(OUT+'shade.json','w')); print(len(out),'pieces',dict(collections.Counter((x['part'],x['k']) for x in out)),'models',dict(n),'problems',len(bad)); [print('  problem',*b) for b in bad[:20]]
