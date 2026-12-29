import sys,os,re,json,struct,time,subprocess,collections; H_=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H_,os.path.join(H_,'..','tools')]
import numpy as np, cmsh, scene, bol_scene, ds_surf as SU
R='E:/DemonsSouls/source/nexus_ue/'; G=os.environ.get('DS_GAME','F:/Demonssouls').replace('\\','/').rstrip('/')+'/'; OUT=R+'NexusUE/Content/Clean/'
WORLDS={'Tutorial':['Tutorial'],'TutorialDragon':['TutorialDragon'],'Nexus':['Nexus','m01_00'],'Boletaria':['Boletaria','m02_01','m02_02','m02_03'],'Storms':['m03_00','m03_01','m03_02','m03_03'],'Latria':['m04_00','m04_01','m04_02'],'Valley':['m05_00','m05_01','m05_02'],'Stonefang':['m06_00','m06_01','m06_02']}
SW=[0,2,1]; st=lambda t: struct.pack('<H',len(t.encode()))+t.encode(); nm=lambda p: re.sub(r'[^a-z0-9_]','_',p.split('/')[-1].rsplit('.',1)[0].lower())
res=lambda p,typ=None: G+p[2:].replace('/****/','/_cmn/')
SWITCH=re.compile(rb'(\$/[ -~]*?\.cmsh)\x9a\x4f\xfc\xe7\x04(.{4})',re.S); H=2160.
def setup():
    scene.res=res; bol_scene.res=res
def model(f):
    USED.append(f); import b12_scene as B; B.S.res=res; g,m,al=B.model(f); g=g or (al[0] if al else None); return (g.decode() if isinstance(g,bytes) else g),m
USED=[]
def read(f):
    USED.append(f)
    try: return cmsh.read(f),f
    except (ValueError,OSError,struct.error):
        a=re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',f)
        if a==f or not os.path.exists(a): raise
        USED.append(a); return cmsh.read(a),a
s8=lambda a: np.clip(np.rint(a*127),-127,127).astype('i1')
def step(pos,no,ta,si,uv,uv1,col,secs):
    V=len(pos); idx=np.concatenate([x for _,x in secs]) if secs else np.zeros(0,'u4'); big=V>65535; out=[]; at=0; keep=[]
    for sl,x in secs:
        t=x.reshape(-1,3); t=t[(t[:,0]!=t[:,1])&(t[:,1]!=t[:,2])&(t[:,0]!=t[:,2])]; x=t.reshape(-1)
        if not len(x): continue
        out.append(struct.pack('<5I',sl,at,len(x)//3,int(x.min()),int(x.max()))); keep.append(x); at+=len(x)
    if not keep: return None
    idx=np.concatenate(keep); T=np.empty((V,8),'i1'); T[:,0:3]=s8(ta); T[:,3]=127; T[:,4:7]=s8(no); T[:,7]=np.where(si<0,-127,127); lo,hi=pos.min(0),pos.max(0)
    b=struct.pack('<4I6f',V,len(idx),len(out),(col is not None)+2*(uv1 is not None)+4*big,*lo,*hi)+b''.join(out)+pos.astype('<f4').tobytes()+T.tobytes()+(uv if uv1 is None else np.concatenate([uv,uv1],1)).astype('<f2').tobytes()+(col if col is not None else b'')+idx.astype('<u4' if big else '<u2').tobytes()
    return b+b'\0'*(-len(b)%4),lo,hi,len(idx)//3
def _opened():
    v=sys.modules.get('ds_vfs'); return (v.places.__globals__.get('last',[])[-60:] if v else [])+USED
def shape(a):
    key,kind,p=a; setup(); del USED[:]
    try:
        if kind=='glb': return (key,)+posed(p)
        if kind=='sky':
            m,_=read(res(p[0])); no,ta,si=cmsh.frame(m['qut']); q=step(m['pos'][:,SW]*100,no[:,SW],ta[:,SW],si,m['uv0'],None,None,[(0,m['idx'])]); return key,['#%s|%s'%(p[1],p[2])],[1.],(*q[1],*q[2]),q[0],q[3]
        if kind=='ring': return (key,)+ring(*p)
        if kind=='plane':
            v=np.array([[-50,-50,0],[50,-50,0],[50,50,0],[-50,50,0]],'f4'); q=step(v,np.tile(np.array([0,0,1],'f4'),(4,1)),np.tile(np.array([1,0,0],'f4'),(4,1)),np.ones(4),(v[:,:2]+50)/100,None,None,[(0,np.array([0,2,1,0,3,2],'u4'))]); return key,[p],[1.],(*q[1],*q[2]),q[0],q[3]
        f=res(p); g,mt=model(f)
        if not g: return key,'no shape in it'
        first=res(g); b=open(f,'rb').read(); sw={}
        for m in SWITCH.finditer(b): sw.setdefault(res(m[1].decode()),struct.unpack('<f',m[2])[0])
        L=[x for x in sw if 'shadow' not in os.path.basename(x)] or [first]
        if first not in L: L=[first]
        L=L[L.index(first):]; steps=[]; size=[1.]; slots=[]; last=None; prev=None
        for x in L:
            if not os.path.exists(x) and x!=first: continue
            try: m,x_=read(x)
            except (ValueError,struct.error,OSError):
                if x==first: raise
                continue
            n=len(m['idx'])
            if last and n>=last*.9: prev=sw.get(x,prev); continue
            no,ta,si=cmsh.frame(m['qut']); by={}
            for name,s,c,_ in m['subs']: by.setdefault(mt.get(name) or '',[]).append(m['idx'][s:s+c])
            for c in by:
                if c not in slots: slots.append(c)
            w=[(SU.burnt if kind=='burnt' else SU.recipe)(c) for c in by if c and os.path.exists(res(c))]; pa=SU.paint(x_,len(m['pos']),w) if any(q['paint'] for q in w) else None; u1=SU.second(m,w)
            q=step(m['pos'][:,SW]*100,no[:,SW],ta[:,SW],si,m['uv0'],u1,pa,[(slots.index(c),np.concatenate(l)) for c,l in by.items()])
            if not q: continue
            if steps: size.append(min(size[-1]*.999,2*(prev or 0)/H if prev else size[-1]*.5))
            steps.append(q); last=n; prev=sw.get(x)
        if not steps: return key,'empty'
        return key,slots,size,(*np.min([q[1] for q in steps],0),*np.max([q[2] for q in steps],0)),b''.join(q[0] for q in steps),steps[0][3]
    except Exception as e: import leave; w=leave.why(e,_opened()); return key,'LEFT OUT %s %s'%w if w else repr(e)[:160]
def ring(p,k):
    import char_mesh, char_skel as K; g,mt=model(res(p)); USED.append(res(g)); m=char_mesh.read(res(g)); USED.append(res(p).replace('.cmdl','.cskl')); S=K.load(USED[-1]); at=K.world(K.mats(S['scale'][None],S['quat'][None],S['trans'][None]),S['parent'])[0,k,:3,3]
    own=m['bi'][np.arange(len(m['pos'])),m['bw'].argmax(1)]==k; new=np.cumsum(own)-1; no,ta,si=cmsh.frame(m['qut']); slots=[]; secs=[]
    for n,s,c,_ in m['subs']:
        t=m['idx'][s:s+c].reshape(-1,3); t=t[own[t].all(1)]
        if len(t): secs.append((len(slots),new[t].reshape(-1).astype('u4'))); slots.append(mt.get(n) or '')
    q=step((m['pos'][own]-np.array([at[0],0,0],'f4'))[:,SW]*100,no[own][:,SW],ta[own][:,SW],si[own],m['uv0'][own],None,None,secs); return slots,[1.],(*q[1],*q[2]),q[0],q[3]
def posed(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); d=b[28+n:]
    def acc(i): a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; t={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]; k={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]; return np.frombuffer(d,t,a['count']*k,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,k)
    P=j['meshes'][0]['primitives']; A=P[0]['attributes']; pos=acc(A['POSITION']); no=acc(A['NORMAL']); t=acc(A['TANGENT']) if 'TANGENT' in A else np.tile(np.array([1,0,0,1],'f4'),(len(pos),1)); uv=acc(A['TEXCOORD_0']); slots=[]; secs=[]
    for q in P: c='@'+j['materials'][q['material']]['name']; c in slots or slots.append(c); secs.append((slots.index(c),acc(q['indices']).reshape(-1).astype('u4')))
    q=step(pos[:,SW]*100,no[:,SW],t[:,:3][:,SW],-t[:,3],uv,None,None,secs); return slots,[1.],(*q[1],*q[2]),q[0],q[3]
def names(part):
    J=lambda f:json.load(open(R+f,encoding='utf8'))
    if not re.match(r'm\d\d_',part):
        import conv_level as CL; N=CL.piece_names(G,part); setup(); return part,{k:('cmdl',p) for p,k in N.items()},{}
    E={'m02_01':'export_b12','m01_00':'export_nexusdeep'}.get(part,'export_'+part)+'/'; s=J(E+'scene.json'); N={k:p for p,k in J(E+'names.json').items()}; o={}
    for m in {i['m'] for i in s['inst'] if 'x' not in i}: o[m]=('cmdl',N[m]) if m in N else ('glb',R+E+'mesh/%s.glb'%m)
    return dict(J('tools/lv_names.json'),m02_01='Boletaria12',m01_00='NexusDeep')[part],o,{q:d['cmat'] for q,d in s['mats'].items()}
def real(p):
    V=sys.modules.get('ds_vfs'); return V.wpath(p).replace('\\','/') if V else p
def world(w,packs,jobs):
    ali=[]; want={}; sur={}; setup()
    for part in WORLDS[w]:
        P,o,ma=names(part); sur.update({'@'+q:c for q,c in ma.items()})
        for k,x in sorted(o.items()): want.setdefault(x,k); ali.append((P+'/'+k,x))
    if w=='Boletaria': x=('sky','$/sky/common/****/sky_base.cmsh','MI_sky','$/sky/boletaria/textures/****/sky_boletarian_01_col.ctxr'); want.setdefault(x,'sky_base'); ali.append(('Boletaria/sky_base',x))
    if w in('Storms','Latria','Valley','Stonefang'):
        import conv_lv
        for _,k,mesh,mat,tex in conv_lv.sky(w): x=('sky',mesh,mat,tex); want.setdefault(x,k); ali.append((w+'/'+k,x))
        import ds_sky; SU.SUN=ds_sky.sun(w)
        for q in ds_sky.sky_extra(w): x=('cmdl',q['model']); want.setdefault(x,q['name']); ali.append((w+'/'+q['name'],x))
    if w=='Nexus':
        for k,x in [(q,('cmdl','$/props/deco/o1450_nx_portal/****/%s.cmdl'%q)) for q in('o1450_nx_portal','o1450_nx_portal_collision')]+[('seal_ring_%d'%b,('ring',('$/props/deco/o1450_symbols/****/o1450_symbols.cmdl',b))) for b in range(2,8)]: want.setdefault(x,k); ali.append((w+'/'+k,x))
    build(w,ali,want,sur,packs,jobs)
def png(f):
    from PIL import Image
    im=Image.open(f).convert('RGBA'); W,H_2=im.size; b=[]; w,h=W,H_2
    while 1:
        b.append((im if (w,h)==(W,H_2) else im.resize((w,h),Image.BOX)).tobytes())
        if w==h==1: break
        w,h=max(1,w//2),max(1,h//2)
    return W,H_2,len(b),b''.join(b)
OWN=('.png','.dst')
def own_picture(f):
    if f.endswith('.png'): a,b,m,d=png(f); return [a,b,29,m],1,d
    b=open(f,'rb').read(); assert b[:4]==b'DST1'; q=struct.unpack_from('<5I',b,4); return list(q[:4]),q[4],b[24:]
def build(w,ali,want,sur,packs,jobs,pics=(),surfs=(),gear=lambda x: None):
    from multiprocessing import Pool
    t0=time.time(); setup()
    L=[(x,x[0],x[1] if x[0]!='sky' else x[1:]) for x in want]; got={}; bad=[]
    with Pool(jobs) as pool:
        for r in pool.imap(shape,L,chunksize=8):
            if len(r)==2:
                bad.append((str(r[0][1]).split('/')[-1],r[1]))
                if r[1][:8]=='LEFT OUT': print(r[1],'|',want.get(r[0],''),flush=True)
            else: got[r[0]]=r[1:]
    t1=time.time(); tex={}; mats={}; picture=lambda p: tex.setdefault(p,len(tex)); PN=[(n,picture(p)) for n,p in pics]
    def surf(c,how=None):
        c=sur.get(c,c)
        if c[:2]=='$/' and not os.path.exists(SU.where(c)): c=sur.get('@'+c.split('/')[-1][:-5].lower(),c)
        if not c: return -1
        k=(c,how) if how else c
        if c[0]=='!' and k not in mats: mats[k]=(len(mats),c[1:],struct.pack('<H',len(c)-1)+c[1:].encode()+struct.pack('<BHHH',0,0,0,0))
        if c[0]=='#' and k not in mats:
            a,t=c[1:].split('|'); mats[k]=(len(mats),a,struct.pack('<H',5)+b'M_sky'+struct.pack('<BH',2,1)+struct.pack('<H',3)+b'Sky'+struct.pack('<iHH',picture(t),0,0))
        if k not in mats:
            try:
                q=SU.block(c,picture,how)
            except Exception as e:
                import leave; w_=leave.why(e,_opened())
                if not w_ and not isinstance(e,OSError): raise
                if w_: print('LEFT OUT %s %s | surface %s'%(*w_,c),flush=True)
                bad.append((c,'surface file missing')); q=struct.pack('<H',7)+b'M_plain'+struct.pack('<BHHH',0,0,0,0)
            mats[k]=(len(mats),nm(c),q); lists.add(struct.unpack_from('<%ds'%struct.unpack_from('<H',q)[0],q,2)[0].decode())
        return mats[k][0]
    lists=set()
    SN=[(n,surf(c,how)) for n,c,how in surfs]; ids={}; head=[]; data=[]; at=0; tri=0
    for x in want:
        if x not in got: continue
        slots,size,box,b,n=got[x]; ids[x]=len(ids); tri+=n; sl=[surf(c,gear(x)) for c in slots]; head.append(st(want[x])+struct.pack('<I',len(sl))+struct.pack('<%di'%len(sl),*sl)+struct.pack('<I%df'%len(size),len(size),*size)+struct.pack('<6f',*box)); data.append(b)
    raw=lambda p: p[2:].replace('/****/','/_ps5/') if p[:2]=='$/' else p; was=lambda k: sorted((p for p,q in packs.items() if q[0]==k),key=lambda p:packs[p][1][5]); own=was(w+'2')+[p for p in tex if p not in packs and p.endswith(OWN)]; new=was(w)+[p for p in tex if p not in packs and not p.endswith(OWN)]; f=OUT+w; bp=[]
    if new==was(w) and os.path.exists(f+'.dsp'): new=[]
    if new:
        open(f+'.list','w',encoding='utf8').write('\n'.join(map(raw,new))); exe=os.path.join(os.path.dirname(sys.executable),'ds_pictures.exe') if 'dsconvert' in sys.executable.lower() else os.path.join(H_,'native','ds_pictures.exe'); f=real(f)
        V=sys.modules.get('ds_vfs'); r=(V.Popen0 if V else subprocess.Popen)([exe,G,f+'.dsp',f+'.list',f+'.index'],stdout=-1,text=True,encoding='utf8',errors='replace').communicate()[0]; bp=[l for l in r.splitlines() if l.startswith('BAD')]
        for p,l in zip(new,open(f+'.index')): packs[p]=(w,[int(v) for v in l.split()])
        os.remove(f+'.list'); os.remove(f+'.index')
    f=OUT+w
    if own:
        with open(f+'2.dsp','wb') as o:
            for p in own: q,k,d=own_picture(p); packs[p]=(w+'2',[*q,len(d),o.tell(),k]); o.write(d)
    pk=sorted({packs[p][0] for p in tex}); A=[(n,ids[x]) for n,x in ali if x in ids]
    H1=b''.join([b'DSR4',struct.pack('<5I',len(pk),len(tex),len(mats),len(head),len(A))]+[st(x) for x in pk]+[st(nm(p))+struct.pack('<5IQI',*packs[p][1][:3],packs[p][1][3]|(packs[p][1][6] if len(packs[p][1])>6 and packs[p][1][6]>1 else 0)<<8,packs[p][1][4],packs[p][1][5],pk.index(packs[p][0])) for p in tex]+[st(n)+q for _,n,q in mats.values()])
    tail=b''.join(st(n)+struct.pack('<I',i) for n,i in A)
    if w in('Things','More'): tail+=b''.join(struct.pack('<I',len(L))+b''.join(st(n)+struct.pack('<i',i) for n,i in L) for L in(PN,SN))
    size=len(H1)+sum(len(h)+16 for h in head)+len(tail); at=(size+15)&~15; body=[]
    for h,b in zip(head,data): body.append(h+struct.pack('<QQ',at,len(b))); at=(at+len(b)+15)&~15
    with open(f+'.dsr.part','wb') as o:
        o.write(H1); [o.write(x) for x in body]; o.write(tail)
        for b in data: o.write(b'\0'*(-o.tell()%16)); o.write(b)
    os.replace(f+'.dsr.part',f+'.dsr'); SU.save(real(OUT+w+'.ops'),sorted(lists)); un=sum(1 for _,_,q in mats.values() if q[2:6]!=b'ops_')
    print('%s: shapes %d (%.1f million triangles), names %d, surfaces %d (%d on masters of our own, the others are lists), pictures %d (%d new) | .dsr %.2f GB, .dsp %.2f GB | shapes %.0f s, all %.0f s | bad %d %s | pictures not read %d %s'%(w,len(ids),tri/1e6,len(A),len(mats),un,len(tex),len(new),os.path.getsize(f+'.dsr')/1e9,(os.path.getsize(f+'.dsp')/1e9 if new else 0),t1-t0,time.time()-t0,len(bad),bad[:12],len(bp),bp[:4]),flush=True)
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); reg=OUT+'pictures.json'; packs=json.load(open(reg)) if os.path.exists(reg) else {}
    for w in sys.argv[1:] or [*WORLDS,'Things']:
        if w=='Things': import conv_things; conv_things.things(packs,int(os.environ.get('DS_NP','6')))
        elif w=='More': import conv_things; conv_things.more(int(os.environ.get('DS_NP','6'))); continue
        else: world(w,packs,int(os.environ.get('DS_NP','6')))
        json.dump(packs,open(reg,'w'))
