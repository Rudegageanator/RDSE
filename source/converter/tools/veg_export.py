import sys,os,re,glob,json,struct,time,collections,io
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; os.chdir(R); sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); sys.path.insert(1,R+'tools')
import veg_rule as V, cmsh, brk_props as BP, bol_scene as BS
D='E:/DemonsSouls/data/'; VG=D+'models/virtualgeo/'; WO=D+'other/scripts/worlds/'; COT=1/np.tan(np.radians(43/2))
NAMES=json.load(open(R+'tools/lv_names.json')); PARTS={'Tutorial':('export_tut',['m08_00_00_00','m08_01_00_00']),'Boletaria':('export_bol',['m02_00_00_00']),'Boletaria12':('export_b12',['m02_01_00_00'])}; PARTS.update({v:('export_'+k,[k+'_00_00']) for k,v in NAMES.items()})
PARTS['TutorialDragon']=('export_void/tut/m08_02',['m08_02_00_00']); LATER={'NexusDeep':('export_nexusdeep',['m01_00_00_00'])}
HOLD={'Storms41':"kept: the Vanguard's courtyard",'Latria33':"kept: the Old Monk's room"}
def leb(b,i):
    v=s=0
    while True:
        c=b[i]; i+=1; v|=(c&127)<<s; s+=7
        if c<128: return v,i
def obj(b,i=0):
    n,=struct.unpack_from('<H',b,i); i+=2; r={}
    for _ in range(n): h,=struct.unpack_from('<I',b,i); z,i=leb(b,i+4); r[h]=b[i:i+z]; i+=z
    return r,i
def lst(b):
    n,=struct.unpack_from('<H',b,0); i=2; r=[]
    for _ in range(n): o,i=obj(b,i); r.append(o)
    return r
def head(f): b=open(f,'rb').read(); z,i=leb(b,4); return obj(b,i)[0]
fl=lambda o,k,d: struct.unpack('<f',o[k])[0] if k in o else d
fl3=lambda o,k,d: struct.unpack('<3f',o[k]) if k in o else d
it=lambda o,k,d: struct.unpack('<I',o[k])[0] if k in o else d
tx=lambda o,k: o[k][1:].decode('latin1') if k in o else None
clean=lambda n: re.sub(r'_[0-9a-f]{8}$','',n)
_S,_G={},{}
def vset(n):
    if n not in _S: _S[n]=[dict(group=(tx(o,0xbf10f3cd) or '').split('/')[-1],ch=it(o,0x1fe587f3,0),lo=fl(o,0xc5d99b94,0.),hi=fl(o,0xb3ee99f6,1.),two=o.get(0x2f8d1121,b'\0')!=b'\0',lo2=fl(o,0x8bc44ee8,0.),hi2=fl(o,0x81d7c6e2,1.),rf=fl(o,0xcdbda5e3,1.),dens=fl(o,BP.H('Density'),1.)) for o in lst(head(VG+'leveldata/_cmn/'+n)[0xd8bf9734])]
    return _S[n]
def group(n):
    if n in _G: return _G[n]
    h=head(VG+'modeldata/_cmn/'+n); M=[]
    for o in lst(h[0x01cd0fab]):
        q=obj(o[0x466a1e44])[0]; p=tx(o,BP.H('Model')); assert it(q,BP.H('Orientation'),0x4cef43d)==0x4cef43d,'a model set along a direction: other program'
        M.append(dict(path=p,name=clean(p.split('/')[-1][:-5]),freq=it(q,BP.H('Frequency'),1),scale=fl(q,BP.H('Scale'),1.),var=fl(q,0x5f443ff2,.25),align=fl(q,0x67bb505f,1.),tilt=fl(q,0x5db413fe,0.)*np.pi/180,shadow=int(o.get(0x839a3927,b'\1')!=b'\0')))
    _G[n]=dict(models=M,r=fl(h,0x8777939e,1.),d=fl3(h,0xfbe87700,(5.,15.,30.)),n=fl3(h,0xbbeea56e,(1.,.5,0.)),len=fl(h,0x51ff9b4c,5.),mask=h.get(0x0afaed94,b'\0')!=b'\0',tex=tx(h,0xe73cfb1a),tile=fl3(h,0x69fce9fe,(.1,.1,.1)),lo=fl3(h,0x7144dae9,(1.,.5,1.)),hi=fl3(h,0x97e09f1b,(1.,1.5,1.)))
    assert not _G[n]['mask'] or _G[n]['tex'],'a size range without a picture: other program (noise)'
    return _G[n]
_X={}
def picture(p):
    if p not in _X:
        from PIL import Image; q=p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'; b=bytearray(open(D+'textures_dds/'+q,'rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,99:98,78:77,75:74}.get(b[128],b[128])
        a=np.asarray(Image.open(io.BytesIO(bytes(b)))).astype('f4')/255; _X[p]=a[...,0] if a.ndim==3 else a
    return _X[p]
def sample(T,u,v):
    h,w=T.shape; x,y=u*w-.5,v*h-.5; i,j=np.floor(x).astype(int),np.floor(y).astype(int); a,c=x-i,y-j; g=lambda i,j: T[j%h,i%w]
    return (g(i,j)*(1-a)+g(i+1,j)*a)*(1-c)+(g(i,j+1)*(1-a)+g(i+1,j+1)*a)*c
WORLD=lambda part: re.sub(r'\d+$','',part); ALLD=sorted(d for d in os.listdir(R+'NexusUE/Content') if os.path.isdir(R+'NexusUE/Content/%s/SM'%d))
def dirs(Map):
    w=WORLD(Map); own=[Map]+sorted(v for v in PARTS if WORLD(v)==w and v!=Map)+[w,'Veg','Boletaria','Tutorial']; return own+[d for d in ALLD if d not in own]
_W={}
def WHERE(Map,n):
    if (Map,n) not in _W:
        r=None
        for d in dirs(Map):
            f=sorted(glob.glob('NexusUE/Content/%s/SM/%s/**/*.uasset'%(d,n),recursive=True),key=lambda x:(not re.search('StaticMeshes',x),len(x)))
            if f: r=f[0].replace('\\','/'); break
        _W[(Map,n)]=r
    return _W[(Map,n)]
def grounds(lv):
    O=[]
    for f in sorted(glob.glob(WO+lv+'/*/_cmn/*.cgpr'))+sorted(glob.glob(WO+lv+'/_cmn/*.cgpr')):
        for x in BP.tree(f):
            g=BP.comp(x,'VirtualGeometry','GroundClutter'); m=BP.comp(x,'Model','Static')
            if not g or not m: continue
            s,p=g.txt('VirtualGeometrySetup'),m.txt('Instance','Model')
            if s and p: t,z=BP.xform(x); O.append((os.path.basename(f)[:-5],x.n,p,s.split('/')[-1],t or [1,0,0,0,1,0,0,0,1,0,0,0],z))
    return O
_M={}
def mesh(p):
    if p in _M: return _M[p]
    q=BS.res(p,'models'); d=os.path.dirname(q)+'/'; c=clean(os.path.basename(q)[:-5]); f=next((d+c+e for e in('_instalod0.cmsh','.cmsh') if os.path.exists(d+c+e)),None)
    if not f and os.path.exists(q): g=BS.model(q)[0]; f=BS.res(g,'models') if g else None
    if not f or not os.path.exists(f): _M[p]=None; return None
    r=cmsh.read(f); b=open(f,'rb').read(); i=b.find(b'0SOP'); k,=struct.unpack_from('<H',b,i-8); C=None
    for j in range(k):
        o=i+24*j; t=b[o:o+4][::-1]; _,_,off,sz=struct.unpack_from('<HHQQ',b,o+4)
        if t==b'COL2': C=np.frombuffer(b,'u1',sz,i-8+off).reshape(-1,4)
    _M[p]=(r['pos'],r['idx'].reshape(-1,3),C,os.path.basename(f)); return _M[p]
def grow(p,s,t,z,seen=None):
    m=mesh(p); O=[]
    if m is None or m[2] is None: return None
    P,T,C,_=m; t=np.array(t,float).reshape(4,3); M=np.concatenate([(np.diag(z)@t[:3]).T,t[3][:,None]],1); num={}
    for k,L in enumerate(vset(s)):
        if not L['group'] or not os.path.exists(VG+'modeldata/_cmn/'+L['group']): continue
        g=group(L['group']); n=num.setdefault(L['group'],len(num)); o=V.spawn(P,T,V.paint(C,L),M,L['dens'],g['r']*L['rf'],seed=128*n)
        if o is None: continue
        A=lambda key: np.array([x[key] for x in g['models']]); i=V.slots(A('freq'))[np.minimum((256*o['R'][2]).astype(int),255)]
        S=(A('scale')[i]*(1+A('var')[i]*(2*o['R'][3]-1)))[:,None]*np.ones(3)
        if g['mask']: a=sample(picture(g['tex']),o['pos'][:,0]*g['tile'][0]+g['tile'][0],o['pos'][:,2]*g['tile'][2]+g['tile'][2])[:,None]; S=S*(np.array(g['lo'])*(1-a)+np.array(g['hi'])*a)
        O.append((k,g,i,o['pos'],V.turn(o,A('align')[i],A('tilt')[i]),S,V.fade(o['f'],g['d'],g['n']),o['area']))
    return O
def unreal(pos,q,S):
    M=S[:,:,None]*V.rows(q); c=[M[:,:,k] for k in range(3)]; l=[np.linalg.norm(x,axis=1) for x in c]; U=c[1]/np.maximum(l[1],1e-9)[:,None]; X=c[0]-U*(c[0]*U).sum(1)[:,None]; X/=np.maximum(np.linalg.norm(X,axis=1),1e-9)[:,None]
    q=V.quat(X,U,np.cross(X,U)); return np.concatenate([pos[:,[0,2,1]]*100,-q[:,[0]],-q[:,[2]],-q[:,[1]],q[:,[3]],l[0][:,None],l[2][:,None],l[1][:,None]],1)
def walked(part,step=200.):
    f=R+'NexusUE/Content/Ds/Data/nav_%s.bin'%WORLD(part); rows=[l.split() for l in open(R+'NexusUE/Content/Ds/Data/parts.txt') if l.startswith('N ')]; r=next((w for w in rows if w[2]==part),None)
    if not os.path.exists(f): return None
    b=open(f,'rb').read(); nv,nt=struct.unpack_from('<2i',b); P=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3).astype(float); T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6)[:,:3]
    def places(T):
        A,B,C=(P[T[:,k]] for k in range(3)); n=np.maximum(1,np.ceil(np.maximum(np.maximum(np.linalg.norm(B-A,axis=1),np.linalg.norm(C-A,axis=1)),np.linalg.norm(C-B,axis=1))/step)).astype(int); O=[]
        for k in np.unique(n):
            m=n==k; i,j=np.meshgrid(np.arange(k+1),np.arange(k+1)); q=i+j<=k; O+=[A[m]*(1-(a+b)/k)+B[m]*a/k+C[m]*b/k for a,b in zip(i[q],j[q])]
        return np.unique(np.round(np.concatenate(O)/step).astype(np.int64),axis=0)*step if O else np.zeros((0,3))
    lo,hi=(int(r[3]),int(r[4])) if r else (0,len(T) if not any(w[1]==WORLD(part) for w in rows) else 0); a,q=places(T[lo:hi]),places(np.concatenate([T[:lo],T[hi:]])); return np.concatenate([a,q]),np.arange(len(a)+len(q))<len(a)
def zones(World):
    f=R+'NexusUE/Content/Ds/Data/rooms_%s.bin'%World; o=4
    if not os.path.exists(f): return None
    b=open(f,'rb').read(); assert b[:4]==b'DSR1'
    def u32():
        nonlocal o; o+=4; return struct.unpack_from('<I',b,o-4)[0]
    def text():
        nonlocal o; n=b[o]; o+=1+n; return b[o-n:o].decode()
    names=[(text(),text())[0] for _ in range(u32())]; nz,nw=u32(),u32(); r=np.arange(len(names)); on=np.zeros((nz,len(names)),bool); low=on.copy()
    for z in range(nz):
        text()
        for X in (on,low): X[z]=(np.frombuffer(b,'<u4',nw,o)[r//32]>>(r%32).astype('u4'))&1; o+=4*nw
    for _ in range(u32()): p,q=struct.unpack_from('<HH',b,o); o+=4; on[:,q]|=low[:,p]
    maps=[]; pics=[]
    for _ in range(u32()): text(); text(); w=text(); maps.append((w,np.frombuffer(b,'<f4',15,o+4).reshape(5,3).astype(float),*struct.unpack_from('<ii',b,o+64))); o+=72
    for _ in range(u32()): w,h=u32(),u32(); pics.append(np.frombuffer(b,'u1',w*h,o).reshape(h,w)); o+=w*h
    def at(P,group):
        Z=np.full(len(P),-1)
        for w,v,zone,pic in maps:
            if w and w!=group: continue
            x,y,z=((P-v[0])@v[k] for k in (1,2,3)); m=(Z<0)&(abs(x)<=v[4,0])&(abs(y)<=v[4,1])&(abs(z)<=v[4,2])
            if pic>=0: h,l=pics[pic].shape; k=pics[pic][np.clip(((1-(z/v[4,2]+1)/2)*h).astype(int),0,h-1),np.clip(((1-(x/v[4,0]+1)/2)*l).astype(int),0,l-1)].astype(int); m&=k!=255; Z[m]=k[m]
            else: Z[m]=zone
        return Z
    return names,on,lambda P: [at(P,g) for g in sorted({m[0] for m in maps}|{''})]
def seen(P,far,G,c=800.):
    o=np.zeros(len(P),bool)
    if not G: return o
    cells=np.array(list(G)); keys,inv=np.unique((P//c).astype(int),axis=0,return_inverse=True); inv=inv.reshape(-1); order=np.argsort(inv,kind='stable'); st=np.searchsorted(inv[order],np.arange(len(keys)+1))
    for n,k in enumerate(keys):
        s=order[st[n]:st[n+1]]; d=np.maximum(np.abs(cells-k)-1,0)*c; w=np.where((d*d).sum(1)<=far[s].max()**2)[0]
        if not len(w): continue
        pts=np.concatenate([G[tuple(cells[x])] for x in w])
        for a in range(0,len(s),256): t=s[a:a+256]; o[t]=((P[t][:,None]-pts[None])**2).sum(2).min(1)<=far[t]**2
    return o
def grid(Q,c=800.):
    G=collections.defaultdict(list)
    for q in Q: G[tuple((q//c).astype(int))].append(q)
    return {k:np.array(v) for k,v in G.items()}
def looks(Map):
    W=walked(Map)
    if W is None: return lambda room: None
    Q,own=W; T=zones(WORLD(Map)); made={}
    if T: names,on,at=T; Z=at(Q+np.array([0,0,160.]))
    def f(room):
        if T and room in names:
            if room not in made: k=names.index(room); m=np.zeros(len(Q),bool); [np.logical_or(m,np.where(z>=0,on[np.maximum(z,0),k],own),out=m) for z in Z]; made[room]=grid(Q[m])
            return made[room]
        if None not in made: made[None]=grid(Q[own])
        return made[None]
    return f
def main(Map,out=None,dry=False,say=print):
    ex,lvs=PARTS.get(Map) or LATER[Map]; J=json.load(open(ex+'/scene.json',encoding='utf8')); I=collections.defaultdict(list); nm=lambda s: re.sub(r'[^0-9A-Za-z_]','_',s); T0=time.time()
    for i in J['inst']: I[(i['r'],nm(i['m']))].append(i)
    out_=collections.OrderedDict(); miss=collections.Counter(); log=collections.Counter(); by=collections.Counter(); area=collections.Counter(); where=collections.Counter(); gone=collections.Counter()
    Look=looks(Map)
    for lv in lvs:
        for room,ent,p,s,t,z in grounds(lv):
            L=I.get((room,nm(p.split('/')[-1][:-5]))); a=[i for i in L or [] if max(abs(x-y) for x,y in zip(i['t'],t))<1e-3]
            if a and all('x' in i for i in a): log['left out: '+a[0]['x']]+=1; continue
            if not a and 'proxy' not in p and 'proxy' not in ent: log['not in the port: %s'%p.split('/')[-1]]+=1; continue
            G=grow(p,s,t,z)
            if G is None: log['no paint: %s'%p.split('/')[-1][:60]]+=1; continue
            log['grounds']+=1
            for k,g,i,pos,q,S,far,ar in G:
                r=unreal(pos,q,S); by[(s,k)]+=len(pos); area[(s,k)]+=ar; where[room]+=len(pos); q=Look(room)
                if q is not None:
                    m=seen(r[:,:3],far*COT*100+g['len']*100+1500,q)
                    if not m.all(): log['never seen']+=int((~m).sum()); gone[room]+=int((~m).sum()); r,i,far=r[m],i[m],far[m]
                for j,x in enumerate(g['models']):
                    m=i==j
                    if not m.any(): continue
                    if not WHERE(Map,x['name']): miss[x['name']]+=int(m.sum()); continue
                    out_.setdefault((room,x['name'],x['shadow'],g['len']),[]).append(np.concatenate([r[m],far[m][:,None]*COT*100],1).astype('<f4'))
    n=sum(len(a) for v in out_.values() for a in v)
    if not dry and os.environ.get('VEG_DRY')!='1':
        d=out or os.environ.get('VEG_OUT') or 'NexusUE/Content/Ds/veg'; os.makedirs(d,exist_ok=True)
        with open(d+'/%s.bin'%Map,'wb') as f:
            f.write(struct.pack('<4sI',b'DSV2',len(out_)))
            for (room,name,sh,ln),v in out_.items():
                a=np.concatenate(v); a=a[np.argsort(-a[:,10],kind='stable')]
                q=WHERE(Map,name)[len('NexusUE/Content/'):-7]; e=('/Game/'+q+'.'+q.split('/')[-1]).encode(); w=room.encode(); f.write(struct.pack('<IIf',len(e),sh,ln*100)+e+struct.pack('<I',len(w))+w+struct.pack('<I',len(a))+a.tobytes())
    say('%-12s %7d plants, %d kinds, %d rooms, %.0f s; %s'%(Map,n,len({k[1] for k in out_}),len({k[0] for k in out_}),time.time()-T0,dict(log))); say('     by layer (plants, per m2 of full paint):',{'%s/%d %s'%(s[:-5],k,vset(s)[k]['group'][:-5]):(c,round(c/max(area[(s,k)],1e-9),2)) for (s,k),c in by.items()})
    if gone: say('     never seen, by room:',dict(gone))
    if miss: say('     models the port does not have:',dict(miss))
    return out_,by,where
if __name__=='__main__':
    for p in sys.argv[1:] or [p for p in PARTS if p not in HOLD]: main(p); sys.stdout.flush()
