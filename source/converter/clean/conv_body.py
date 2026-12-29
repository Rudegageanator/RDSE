import sys,os,struct,re,glob,time,json,csv,hashlib; H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); sys.path[:0]=[H,H+'/../tools']
import numpy as np, cmsh, cgpr, char_mesh as C, char_skel as K, cani
GAME=M=AN=O=''
SW=[0,2,1]; st=lambda t:struct.pack('<H',len(t.encode()))+t.encode(); pad=lambda b:b+b'\0'*(-len(b)%4)
DATA='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
def res(p): return GAME+p[2:].replace('/****/','/_cmn/')
def alt(f):
    if os.path.exists(f): return f
    g=sorted(glob.glob(glob.escape(f[:-5])+'*.cmsh')); return g[0] if g else f
def mname(c): return c.split('/')[-1].split('.')[0].lower().replace("'",'')
_r={}
def rd(f):
    if f not in _r: _r[f]=C.read(f)
    return _r[f]
LODS=re.compile(rb'(\$/[ -~]*?\.cmsh)\x9a\x4f\xfc\xe7\x04(.{4})',re.S)
def lods(d): return [(alt(res(a.decode())),struct.unpack('<f',b)[0]) for a,b in LODS.findall(open(d,'rb').read())]
def slots(cmdl,mesh):
    sl=C.slots(cmdl) if os.path.exists(cmdl) else {}; o={}; g=None
    for n,*_ in mesh['subs']:
        k=[n] if n in sl else [x for x in sl if x.endswith(n)] or [x for x in sl if n[:24] in x]
        if k: o[n]=sl[k[0]]; continue
        if g is None: g={re.sub(r'\d+$','',a):b for x in glob.glob(glob.escape(os.path.dirname(cmdl))+'/*.cmdl') for a,b in C.slots(x).items()}
        o[n]=g.get(re.sub(r'\d+$','',n),'$/unknown/'+re.sub(r'_mat\d*$','',n.split('_geo_')[-1]).lower()+'.cmat')
    return o
def skel(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<H',b,16)[0]; ol,_,oi=struct.unpack_from('<3I',b,0x20); L=np.frombuffer(b,'<f4',n*12,ol).reshape(n,12).astype(float)
    for m in re.finditer(rb'\|[ -~]+?\0',b):
        path=[x.decode('latin1') for x in b[m.start():].split(b'\0')[:n]]
        if len(path)==n and all(x[:1]=='|' for x in path): break
    else: raise ValueError('no bone paths in '+f)
    ix={x:k for k,x in enumerate(path)}; par=[ix.get(x.rsplit('|',1)[0],-1) for x in path]
    if any(p>=k for k,p in enumerate(par)): raise ValueError('order of bones in '+f)
    return dict(n=n,name=[x.rsplit('|',1)[1] for x in path],parent=par,scale=L[:,:3],quat=L[:,4:8],trans=L[:,8:11])
class Skel:
    def __init__(s,cskl):
        k=skel(cskl); s.k=k; s.N=k['name']; s.P=k['parent']; s.ix={n:i for i,n in enumerate(s.N)}; s.q=k['quat']/np.linalg.norm(k['quat'],axis=1)[:,None]; s.t=k['trans']; s.s=k['scale']
    def close(s,u):
        u=set(u)
        for i in list(u):
            while s.P[i]>=0: i=s.P[i]; u.add(i)
        return sorted(u)
UEQ=lambda q:np.asarray(q)[...,[0,2,1,3]]*[1,1,1,-1.]; UET=lambda t:np.asarray(t)[...,SW]*100.
def turns(sk,a):
    q,t=a['quat'].copy(),a['trans'].copy(); bad=~(np.abs(np.linalg.norm(q,axis=-1)-1)<.01)
    for b in np.where(bad.any(0))[0]:
        good=np.where(~bad[:,b])[0]
        for i in np.where(bad[:,b])[0]: q[i,b]=q[good[max(0,np.searchsorted(good,i)-1)],b] if len(good) else [0,0,0,1]
    t=np.where(np.isfinite(t),t,sk.t[None])
    if 'lower_root' in sk.ix and 'upper_root' in sk.ix:
        for r in('lower_root','upper_root'):
            i=sk.ix[r]; q0=np.broadcast_to(sk.k['quat'][i],q[:,i].shape); d=cani.qmul(q0*[-1,-1,-1,1],q[:,i])
            for c in range(len(sk.N)):
                if sk.P[c]==i: t[:,c]=np.einsum('fij,fj->fi',K.qmat(d),t[:,c]); q[:,c]=cani.qmul(d,q[:,c])
            q[:,i]=q0
    return q/np.linalg.norm(q,axis=-1)[...,None],t
SH=0
def move(sk,keep,a):
    q,t=turns(sk,a); q=q[:,keep]; t=t[:,keep]; s=a['scale'][:,keep]; n=a['n']
    g=np.cumprod(np.where((q[1:]*q[:-1]).sum(-1)<0,-1,1),0) if n>1 else np.zeros((0,len(keep))); q[1:]*=g[...,None]; rq,rt=sk.q[keep],sk.t[keep]
    sq=np.abs(q-q[:1]).max((0,2))<1e-6; stt=np.abs(t-t[:1]).max((0,2))<1e-6; sc=np.abs(s-1).max((0,2))>1e-3
    hq=sq&(np.minimum(np.abs(q[0]-rq).max(1),np.abs(q[0]+rq).max(1))<1e-6); ht=stt&(np.abs(t[0]-rt).max(1)<1e-7); w=lambda m:np.where(m)[0]; L=[w(~sq),w(sq&~hq),w(~stt),w(stt&~ht),w(sc)]
    I=lambda v:np.round(np.clip(UEQ(v),-1,1)*32767).astype('<i2'); F=lambda v:UET(v).astype('<f4')
    b=pad(struct.pack('<6H',*[len(x) for x in L],0)+(np.concatenate(L)+SH).astype('<u2').tobytes())+I(q[0,L[1]]).tobytes()+F(t[0,L[3]]).tobytes()
    parts=[np.frombuffer(x.tobytes(),'u1').reshape(n,-1) for x in(I(q[:,L[0]]),F(t[:,L[2]]),s[:,L[4]][...,SW].astype('<f4')) if x.size]; parts=parts or [np.zeros((n,0),'u1')]
    return b+np.concatenate(parts,1).tobytes()
def centre(sk,a,body,goes):
    q,t,s=a['quat'].copy(),a['trans'].copy(),a['scale'].copy(); P=np.array(sk.P); w=K.world(K.mats(s,q,t),sk.P)[:,sk.ix[body],:3,3]; at=w if goes else np.repeat(w[:1],a['n'],0); R0=K.qmat(q[:,0]); t0=t[:,0].copy()
    for c in np.where(P==0)[0]: t[:,c]=np.einsum('fij,fj->fi',R0,t[:,c]*s[:,0])+t0-at; q[:,c]=cani.qmul(q[:,0],q[:,c]); s[:,c]=s[:,c]*s[:,0]
    for c in np.where(P<0)[0]: t[:,c]-=at
    t[:,0]=0; q[:,0]=[0,0,0,1]; s[:,0]=1; return dict(a,trans=t,quat=q,scale=s)
def level(P,own,names,shapes=()):
    ix=np.zeros(max(own)+1,int); ix[own]=np.arange(len(own))+SH; sec={}
    for i,(m,sl,bad,geo) in enumerate(P):
        for n,a,c,_ in m['subs']:
            tri=m['idx'][a:a+c].reshape(-1,3)
            if bad is not None and bad.any(): tri=tri[~bad[tri].any(1)]
            tri=tri[(tri[:,0]!=tri[:,1])&(tri[:,1]!=tri[:,2])&(tri[:,0]!=tri[:,2])]
            if len(tri): sec.setdefault((names.index(mname(sl[n])),i),[]).append(tri.reshape(-1))
    G={}; V=[]; X=[]; S=[]; nv=nx=0; big=False; org=[]
    for (s,i),l in sorted(sec.items()):
        m,_,_,geo=P[i]; q=np.concatenate(l); u,inv=np.unique(q,return_inverse=True)
        if i not in G: f=cmsh.frame(m['qut']); G[i]=(m['pos'],f[0],f[1],f[2]) if geo is None else geo
        p,n,t,si=G[i]; n=n[u]/np.linalg.norm(n[u],axis=1)[:,None]; t=t[u]/np.linalg.norm(t[u],axis=1)[:,None]; w=m['bw'][u].astype(int); b=np.where(w>0,m['bi'][u],own[0]); d=255-w.sum(1); k=w.argmax(1); w[np.arange(len(u)),k]+=d
        bn,bi=np.unique(ix[b],return_inverse=True); bi=bi.reshape(-1,4); big|=len(bn)>256
        V.append((p[u][:,SW]*100,n[:,SW],np.c_[t[:,SW],si[u]],m['uv0'][u],bi,w,m['paint'][u] if 'paint' in m else None)); X.append(inv.astype('<u4')+nv); S.append((s,nx,len(q)//3,nv,len(u),bn)); org.append((i,u)); nv+=len(u); nx+=len(q)
    A=[np.concatenate([v[k] for v in V]) for k in range(6)]; mv=0; paint=not big and all(v[6] is not None for v in V); b=struct.pack('<4I',nv,nx,len(S),(1 if big else 0)+(2 if paint else 0))
    for s,x0,nt,v0,vn,bn in S: b+=pad(struct.pack('<6I',s,x0,nt,v0,vn,len(bn))+bn.astype('<u2').tobytes())
    b+=A[0].astype('<f4').tobytes()+A[1].astype('<f4').tobytes()+A[2].astype('<f4').tobytes()+A[3].astype('<f4').tobytes()+A[4].astype('<u2' if big else 'u1').tobytes()+A[5].astype('u1').tobytes()+np.concatenate(X).tobytes()+(np.concatenate([v[6] for v in V]).tobytes() if paint else b'')
    for f in shapes:
        dp,dn=(np.concatenate(z) for z in zip(*[f(i,u) for i,u in org])); at=np.where((np.abs(dp).max(1)>1e-6)|(np.abs(dn).max(1)>1e-4))[0]
        r=np.zeros(len(at),[('v','<u4'),('p','<f4',3),('n','<f4',3)]); r['v']=at; r['p']=dp[at][:,SW]*100; r['n']=dn[at][:,SW]; b+=struct.pack('<I',len(at))+r.tobytes()
    return b,A[0].min(0),A[0].max(0)
def write(name,sk,meshes,moves,quiet=False,film=None,own=None):
    T=time.time(); keep=own or sk.close({b for m in meshes for b in m[1]}); at={b:i for i,b in enumerate(keep)}; blob=[]; o=0; bad=[]
    global SH; SH=int(sum(sk.P[b] not in at for b in keep)>1); at={b:i+SH for b,i in at.items()}
    hd=b''.join(st(sk.N[b])+struct.pack('<i10f',at.get(sk.P[b],SH-1),*UEQ(sk.q[b]),*UET(sk.t[b]),*np.asarray(sk.s[b])[SW]) for b in keep); hd=(st('ds_root')+struct.pack('<i10f',-1,0,0,0,1,0,0,0,1,1,1) if SH else b'')+hd; hm=b''; hc=b''; tri=0
    def put(b): nonlocal o; b=pad(b); blob.append(b); r=o; o+=len(b); return r,len(b)
    nm=nc=0
    for n,bones,sl,L,sh in meshes:
        try: Q=[(q,)+level(P,bones,sl,list(sh.values()) if sh else ()) for q,P in L]
        except Exception as e: bad.append((n,repr(e)[:160])); continue
        a,z=put(b''.join(x[1] for x in Q)); nm+=1
        hm+=st(n)+struct.pack('<I',len(sl))+b''.join(map(st,sl))+struct.pack('<I',len(bones)+SH)+np.array([0]*SH+[at[b] for b in bones],'<u2').tobytes()+struct.pack('<6f',*Q[0][2],*Q[0][3])+struct.pack('<I%df'%len(Q),len(Q),*[x[0] or 0 for x in Q])+struct.pack('<I',len(sh or ()))+b''.join(map(st,sh or ()))+struct.pack('<QQ',a,z)
    for n,f in moves:
        try:
            a=cani.load(f)
            if film: a=centre(sk,a,film,RE['_film'][n])
            if a['quat'].shape[1]!=len(sk.N): raise cani.Unknown('tracks %d bones %d'%(a['quat'].shape[1],len(sk.N)))
            p,z=put(move(sk,keep,a)); hc+=st(n)+struct.pack('<fIQI',a['fps'],a['n'],p,z); nc+=1
        except Exception as e: bad.append((n,repr(e)[:160]))
    hd+=hm+hc; hd+=b'\0'*(-(24+len(hd))%16)
    with open(O+name+'.part','wb') as f: f.write(b'DSB1'+struct.pack('<5I',len(keep)+SH,nm,nc,1,24+len(hd))+hd); [f.write(b) for b in blob]
    os.replace(O+name+'.part',O+name+'.dsb')
    sf={mname(c):c for m in meshes for _,P in m[3] for z in P for c in z[1].values() if mname(c) in m[2]}
    r=dict(surfaces=sf,name=name,bones=len(keep),meshes=nm,moves=nc,mb=round(os.path.getsize(O+name+'.dsb')/1048576,1),s=round(time.time()-T,2),faults=bad)
    if not quiet: print('%(name)s: %(bones)d bones, %(meshes)d bodies and pieces, %(moves)d moves, %(mb).1f MB, %(s).1f s, faults %(faults)s'%r,flush=True)
    return r
sha=lambda t:hashlib.sha1(('ds:'+t.lower()).encode()).hexdigest()[:12]; RE={}; CH=[]; SCR='scripts/cp11/characters/_cmn/'
def files(d,ends):
    for a,_,f in os.walk(GAME+d):
        for x in f:
            if x.endswith(ends): yield (a.replace('\\','/')+'/'+x)[len(GAME):]
def start(game,out):
    global GAME,M,AN,O,CH; GAME=M=game.replace('\\','/').rstrip('/')+'/'; AN=GAME+'characters/'; O=out.replace('\\','/').rstrip('/')+'/'; os.makedirs(O,exist_ok=True); import head_shapes as HS; HS.CSKL=AN+'c0000_main/_cmn/c0000_main.cskl'
    _rp=next((p for p in (H+'/body_recipe.json',(os.environ.get('DS_TOOLS') or '')+'body_recipe.json',os.path.dirname(sys.executable).replace('\\','/')+'/tools_text/body_recipe.json') if os.path.exists(p)),H+'/body_recipe.json')
    X=json.load(open(_rp)); lost=[]; mv={sha('characters/'+f[11:] if f.startswith('characters/') else f):f for d in ('characters','cinematics') for f in files(d,'.cani')}; pt={sha(f):f for f in files('parts','.cmsh')}; mt={sha('$/'+f.replace('/_cmn/','/****/')):'$/'+f.replace('/_cmn/','/****/') for f in files('parts/heads/npcs','.cmat')}
    def at(I,h,w):
        if h not in I: lost.append((w,h))
        return I.get(h)
    RE.clear(); _allc=sorted(X['scripts']); CH=[c for c in _allc if glob.glob(glob.escape(AN)+c+'_*')]
    for c in _allc:
        if c not in CH: lost.append((c,'no character folder in this game copy'))
    RE['scripts']={c:[at({sha(x[:-5]):x[:-5] for x in os.listdir(GAME+SCR)},h,c) for h in L] for c,L in X['scripts'].items()}
    for k,v in X['moves'].items(): RE[k]={n:f for n,h in v.items() for f in [at(mv,h,n)] if f}
    for c in CH:
        g=sorted(glob.glob(glob.escape(AN)+c+'_*'))
        if not g: continue
        no=unused(c); fo=os.path.basename(g[0])
        for f in glob.glob(glob.escape(AN)+fo+'/animation/_cmn/a??_????.cani'):
            b=os.path.basename(f)[:-5]
            if re.fullmatch(r'a\d\d_\d{4}',b) and not no(int(b[1:3]),int(b[4:])): RE.setdefault(c,{}).setdefault('%s_moves%s'%(c,b),'characters/%s/animation/_cmn/%s.cani'%(fo,b))
    goes=set(X['goes']); RE['_film']={n:sha(n) in goes for k in RE if k.startswith('film__') for n in RE[k]}; RE['armor']={}
    for k,(st_,*L) in X['armor'].items():
        F=[f for h in L for f in [at(pt,h,k)] if f]; w=[x.split('_') for f in F for x in(f.split('/')[1],os.path.basename(f)[:-5])]; q=next(('_'.join(y[i:j]) for y in w for i in range(len(y)) for j in range(i+1,len(y)+1) if sha('_'.join(y[i:j]))==st_),None)
        if q is None and k[-1]!='|': lost.append((k,'name')); q='set'
        RE['armor'][k[:-1] if k[-1]=='|' else '%s_%s_%s'%(k.split('|')[0],q,k.split('|')[1])]=F
    th={sha(f):f for d in('cp11demonssouls/model/obj','props','levels','test','parts/common','characters/bp_crow') for f in files(d,('.cmsh','.cmdl','.cskl','.cani'))}; th.update(pt); th.update(mv); RE['obj']={}; RE['prop']={}
    for f in files('characters/c0000_main/_cmn','.cskl'): th[sha(f)]=f
    for n,v in X['obj'].items(): RE['obj'][n]=('SK_'+n,at(th,v['m'],n),at(th,v['s'],n),th.get(v['d']),[(c,at(th,h,c)) for c,h in v['c'].items()])
    for k,(m,s_,d,c,*painted) in X['prop'].items():
        d=at(th,d,'prop'); w=lambda f:os.path.basename(f).rsplit('.',1)[0]; n=d and re.sub(r'[^a-z0-9_]','_',re.sub(r'_[0-9a-f]{8}$','',w(d)).lower())
        if d: RE['prop']['prop__'+n]=('SK_'+n,at(th,m,n),at(th,s_,n),d,[('A_'+re.sub(r'[^A-Za-z0-9_]','_',w(f)),f) for h in c for f in [at(th,h,n)] if f])
    N={sha(x):x for x in HS.shape_names()}
    for k in('knight','bare'): RE['_'+k]=[at(pt,h,k) for h in X[k]]
    for k in('shapes','talk','talk_all'): RE[k]=[at(N,h,k) for h in X[k]]
    RE['bones']=set(X['bones']); RE['heads']={n:dict(shape=at(N,h['shape'],n),skin=at(mt,h['skin'],n),parts=[at(pt,x,n) for x in h['parts']]) for n,h in X['heads'].items()}; return lost
def moves_of(c): return [(n,GAME+f) for n,f in sorted(RE.get(c,{}).items())]
def unused(ch):
    g={}; s={}
    for r in csv.DictReader(open(GAME+'misc/animationnamemappings/animationimportdefinitions.csv',encoding='utf-8-sig')):
        k=(int(r['Category'] or 0),int(r['ID']))
        if r['Character']==ch: s[k]=r['Name']
        elif not r['Character']: g.setdefault(k,r['Name'])
    g={**g,**s}; return lambda c,i:(g.get((c,i)) or g.get((0,i)) or '').startswith('_UNUSED')
def script(n):
    b=open(GAME+SCR+n+'.cgpr','rb').read(); c,e,_=cgpr.entities(b); out=[]
    for i,(nm,fl,ix,par) in enumerate(e):
        k=par; top=nm
        while k>0: top=e[k][0]; k=e[k][3]
        for j in ix:
            for x in re.findall(rb'\$/[ -~]*?\.cmdl',b[c[j][1]:c[j][1]+c[j][2]]):
                x=x.decode()
                if 'debug' not in x and not (top!=nm and i and 'cmdl' not in x): out.append((top if i else 'body',x))
    return out
def pick(L,rad,q):
    if q is None: return 0
    for i,(p,s) in enumerate(L):
        if 1080*rad*q*.999>=s: return i
    return len(L)-1
def creature(c):
    fo=os.path.basename(sorted(glob.glob(glob.escape(AN)+c+'_*'))[0]); sk=Skel(glob.glob(glob.escape(AN)+fo+'/_cmn/*.cskl')[0]); PP=[]
    for i,s in enumerate(RE['scripts'][c]): PP+=[(('alt_' if k=='body' and i else '')+k,p) for k,p in script(s) if p not in [x for _,x in PP]]
    f=DATA+'parts.json'; L=json.load(open(f,encoding='utf8')).get(c,[]) if os.path.exists(f) else []; have={'part_'+os.path.basename(p)[:-5] for _,p in PP}
    PP+=[('part','$/characters/%s/****/%s.cmdl'%(fo,re.sub('_instalod0$','',x['file'][5:]))) for x in L if x.get('skin') and x['file'] not in have]
    G={}; used=set(); W=[]
    for k,p in dict.fromkeys(PP):
        d=res(p); f=d[:-5]+'_instalod0.cmsh' if k=='part' and os.path.exists(d[:-5]+'_instalod0.cmsh') else alt(d[:-5]+'.cmsh')
        try: m=rd(f)
        except Exception as e: print('  left out',c,p.split('/')[-1],repr(e)[:80]); continue
        if 'bi' not in m: continue
        d=d if os.path.exists(d) else (sorted(glob.glob(glob.escape(d[:-5])+'*.cmdl')) or [res('$/characters/%s/****/%s.cmdl'%(fo,fo))])[0]
        L=[x for x in lods(d) if os.path.exists(x[0])] if os.path.exists(d) else []; L=[x for x in L if 'bi' in rd(x[0])]
        if not L or not os.path.samefile(L[0][0],f): L=[(f,0)]+[x for x in L if x[1]>0 and not os.path.samefile(x[0],f)] if len(L)>1 else [(f,0)]
        rad=float(np.linalg.norm(m['pos'].max(0)-m['pos'].min(0))/2); n='%s_moves'%c if k=='body' else 'part_'+os.path.basename(f)[:-5]; G.setdefault(n,[]).append((d,L,rad)); used|=set(np.unique(m['bi'][m['bw']>0]).tolist())
    used|={i for n,i in sk.ix.items() if n in('sword','seeld','l_weapon','r_weapon','l_hand','r_hand','head','l_foot','r_foot') or re.search('weapon|_head$|_hand$|_foot$|mouth|jaw|spine|pelvis',n) and 'psd' not in n}; own=sk.close(used)
    big=max(G,key=lambda n:sum(len(rd(L[0][0])['pos']) for _,L,_ in G[n])); size=lambda n,q=None:sum(len(rd(L[pick(L,r,q)][0])['pos']) for _,L,r in G[n]); ld='%s_moves'%c; ld=big if ld not in G or size(ld)<.3*size(big) else ld; steps=[(None,size(ld))]
    for q in sorted({L[i-1][1]/(1080*r) for g in G.values() for _,L,r in g for i in range(1,len(L)) if L[i-1][1]>0},reverse=True):
        if size(ld,q)<=.8*steps[-1][1] and len(steps)<6: steps.append((q,size(ld,q)))
    ME=[]
    for n,g in G.items():
        V=[]; sl=[]
        for q,_ in steps:
            P=[]
            for d,L,r in g: m=rd(L[pick(L,r,q)][0]); s=slots(d,m); P.append((m,s,None,None)); sl+=[mname(x) for x in s.values()]
            if q is not None and any(set(np.unique(m['bi'][m['bw']>0]).tolist())-set(own) for m,*_ in P): break
            if q is not None and {mname(x[1][z[0]]) for x in P for z in x[0]['subs']}-near: break
            V.append((q,P)); near={mname(x[1][z[0]]) for x in P for z in x[0]['subs']} if q is None else near
        ME.append((n,own,sorted(set(sl)),V,None))
    return write(c,sk,ME,moves_of(c))
HU=None;
def human():
    global HU
    if HU is None: HU=Skel(AN+'c0000_main/_cmn/c0000_main.cskl')
    return HU
def worn(paths):
    sk=human(); P=[]
    for p in paths: m=rd(M+p); P.append((m,slots(M+p[:-5]+'.cmdl',m),((m['bi']==sk.ix['skin_root'])&(m['bw']>0)).any(1),None))
    return P
def bones(P,more=()):
    sk=human(); u={i for n,i in sk.ix.items() if sha(n) in RE['bones']}|set(more)
    for m,_,bad,_ in P: g=~bad if bad is not None else slice(None); u|=set(np.unique(m['bi'][g][m['bw'][g]>0]).tolist())
    return sk.close(u)
def names(P): return sorted({mname(s[n]) for m,s,bad,_ in P for n,a,c,_ in m['subs'] if bad is None or (~bad[m['idx'][a:a+c].reshape(-1,3)].any(1)).any()})
_b=None
def base():
    global _b
    if _b is None: _b=bones(worn(RE['_knight'])+worn(RE['_bare']))
    return _b
def knight(): P=worn(RE['_knight']); return write('knight',human(),[('char_moves',base(),names(P),[(None,P)],None)],moves_of('knight'))
def armor():
    L=[]
    for n,f in sorted(RE['armor'].items()): P=worn(f); L.append((n,bones(P,base()),names(P),[(None,P)],None))
    return write('armor',human(),L,[])
_h={}
def headshapes(x):
    if x not in _h:
        import head_shapes as HS
        p=M+'parts/heads/_cmn/fc_%s_0000_head.cmsh'%x; m,S=HS.shapes(p); N=HS.shape_names(); _h[x]=(m,S,{n:i for i,n in enumerate(N)},HS.follicles(p,m))
    return _h[x]
def carried(q,m,p,n,t,d):
    p,n,t=p.astype(float).copy(),n.astype(float).copy(),t.astype(float).copy(); J=-np.ones(max(int(m['bi'].max()),int(q['joint'].max()))+1,int); J[q['joint']]=np.arange(len(q['joint'])); on=(J[m['bi']]>=0)&(m['bw']>0); hit=np.nonzero(on.any(1))[0]
    if len(hit):
        w=m['bw'][hit]/np.maximum(m['bw'][hit].sum(1),1)[:,None]; jj=J[m['bi'][hit]]; X=(w[...,None,None]*np.where((jj>=0)[...,None,None],d[np.maximum(jj,0)],np.eye(4))).sum(1); c=on[hit].sum(1)
        for r in range(1,5):
            s=c>=r; h=hit[s]
            if len(h): p[h]=np.einsum('vij,vj->vi',X[s,:3,:3],p[h])+X[s,:3,3]; n[h]=np.einsum('vij,vj->vi',X[s,:3,:3],n[h]); n[h]/=np.linalg.norm(n[h],axis=1)[:,None]; t[h]=np.einsum('vij,vj->vi',X[s,:3,:3],t[h])
    return p,n,t
def head(name,x,parts,base_,skin,want):
    import head_shapes as HS
    sk=human(); m,S,ix,q=headshapes(x); P=worn(parts); PM=[z[0] for z in P]; J0={j:k for k,j in enumerate(q['joint'])}; jj=list(q['joint']); hang=[]
    for i in range(len(sk.N)):
        k=sk.P[i]
        while i not in J0 and k>=0 and k not in J0: k=sk.P[k]
        if i not in J0 and k>=0: jj.append(i); hang.append(J0[k])
    q2=dict(q,joint=np.array(jj)); fr=[cmsh.frame(z['qut']) for z in PM]
    def geo(W):
        g=HS.bake(m,S,ix,W); d,_=HS.ride(q,g); d=np.concatenate([d,d[hang]]); return [carried(q2,PM[k],*((g[0],g[1],g[2][:,:3]) if k==0 else (PM[k]['pos'],fr[k][0],fr[k][1])),d) for k in range(len(PM))]
    g0=geo(base_); P=[(z[0],dict(z[1]),z[2],(g0[k][0],g0[k][1],g0[k][2],fr[k][2])) for k,z in enumerate(P)]
    if skin:
        for n in list(P[0][1]):
            if re.search('cc_%s'%x,mname(P[0][1][n])) and 'head' in mname(P[0][1][n]): P[0][1][n]=skin
    memo={}
    def shape(s):
        def f(i,u):
            if memo.get('s')!=s: g=geo({**base_,s:base_.get(s,0)+.5}); memo.update(s=s,d=[((a[0]-b[0])/.5,(a[1]-b[1])/.5) for a,b in zip(g,g0)])
            return memo['d'][i][0][u],memo['d'][i][1][u]
        return f
    return name,bones(P,base()),names(P),[(None,P)],{s:shape(s) for s in want}
def face(talk):
    out='face_talk' if talk else 'face'; L=[head('%s_face'%x,x,['parts/heads/_cmn/fc_%s_0000_head.cmsh'%x],{},None,RE['shapes']+(RE['talk'] if talk else [])) for x in 'mf']
    for n,h in sorted(RE['heads'].items()): L.append(head(n,'f' if '/fc_f_' in h['parts'][0] else 'm',h['parts'],{h['shape']:1.},h['skin'],sorted(set(RE['talk']+RE['shapes'])&set(RE['talk_all'])) if talk else []))
    if not talk: P=worn(['parts/hair/facialhair/_cmn/mustache_01.cmsh']); L.append(('mustache_01',bones(P,base()),names(P),[(None,P)],None))
    return write(out,human(),L,[])
def single(name,files):
    L=[]
    for f in files:
        P=worn([f]); L.append((os.path.basename(f)[:-5],bones(P,base()),names(P),[(None,P)],None))
    return write(name,human(),L,[])
def hair(): return single('hair',[y for x in sorted(glob.glob(glob.escape(M)+'parts/hair/*/_cmn/*.cmdl')) for y in [x.replace('\\','/')[len(M):-5]+'.cmsh'] if os.path.exists(M+y) and not x.endswith('hat2.cmdl')])
def teeth(): return single('teeth',[x.replace('\\','/')[len(M):-5]+'.cmsh' for x in sorted(glob.glob(glob.escape(M)+'parts/heads/_cmn/*_teeth.cmdl'))])
SETS={'knight':knight,'armor':armor,'hair':hair,'teeth':teeth,'face':lambda:face(False),'face_talk':lambda:face(True)}
def painting(f,nv):
    b=open(f,'rb').read(); i=b.find(b'0SOP'); k0=i-8
    for k in range(struct.unpack_from('<H',b,k0)[0]):
        o=i+24*k
        if b[o:o+4]==b'1LOC':
            off,size=struct.unpack_from('<QQ',b,o+8); a=np.frombuffer(b,'u1',size,k0+off).reshape(-1,4) if size==nv*4 else None
            return a if a is not None and a[:,3].min()<a[:,3].max() and not a[:,:3].any() else None
    return None
def thing(n):
    a,m,s,d,c=(RE['obj'].get(n) or RE['prop'][n]); sk=Skel(GAME+s); f=GAME+m; m=dict(rd(f)); m.update({'paint':q} if (q:=painting(f,len(m['pos']))) is not None else {}); z=np.where((m['bw']>0).sum(1)==0)[0]; m['bi']=np.minimum(m['bi'],len(sk.N)-1)
    if len(z):
        g=np.where(m['bw'].sum(1)>0)[0]; m['bi']=m['bi'].copy(); m['bw']=m['bw'].copy()
        for i in z: j=g[np.linalg.norm(m['pos'][g]-m['pos'][i],axis=1).argmin()]; m['bi'][i]=m['bi'][j]; m['bw'][i]=m['bw'][j]
    P=[(m,slots(GAME+d if d else '',m),None,None)]; return write(n,sk,[(a,list(range(len(sk.N))),names(P),[(None,P)],None)],[(x,GAME+f) for x,f in c if f])
def films(w):
    c=w.split('__')[1]; b={'knight':'master','c5000':'jyoubu'}.get(c,'master')
    if c=='knight': sk=human(); own=base()
    elif c in RE['obj']: sk=Skel(GAME+RE['obj'][c][2]); own=list(range(len(sk.N))); b='master' if 'master' in sk.ix else next(x for x in sk.N if x.lower()==c)
    else: fo=os.path.basename(sorted(glob.glob(glob.escape(AN)+c+'_*'))[0]); sk=Skel(glob.glob(glob.escape(AN)+fo+'/_cmn/*.cskl')[0]); own=list(range(len(sk.N))) if c=='x' else creature_bones(c,sk)
    return write(w,sk,[],moves_of(w),film=b,own=own)
def creature_bones(c,sk):
    b=open(O+c+'.dsb','rb').read(1<<20); n=struct.unpack_from('<I',b,4)[0]; o=24; L=[]
    for _ in range(n):
        k=struct.unpack_from('<H',b,o)[0]; x=b[o+2:o+2+k].decode(); o+=2+k+44
        if x!='ds_root': L.append(sk.ix[x])
    return L
def make(n):
    try: return creature(n) if n in CH else SETS[n]() if n in SETS else thing(n) if n in RE['obj'] or n in RE['prop'] else films(n)
    except Exception:
        import traceback; print(n,'FAILED',traceback.format_exc()[-1500:],flush=True); return dict(name=n,surfaces={},faults=['all'],meshes=0,moves=0,mb=0,s=0)
def order(): return ['knight','face_talk',*CH,*[k for k in SETS if k not in('knight','face_talk')],*sorted(RE['obj']),*sorted(RE['prop'])],sorted(k for k in RE if k.startswith('film__'))
def _begin(g,o): start(g,o)
def convert(game,out,say=lambda x,t:None,only=None):
    from concurrent.futures import ProcessPoolExecutor, as_completed
    lost=start(game,out); A,B=order(); A=[n for n in A if not only or n in only]; B=[n for n in B if not only or n in only]; todo=[n for n in A+B if only or not os.path.exists(O+n+'.dsb')]; r=[]
    if lost:
        r.append(dict(name='recipe',surfaces={},faults=[('not among the game files',)+x for x in lost],meshes=0,moves=0,mb=0,s=0,bones=0))
        try: open(O+'_convert_notes.log','w',encoding='utf-8').write('missing from this game copy:\n'+'\n'.join('%s\t%s'%(x[0],(x[1] if len(x)>1 else '')) for x in lost))
        except Exception: pass
        for x in lost[:80]: print('# missing-from-dump:',x[0],(x[1] if len(x)>1 else ''),flush=True)
    with ProcessPoolExecutor(int(os.environ.get('DS_NP') or max(1,min(8,(os.cpu_count() or 4)//2))),initializer=_begin,initargs=(game,out)) as p:
        for part in(A,B):
            for f in as_completed([p.submit(make,n) for n in part if n in todo]): r.append(f.result()); say(len(r)/max(1,len(todo)),'Characters and their moves')
    return r
if __name__=='__main__':
    T=time.time(); r=convert(sys.argv[1],sys.argv[2],only=sys.argv[3:] or None)
    print('ALL: %d files, %d bodies and pieces, %d moves, %d faults, %.0f MB, %.1f s'%(len(r),sum(x['meshes'] for x in r),sum(x['moves'] for x in r),sum(len(x['faults']) for x in r),sum(x['mb'] for x in r),time.time()-T)); [print('  FAULT',x['name'],y) for x in r for y in x['faults'][:12]]
