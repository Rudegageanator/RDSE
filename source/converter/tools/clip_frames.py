import json,sys,os,re,struct,glob,collections,functools; R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools']
import numpy as np, caws_events as CE, snd_build as SB, cgpr, char_skel as K, char_anim as A, flver_dmy as F
CH='E:/DemonsSouls/data/animations/characters/'; SC='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'; FL='E:/DemonsSouls/data/models/cp11demonssouls/dvdroot/chr/'
vi=cgpr.varint; X=np.diag([-1.,1.,1.,1.])
def rot(r):
    M=np.eye(3)
    for i in range(3):
        a=np.radians(r[i]); c,s=np.cos(a),np.sin(a); Q=np.eye(3); j,k=(i+1)%3,(i+2)%3; Q[j,j]=c; Q[k,k]=c; Q[j,k]=-s; Q[k,j]=s; M=Q@M
    return M
def mat(M=None,t=(0,0,0)): o=np.eye(4); o[:3,:3]=np.eye(3) if M is None else M; o[:3,3]=t; return o
def plist(b,o,n):
    r={}
    for _ in range(n): k=b[o:o+4].hex(); z,p=vi(b,o+4); r[k]=b[p:p+z]; o=p+z
    return r,o
def block(b,a,e):
    i=b.find(bytes.fromhex('e7c8165c'),a,e)
    while i>=0:
        z,p=vi(b,i+4); n=struct.unpack_from('<H',b,p)[0]
        if 10<=n<=24 and b[p+2:p+6].hex()=='ffc3634e':
            try:
                r,o=plist(b,p+2,n)
                if o==p+z: return r
            except Exception: pass
        i=b.find(bytes.fromhex('e7c8165c'),i+4,e)
def vec(v):
    if v in(None,b'\0\0\0\0'): return (0.,0.,0.)
    i=v.find(bytes.fromhex('22ad50bc')); return struct.unpack_from('<3f',v,i+5) if v[:2]==b'\x0e\xd3' and i>=0 and v[i+4]==12 else None
@functools.lru_cache(None)
def folder(c):
    if c in('knight','c0000'): return 'c0000_main'
    g=[os.path.basename(p[:-1]) for p in glob.glob(SB.D+'other/characters/%s_*/'%c)]; return next((n for n in g if os.path.exists(SB.D+'other/characters/%s/_cmn/%s.caws'%(n,n))),None)
@functools.lru_cache(None)
def skel(c):
    g=glob.glob(CH+folder(c)+'/_cmn/*.cskl'); 
    if not g: return None
    S=K.load(g[0]); q=np.array(S['ibm'],float); q=np.concatenate([q,np.tile([[[0,0,0,1.]]],(len(q),1,1))],1) if q.shape[1]==3 else q; low={}
    for i,n in enumerate(S['name']): low.setdefault(n.lower(),i)
    return S,q,low
@functools.lru_cache(None)
def spots(c):
    O={}
    for p in sorted(glob.glob(SC+(c if c!='knight' else 'c0000')+'_*.cgpr')):
        b=open(p,'rb').read()
        try: C,E,_=cgpr.entities(b)
        except Exception: continue
        for nm,fl,ix,par in E:
            if nm in O: continue
            m=j=None
            for i in ix:
                h,o,z=C[i]; x=b[o:o+z]
                if h=='c1a69458': k=x.find(bytes.fromhex('bbab82ad')); m=np.frombuffer(x,'<f4',12,k+5).reshape(4,3).astype(float) if k>=0 and x[k+4]==48 else None
                if h=='e53bcf61': k=x.find(bytes.fromhex('fc2e388c')); j=SB.st(x[k+5:k+5+x[k+4]]) if k>=0 else None
            if m is not None and j: M=np.eye(4); M[:3,:3]=m[:3].T; M[:3,3]=m[3]; O[nm]=(j,M)
    return O
@functools.lru_cache(None)
def points(c):
    O=collections.defaultdict(list)
    for n,v in spots(c).items():
        m=re.match(r'^dmy\d+_(-?\d+)_',n)
        if m: O[int(m[1])].append(v)
    return O or flver_points(c)
@functools.lru_cache(None)
def flver_points(c):
    c='c0000' if c=='knight' else c; p=FL+'%s/%s.flver'%(c,c); O=collections.defaultdict(list)
    if not os.path.exists(p): return O
    b=open(p,'rb').read(); nd=struct.unpack_from('<7I',b,8)[3]; D,_=F.load(c)
    for i in range(nd):
        o=0x80+64*i; q,f,u=(np.array(struct.unpack_from('<3f',b,o+k),float) for k in(0,16,32)); ref=struct.unpack_from('<h',b,o+28)[0]
        if np.linalg.norm(f)<.5 or np.linalg.norm(u)<.5: f,u=np.array([0,0,-1.]),np.array([0,1.,0])
        M=np.eye(4); f=X[:3,:3]@f; u=X[:3,:3]@u; f/=np.linalg.norm(f); u-=f*(u@f); u/=np.linalg.norm(u); M[:3,:3]=np.stack([np.cross(u,f),u,f],1); M[:3,3]=X[:3,:3]@q; O[ref].append((F.bone_name(D[i][2] or D[i][1],c),M))
    return O
@functools.lru_cache(None)
def named(c): return {re.sub(r'^dmy\d+_-?\d+_','',n):v for n,v in spots(c).items() if re.match(r'^dmy\d+_-?\d+_.',n)}
def joint(c,n):
    s=skel(c)
    if not s or not n: return None
    L=s[2]; n=n.lower()
    for x in(n,(c+'_'+n),n.replace('fx_fade_center','pelvis')):
        if x in L: return L[x]
def inside(c,n,M):
    i=joint(c,n); return None if i is None else (skel(c)[0]['name'][i],skel(c)[1][i]@M)
@functools.lru_cache(None)
def frames(c):
    n=folder(c); O=collections.defaultdict(list)
    if not n: return O
    w,_,M=CE.events(n)
    for (cl,st),L in M.items():
        m=re.match(r'^a(\d\d)_(\d{4})$|^bp(\d\d)_(\d{4})',cl)
        if not m: continue
        key=int(m[1] or m[3])*10000+int(m[2] or m[4])
        for t,en,As,z in L:
            for y in z['objects']:
                h,a,p,e=w.o[y]
                if h=='dbd1e059':
                    g=lambda k:struct.unpack_from('<i',w.b,w.b.find(bytes.fromhex(k),a,e)+5)[0]
                    if w.b.find(bytes.fromhex('b1e2809f'),a,e)<0: continue
                    P=g('199c4055') if w.b.find(bytes.fromhex('199c4055'),a,e)>=0 else -1; d=dict(t=t,fx='nr %d'%g('b1e2809f'),by='point',at=P,state=st,mask=63,note='')
                    if P<0: d.update(joint=None,L=np.eye(4))
                    else:
                        q=points(c).get(P) or []; r=[x for x in(inside(c,*v) for v in q) if x]
                        if not r: d.update(joint=None,L=None,note='no such point')
                        else: d.update(joint=r[0][0],L=r[0][1],more=r,note='' if len(r)==1 else '%d points of this number'%len(r))
                    O[key].append(d)
                elif h!='197bd3ae' and (m2:=CE.A.search(w.b,a,e)):
                    q=block(w.b,a,e)
                    if q is None: continue
                    bn=SB.st(q.get('f4ea7e49',b'')) or ''; of,tu=vec(q.get('f7d9ae0f')),vec(q.get('24cc5387')); own=mat(rot(tu or (0,0,0)),of or (0,0,0)); mk=struct.unpack('<I',q['8338ab8d'])[0] if len(q.get('8338ab8d',b''))==4 else 63
                    d=dict(t=t,fx=m2[0].decode().split('/')[-1].rsplit('.',1)[0],by='file',at=bn,state=st,mask=mk,note='' if of is not None and tu is not None else 'drawn by lot')
                    if bn in('','0','bone_root') or bn.lower()=='bone_root': d.update(joint=None,L=own,note=d['note'] if bn!='0' else '0 = the body itself (INFERRED: no such bone)')
                    elif joint(c,bn) is None and (bn in spots(c) or bn in named(c)): v=spots(c).get(bn) or named(c)[bn]; r=inside(c,*v); d.update(joint=r[0] if r else None,L=r[1]@own if r else None,by='named point',note=d['note'] if r else 'bone %s not in the skeleton'%v[0])
                    else: i=joint(c,bn); d.update(joint=skel(c)[0]['name'][i] if i is not None else None,L=own if i is not None else None,note=d['note'] if i is not None else 'no such bone')
                    O[key].append(d)
    return O
@functools.lru_cache(64)
def pose(c,key):
    g=glob.glob(CH+folder(c)+'/animation/_cmn/a%02d_%04d.cani'%(key//10000,key%10000))
    if not g: return None
    a=A.load(g[0]); return K.world(K.mats(a['scale'],a['quat'],a['trans']),skel(c)[0]['parent'])
def world(c,key,t,d):
    if d['L'] is None: return None
    if d['joint'] is None: return d['L']
    W=pose(c,key)
    if W is None: return None
    M=W[min(len(W)-1,int(round(t*30))),skel(c)[0]['name'].index(d['joint'])].astype(float); M=M.copy() if M.shape[0]==4 else np.vstack([M,[0,0,0,1.]]); M[:3,:3]/=np.linalg.norm(M[:3,:3],axis=0); return M@d['L']

SW=np.array([[1.,0,0],[0,0,1],[0,1,0]])
def quat(M):
    t=np.trace(M)
    if t>0: s=np.sqrt(t+1)*2; return np.array([(M[2,1]-M[1,2])/s,(M[0,2]-M[2,0])/s,(M[1,0]-M[0,1])/s,s/4])
    i=int(np.argmax(np.diag(M))); j,k=(i+1)%3,(i+2)%3; s=np.sqrt(max(1e-12,1+M[i,i]-M[j,j]-M[k,k]))*2; q=np.zeros(4); q[i]=s/4; q[3]=(M[k,j]-M[j,k])/s; q[j]=(M[j,i]+M[i,j])/s; q[k]=(M[k,i]+M[i,k])/s; return q
def port(L):
    return SW@L[:3,3]*100,quat(SW@L[:3,:3]@SW)
def main(argv):
    sys.path[:0]=[R+'out/next/clips']; sys.argv=['x']+(['mine'] if argv else []); import surplus as S, doubles as DB
    lines=[]; no=collections.Counter(); seen=set(); f=lambda v:('%.3f'%v).rstrip('0').rstrip('.') if abs(v)>=.0005 else '0'; g=lambda v:('%.4f'%v).rstrip('0').rstrip('.') if abs(v)>=.00005 else '0'
    ident=lambda d:S.one(d['fx']); raw={}
    for t in DB.F:
        for q in(DB.D,DB.L0):
            if os.path.exists(q+t): raw[t]=open(q+t,encoding='utf8',errors='replace').read().split('\n'); break
    for r in DB.rows:
        w=raw[r[6]][r[7]-1].split(); key=' '.join(w[1:6]); c=r[1]
        if key in seen or r[4][0]=='@' or r[4].startswith('shake:') or r[5].startswith('dmy'): continue
        E=frames(c).get(r[2],[]); kit=r[4][6:] if r[4].startswith('decal:') else r[4]; H={S.one(x) for x in DB.hold(kit) if not re.match(r'^[LPI] ',x)} or {S.one(DB.nr(kit))}
        q=[d for d in E if abs(d['t']-r[3])<.0021 and ident(d) in H] or [d for d in E if abs(d['t']-r[3])<.0021 and d['at']==r[5] and d['by']!='point']
        if not q: no['no event of its own: '+c+' '+kit]+=1; continue
        jn=lambda d:(d['joint'] or '-').lower(); d=next((d for d in q if d['at']==r[5] or jn(d)==r[5].lower()),None)
        if d is None:
            for x in q:
                for j,L in x.get('more',()):
                    if j.lower()==r[5].lower() and d is None: d=dict(x,joint=j,L=L)
        d=d or q[0]
        if d['L'] is None: no[d['note']+': '+c+' '+kit+' '+r[5]]+=1; continue
        P,Q=port(d['L']); seen.add(key); lines.append('A %s %s %s %s%s'%(key,d['joint'] or '-',' '.join(f(x) for x in P),' '.join(g(x) for x in Q),' p' if not d['mask']&56 else ''))
    return lines,no
def worlds(argv):
    sys.path[:0]=[R+'tools']; import fx_world as FW; S,_,_=FW.tables(argv[0] if argv else None); J=json.load(open(R+'export_fx2/world.json',encoding='utf8')); L=[]; n=collections.Counter()
    af=R+'export_fx2/arena_fixed.json'; AF=json.load(open(af)) if os.path.exists(af) else {}
    for k,v in AF.items():
        for i,fx in v.items(): L.append('W %s %s %s %d 0 0'%(k,i,S[k][int(i)]['l'].split()[1].lstrip('&%'),fx)); n['arena']+=1
    for k,v in sorted(x for x in J.items() if x[0] not in AF):
        for i,x in enumerate(v if isinstance(v,list) else []):
            if not x or 'error' in x: n['not measured']+=1; continue
            if k not in S or i>=len(S[k]): n['gone']+=1; continue
            se,sw,we,ww=(x[q] for q in('start_emitter','start_world','way_emitter','way_world')); W1=sw>.02 and se<.05*sw; W2=ww>.02 and we<.05*ww; fx=(1 if W1 or W2 and se<.02 else 0)|(2 if W2 or W1 and we<.02 else 0)
            up=x['mean_start_world'][1] if not fx&1 and abs(x['mean_start_world'][1])>3 else 0; f=[(t*x['life'],r[1]) for t,r in zip(FW.TS,x['mean_world'])] if not fx&2 and max(abs(r[1]) for r in x['mean_world'])>3 else []
            if not fx and not up and not f: n['turns with the emitter']+=1; continue
            n['kept upright' if fx==3 else 'partly the world\'s']+=1; L.append('W %s %d %s %d %.4g %d%s'%(k,i,S[k][i]['l'].split()[1].lstrip('&%'),fx,up,len(f),''.join(' %.3g %.4g'%q for q in f)))
    return L,n
if __name__=='__main__':
    a=sys.argv[1:]; L,no=main(a); Wl,nw=worlds(a); print(len(Wl),'layers with a part that stays upright;',dict(nw)); o=R+('out/next/%s/src/'%a[0] if a else 'NexusUE/')+'Content/Ds/Data/fxframe.txt'; os.makedirs(os.path.dirname(o),exist_ok=True)
    open(o,'w',encoding='utf8',newline='\n').write('# tools/clip_frames.py: where and how turned inside its bone each effect of a clip hangs (READ from the events\' own nodes, the bodies\' numbered points and the blood points of their scripts)\n'+'\n'.join(L)+'\n# what of a layer does not turn with it (export_fx2/world.json, tools/fx_world.py): W <set> <layer> <picture> <fixed> <cm at birth> <n> (second cm) * n\n'+'\n'.join(Wl)+'\n')
    print(len(L),'rows with a frame ->',o); print('without:',sum(no.values()),no.most_common(40))
