import sys,os,re,math,struct,time,hashlib,collections,glob; H_=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H_,os.path.join(H_,'..','tools')]
import numpy as np, cmsh, cgpr
G=''
def res(p,typ=None): return G+p[2:].replace('/****/','/_cmn/')
def wd(m): return G+'scripts/worlds/'+m+'_00_00/'
def modules():
    import scene,tut_scene,bol_scene; return {'Nexus':scene,'Tutorial':tut_scene,'TutorialDragon':tut_scene,'Boletaria':bol_scene}
nm=lambda p: re.sub(r'[^a-z0-9_]','_',p.split('/')[-1].rsplit('.',1)[0].lower())
def uniq(p,d,n=8):
    k=nm(p)
    if d.get(k,p)!=p: k+='_'+hashlib.md5(p.encode()).hexdigest()[:n]
    d[k]=p; return k
off=lambda f: f&1 and not f&4
W={
 'Nexus':dict(hash=6,OFF=480.,sets=['m01_00']),
 'Tutorial':dict(hash=8,OFF=0.,sets=['m08_00','m08_01']),
 'TutorialDragon':dict(hash=8,OFF=0.,sets=['m08_02'],rooms=['m08_02_sec01_interior','m08_02_sec02_exterior','m08_02_sec03_vista','m08_02_everywhere']),
 'Boletaria':dict(hash=8,OFF=0.,sets=['m02_00'])}
def files(w):
    c=W[w]; out=[]
    if 'rooms' in c: L=c['rooms']
    else:
        L=c['list'] if 'list' in c else modules()[w].ROOMS
    for r in L:
        d=wd(r[:6]); p=d+r+'/_cmn/'+r+'.cgpr'; p=p if os.path.exists(p) else d+'_cmn/'+r+'.cgpr'
        if os.path.exists(p): out.append((r,p))
    return out
def fnv(t):
    h=0x811c9dc5
    for c in t.encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
RB=struct.pack('<I',fnv('RigidBody')).hex(); DS=struct.pack('<I',fnv('Destructible'))
T=bytes.fromhex('bbab82ad30'); S=bytes.fromhex('118e52280c')
def val(s,h):
    i=s.find(bytes.fromhex(h))
    if i<0: return None
    z=s[i+4]; return list(struct.unpack_from('<%df'%(z//4),s,i+5)) if z in(4,8,12,16) else (s[i+5] if z==1 else None)
def room(r,p):
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b); I=[];L=[];DC=[]; rb=set(j for j,e in enumerate(E) if any(c[i][0]==RB and b[c[i][1]:c[i][1]+4]==DS for i in e[2]))
    for j,(name,fl,ix,par) in enumerate(E):
        t=None; s=[1.,1.,1.]
        for i in ix:
            h,q0,z=c[i]
            if h=='c1a69458':
                q=b[q0:q0+z]; k=q.find(T); j=q.find(S)
                if k>=0: t=list(struct.unpack_from('<12f',q,k+5))
                if j>=0: s=list(struct.unpack_from('<3f',q,j+5))
        for i in ix:
            h,q0,z=c[i]; q=b[q0:q0+z]
            if h=='fae88582':
                m=re.search(rb'\$/[ -~]*?\.cmdl',q); m and I.append(dict(p=m[0].decode(),t=t,s=s,r=r,n=name,fl=fl,e=j,brk=par if par in rb and name in('Unbroken','Simulated') else -1))
            elif t is None: continue
            elif h=='cff8d28a': L.append(dict(n=name,fl=fl,kind={'31efa8ea':'point','9dabaca5':'spot'}.get(q[:4].hex(),'?'),t=t,col=val(q,'f83cb4e5'),i=val(q,'4a3284f8'),range=val(q,'d311813a'),cone=val(q,'89d23b44')))
            elif h=='4e7910b0':
                m=re.search(rb'\$/[ -~]*?\.cmat',q); m and DC.append(dict(n=name,fl=fl,mat=m[0].decode(),t=t,s=s))
    return I,L,DC
def names(w,I,mats=None):
    M=modules()[w]; h=W[w]['hash']; gn={}; out={}; mats={} if mats is None else mats
    for p in dict.fromkeys(x['p'] for x in I):
        f=res(p)
        if not os.path.exists(f): continue
        g,mt,al=M.model(f); g=g or (al[0] if al and 'collision' in p else None); g=g.decode() if isinstance(g,bytes) else g
        if not g: continue
        gf=res(g); alt=re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',gf)
        if not os.path.exists(gf): continue
        k=uniq(p,gn,h); [uniq(c,mats,h) for c in mt.values()]
        try: cmsh.read(gf)
        except Exception:
            try: assert alt!=gf; cmsh.read(alt)
            except Exception: continue
        out[p]=k
    return out
def turn(X_,Y_,Z_):
    n=lambda a: a/(np.linalg.norm(a) or 1); X_,Y_,Z_=n(np.array(X_,float)),n(np.array(Y_,float)),n(np.array(Z_,float))
    p=math.atan2(X_[2],math.hypot(X_[0],X_[1])); y=math.atan2(X_[1],X_[0]); sy=np.array([-math.sin(y),math.cos(y),0.]); return (math.degrees(p),math.degrees(y),math.degrees(math.atan2(Z_@sy,Y_@sy)))
V=lambda a:(a[0],a[2],a[1])
def place(t,OFF): return (t[9]*100,t[11]*100,(t[10]-OFF)*100)
def srgb(c): return [int(min(1,max(0,(12.92*v if v<=.0031308 else 1.055*v**(1/2.4)-.055)))*255.999) for v in c]
colour=lambda c:'(B=%d,G=%d,R=%d,A=255)'%tuple(srgb(c)[::-1])
class Out:
    def __init__(s): s.sh={}; s.cut={}; s.a=[]; s.whole=collections.defaultdict(list)
    def add(s,cls,label,at,rot=(0,0,0),sc=(1,1,1),folder='',tags='',asset='',props=''): s.a.append((cls,label,folder,tags,asset,props,tuple(at),tuple(rot),tuple(sc)))
    def write(s,f):
        w=lambda x:struct.pack('<H',len(x.encode()))+x.encode(); words={'':0}; [words.setdefault(x,len(words)) for a in s.a for x in a[:6]]
        with open(f,'wb') as o:
            o.write(b'DSL1'+struct.pack('<I',len(s.sh)))
            for k,(p,i) in s.sh.items(): o.write(w(k)+struct.pack('<II',len(p),len(i))+p.astype('<f4').tobytes()+i.astype('<u4').tobytes())
            o.write(struct.pack('<I',len(s.cut)))
            for k,v in s.cut.items(): o.write(w(k)+w(' '.join(v)))
            o.write(struct.pack('<I',len(words))+b''.join(w(x) for x in words)+struct.pack('<I',len(s.a)))
            for a in s.a: o.write(struct.pack('<6I9d',*[words[x] for x in a[:6]],*a[6],*a[7],*a[8]))
def ccmt():
    M={}
    for f in glob.glob(G+'collision/**/*.ccmt',recursive=True):
        b=open(f,'rb').read(); i=b.find(bytes.fromhex('440197d8')); z=b[i+4] if i>=0 else 0; M[os.path.basename(f)[:-5].lower()]=int.from_bytes(b[i+5:i+5+z],'little') if i>=0 else 0
    return M
sj=lambda b,o:b[o:b.find(b'\0',o)].decode('shift_jis','replace')
def msb(b):
    o=0
    while 1:
        z,_,nm_,_,n,_=struct.unpack_from('<6I',b,o); E=[struct.unpack_from('<Q',b,o+0x18+8*i)[0] for i in range(n-1)]; nx=struct.unpack_from('<Q',b,o+0x18+8*(n-1))[0]
        if sj(b,nm_)=='PARTS_PARAM_ST': return [(q,struct.unpack_from('<30I',b,q)) for q in E]
        if not nx: return []
        o=nx
def where(m,name,up=0.,OFF=0.):
    b=open(G+'cp11demonssouls/dvdroot/map/mapstudio/%s_00_00.msb'%m,'rb').read(); v=next(struct.unpack_from('<6f',b,q+0x20) for q,h in msb(b) if sj(b,q+h[0])==name)
    return (round(-v[0]*100,1),round(v[2]*100,1),round((v[1]-OFF)*100+up,1)),round((v[4]-90+180)%360-180,1)
def seal():
    P=cmsh.read(G+'props/deco/o1450_nx_portal/_cmn/o1450_nx_portal.cmsh')['pos']; c=(P.min(0)+P.max(0))/2; return where('m01_00','o1450_0000')[0][0],round(float(c[2])*100,1),round((float(c[1])-480)*100,1)
def ringpivots():
    import char_skel as K; S=K.load(G+'props/deco/o1450_symbols/_cmn/o1450_symbols.cskl'); W_=K.world(K.mats(S['scale'][None],S['quat'][None],S['trans'][None]),S['parent'])[0]; return [(round(float(W_[k,0,3])*100,2)+0.,0,1.2) for k in range(2,8)]
def firstsun(w,out):
    f=out+'../Ds/Data/look_%s.txt'%w; r=next((l.split() for l in open(f,encoding='utf8') if l[:2]=='U '),None) if os.path.exists(f) else None
    if not r: return (-45,0,0),(255,255,255)
    x,y,z=map(float,r[5:8]); return (round(math.degrees(math.asin(max(-1,min(1,z)))),3),round(math.degrees(math.atan2(y,x)),3),0),[round(255*(12.92*c if c<=.0031308 else 1.055*c**(1/2.4)-.055)) for c in map(float,r[2:5])]
def hits(m):
    b=open(G+'cp11demonssouls/dvdroot/map/mapstudio/%s_00_00.msb'%m,'rb').read(); return {sj(b,q+h[0]):b[q+h[28]] for q,h in msb(b) if h[2]==5}
def shape_file(f):
    try: return cmsh.read(f)
    except Exception:
        b=open(f,'rb').read(); i=b.find(b'0SOP'); base=i-8; blob=struct.unpack_from('<I',b,base-4)[0]; n=struct.unpack_from('<H',b,base)[0]; off_=size=None
        for k in range(n):
            o=i+24*k
            if b[o:o+4]==b'0SOP': off_,size=struct.unpack_from('<QQ',b,o+8)
        p=np.frombuffer(b,'<f4',size//4,base+off_).reshape(-1,3); io=base+blob; ni=struct.unpack_from('<I',b,io+4)[0]; w=4 if len(p)>65536 else 2; idx=np.frombuffer(b,'<u%d'%w,ni,io+8).astype(np.uint32); assert idx.max()<len(p); return dict(pos=p,idx=idx)
KEY={9:'c',10:'c',11:'e',19:'e',12:'w',13:'n',14:'n',15:'n',16:'n',17:'n',18:'n',20:'n',29:'n'}
def fkey(mat,shape,M):
    if re.search('trigger|mapaction',shape) or 'water_glowy' in mat: return 'n'
    m=re.sub(r'_mat\d*$','',mat); q=re.search(r'auto2?_[0-9a-f]{5,8}',mat); v=M.get(m,M.get(q[0]) if q else None)
    if v is None: v=M.get('auto2_f6b03091') if 'enemy_only' in mat else M.get('auto2_b133ecf5') if re.search('world_?fence',mat) else None
    return 'wca' if not v else stops(v) or 'n'
def stops(v):
    k=('w' if v&0x15 else 'e' if v&0x2a else '')+('c' if v>>21&1 else '')+('a' if v>>18&1 else ''); return k+('s' if v>>23&1 and not(k[:1]=='w' and len(k)>1) else '')
def standing(r,t): return r,tuple(round(v,2) for v in t[9:12])
def number(O,r,t,p):
    L=O.whole.get(standing(r,t)) or []; a=nm(p); f=lambda b:(b==a)*4+(re.sub('_[0-9a-f]{6,8}$','',b)==a)*3+(a.startswith(b) or b.startswith(a))*2+(a[:30]==b[:30]); i=max(range(len(L)),key=lambda i:f(L[i][0]),default=None)
    return L.pop(i)[1] if i is not None and f(L[i][0]) else None
CUBE=(np.array([[x,y,z] for x in(-50.,50.) for y in(-50.,50.) for z in(-50.,50.)]),np.array([0,2,1,1,2,3,4,5,6,5,7,6,0,1,4,1,5,4,2,6,3,3,6,7,0,4,2,2,4,6,1,3,5,3,7,5]))
SPAN={}
def span(p):
    if p not in SPAN:
        g=modules()['Boletaria'].model(res(p))[0]; q=cmsh.read(res(g))['pos']; SPAN[p]=q.min(0),q.max(0)
    return SPAN[p]
def whole(w,O,M,c,p,t,s,n,k,tag='tut_col'):
    base='/Game/%s/COL/'%w; mt=(c.txt('Behavior','CollisionMaterial') or '').split('/')[-1][:-5].lower(); f=c.get('Behavior','Filter','Block',0xd8970144); tag+=' brkb_%d'%k
    if n and not mt: return n,('tut_col','whole_%d'%k,place(t,W[w]['OFF']),turn(V(t[0:3]),V(t[6:9]),V(t[3:6])),V(s),'collision',tag,base+n+'/clean.'+n)
    q=stops(M.get(mt) or int.from_bytes(f or b'','little')) if M.get(mt) or f else 'wca'
    if not q: return None
    R=np.array(t[:9]).reshape(3,3)
    if n: a='brk_%s_%s'%(q,n); at,rt,sc=t[9:12],R,s
    else:
        a='brk_%s_box'%q; h=c.get('Shape') or b''; z=c.get('Shape','Size'); z=np.array(struct.unpack('<3f',z)) if z and len(z)==12 else np.ones(3); o=c.get('Offsets','PositionOffset'); o=np.array(struct.unpack('<3f',o)) if o else np.zeros(3)
        if (c.get('Shape',0x514ca531,'Type') or b'')!=bytes.fromhex('d8c2109c'): lo,hi=span(p); z=np.maximum((hi-lo)*z,.02); o=o+(lo+hi)/2
        y=c.get('Offsets',0x8753cc24); y=math.radians(struct.unpack('<3f',y)[1]) if y else 0.; at=(o*np.array(s))@R+np.array(t[9:12]); rt=np.array([[math.cos(y),0,-math.sin(y)],[0,1,0],[math.sin(y),0,math.cos(y)]])@R; sc=z*np.array(s)
        O.sh[base+a+'/clean.'+a]=CUBE
    if q!='wca': O.cut[w+'/'+a]=['%s=%s'%(q,base+a+'/clean.'+a)]
    return a,('tut_col','whole_%d'%k,place(np.r_[np.zeros(9),at],W[w]['OFF']),turn(V(rt[0]),V(rt[2]),V(rt[1])),V(sc),'collision',tag,base+a+'/clean.'+a)
def collision(w,O):
    import brk_props as P; M=ccmt(); c=W[w]; nf={}; shp={}; rows=[]; bad=collections.Counter(); BR=[]
    F=files(w)+[(r,wd(s)+'_cmn/'+r+'.cgpr') for s in c['sets'] for r in(s+'_everywhere',s+'_00_00_everywhere') if not c.get('alone')]
    if not c.get('alone'): F+=[(s+'_part01_collision',wd(s)+s+'_collision/_cmn/'+s+'_part01_collision.cgpr') for s in c['sets']]
    seen=set(); subs={}
    for r,f in F:
        if f in seen or not os.path.exists(f): continue
        seen.add(f)
        for x in P.tree(f):
            t,s=P.xform(x); nr=None
            if x.n=='Unbroken' and t and O.whole:
                md=next((m[0].decode() for k in x.c for m in[re.search(rb'\$/[ -~]*?\.cmdl',k.b[k.o:k.e])] if m),None); nr=number(O,r,t,md) if md else None
            for k in x.c:
                if k.cls!=0x9bfdbd2f: continue
                m=re.search(rb'\$/[ -~]+?\.ccol',k.b[k.o:k.e])
                if not m:
                    if nr is not None: BR.append((k,md,t,s,None,nr))
                    continue
                p=m[0].decode()
                if p not in nf:
                    q=res(p)[:-5]; g=q+'.cmsh' if os.path.exists(q+'.cmsh') else None
                    if not g and os.path.exists(q+'.cmdl'): g=next((res(z.decode()) for z in re.findall(rb'\$/[ -~]*?\.cmsh',open(q+'.cmdl','rb').read()) if os.path.exists(res(z.decode()))),None)
                    if not g: nf[p]=0; bad['no shape '+p]+=1; continue
                    try: a=shape_file(g)
                    except Exception as e: nf[p]=0; bad['unreadable '+p]+=1; continue
                    n=uniq(p,{v:a_ for a_,v in nf.items() if v},c['hash'] if 0 else 8); nf[p]=n; shp[n]=a
                if not nf[p]: continue
                if t is None: bad['without a place']+=1; continue
                if nr is not None: BR.append((k,md,t,s,nf[p],nr)); continue
                rows.append((nf[p],t,s,x.n,x.fl))
    H={}
    try:
        H=hits(c['sets'][0])
    except Exception as e: bad['no map file (%s)'%e]+=1
    def skip(n,m,fl):
        if 'skip' in c: return c['skip'](n,m,fl)
        return re.search('enemywall|fogdoor|mapaction',n+m,re.I) or re.match(r'^l\d{4}B',n) or off(fl) or n=='Unbroken' or (w in('Boletaria','Boletaria12','Nexus') and (re.match(r'o\d',n) or re.match(r'o\d',m)) and 'archstone_l_col' not in (m.lower() if w=='Nexus' else ''))
    base='/Game/%s/COL/'%w; used=set(); num=collections.defaultdict(set)
    for n,t,s,xn,fl in rows:
        if skip(xn,n,fl): continue
        used.add(n); O.add('tut_col','col_'+xn,place(t,c['OFF']),turn(V(t[0:3]),V(t[6:9]),V(t[3:6])),V(s),'collision','tut_col',base+n+'/clean.'+n)
        if re.match(r'h\d{4}',xn): k=H.get(xn,H.get(re.sub(r'_\d{4}$','',xn))); k is not None and num[n].add(k)
    for k,p,t,s,n,nr in BR:
        try: q=whole(w,O,M,k,p,t,s,n,nr)
        except Exception as e: bad['LEFT OUT the body of the breakable thing %s: %s'%(nm(p),repr(e)[:60])]+=1; continue
        if not q: continue
        O.add(*q[1][:2],q[1][2],q[1][3],q[1][4],*q[1][5:])
        if n and q[0]==n: used.add(n)
        elif n: O.sh[base+q[0]+'/clean.'+q[0]]=(shp[n]['pos'][:,[0,2,1]]*100,shp[n]['idx'])
    O.stand=sum(' brkb_' in a[3] for a in O.a)
    for n in sorted(used):
        a=shp[n]; O.sh[base+n+'/clean.'+n]=(a['pos'][:,[0,2,1]]*100,a['idx']); K={KEY.get(k,'wca') for k in num[n]}
        if K and K!={'wca'}: O.cut[w+'/'+n]=['n'] if 'n' in K else ['%s=%s'%(K.pop(),base+n+'/clean.'+n)]; continue
        G=collections.defaultdict(list)
        for u in a.get('subs',[]): G[fkey(u[0],n,M)].append(a['idx'][u[1]:u[1]+u[2]])
        if not G or set(G)=={'wca'}: continue
        L=[]
        for q,i in sorted(G.items()):
            if q=='n': continue
            i=np.concatenate(i); u,inv=np.unique(i,return_inverse=True); f='/Game/Ds/COLS/%s/%s__%s/clean.%s__%s'%(w,n,q,n,q); O.sh[f]=(a['pos'][u][:,[0,2,1]]*100,inv.reshape(-1)); L.append(q+'='+f)
        O.cut[w+'/'+n]=L or ['n']
    return rows,bad
def nexus_lamps(L,O):
    base=lambda n: re.sub(r'\d+$','',n); near=lambda a,b: a['kind']==b['kind'] and b['col'] and sum(abs(u-v) for u,v in zip(a['t'][9:12],b['t'][9:12]))<.06
    for l0 in L:
        if off(l0['fl']) or l0['kind']=='?' or not l0['col']: continue
        c=[x for x in L if near(l0,x)]; l=next((x for x in c if base(x['n'])==base(l0['n'])),c[0]); sp=l['kind']=='spot'; c=l['col']; mx=max(c[:3]) or 1; i=(l['i'] or [1000])[0]; teal=c[1]>c[0]; big=sp and i*mx>=100000; m=l['n'].lower(); b=min(260,4*(i*mx)**.4) if sp else min(420,i*.03*mx); warm=0; t=l['t']
        k=(0.45,1.,.8) if teal else [v/mx for v in c[:3]]
        if 'red_messages' in m: v=40
        elif '_gi' in m or 'fill' in m: v=.4*b
        elif big: v=1700
        elif teal: v=1.6*b
        else: v=.3*b; k=(1.,.5,.17); warm=1
        vs=(3. if big else .8 if sp else .25) if teal else .5; rad=8 if warm else 6 if not sp and not teal else 0
        P=['IntensityUnits=Lumens','Intensity=%.6f'%v,'LightColor='+colour(k),'AttenuationRadius=%.6f'%((l['range'] or [5])[0]*100),'VolumetricScatteringIntensity=%.6f'%vs,'SourceRadius=%g'%rad,'Mobility=Movable']
        if sp: P+=['OuterConeAngle=%.6f'%min(80,(l['cone'] or [45])[0]/2),'InnerConeAngle=0']
        if big: P+=['MegaLightsShadowMethod=VirtualShadowMap']
        x=V([-v for v in t[6:9]]); n=np.linalg.norm(x) or 1; x=[a/n for a in x]; t=l0['t']; x0=x; x=V([-v for v in t[6:9]]); n=np.linalg.norm(x) or 1; x=[a/n for a in x]; O.add('SpotLight' if sp else 'PointLight',l0['n'],place(t,480.),(math.degrees(math.atan2(x[2],math.hypot(x[0],x[1]))),math.degrees(math.atan2(x[1],x[0])),0) if sp else (0,0,0),folder='lights',props='\n'.join(P))
def circles(I,O):
    import scene; G=[]
    for x in I:
        if not x['t'] or not nm(x['p']).endswith('_sigils'): continue
        g,mt,_=scene.model(res(x['p'])); m=cmsh.read(res(g)); t=np.array(x['t']); P=(m['pos']*np.array(x['s']))@t[:9].reshape(3,3)+t[9:]
        for u in m['subs']:
            if 'sigil' not in mt.get(u[0],''): continue
            tr=m['idx'][u[1]:u[1]+u[2]].reshape(-1,3).astype(int); _,k=np.unique(np.round(P,3),axis=0,return_inverse=True); k=k.reshape(-1); par=list(range(k.max()+1))
            def top(a):
                while par[a]!=a: par[a]=par[par[a]]; a=par[a]
                return a
            for a,b,c in k[tr]: par[top(b)]=top(a); par[top(c)]=top(a)
            H=collections.defaultdict(list); [H[top(k[a[0]])].append(a) for a in tr]
            for h in H.values():
                h=np.array(h); q=P[h.reshape(-1)]; lo,hi=q.min(0),q.max(0); n=np.cross(P[h[:,1]]-P[h[:,0]],P[h[:,2]]-P[h[:,0]]).sum(0); G.append(((lo+hi)/2,n/(np.linalg.norm(n) or 1),np.linalg.norm(hi-lo)/2))
    x_,z_,_=seal(); G_=where('m01_00','o1450_0000')[0][2]; G.append((np.array([x_/100,G_/100+.35,z_/100]),np.array([0,1.,0]),2.2))
    for j,(c,n,r) in enumerate(G):
        p=c+n*(.35+.25*r); O.add('PointLight','circle_glow_%d'%j,(p[0]*100,p[2]*100,(p[1]-480)*100),folder='lights',props='IntensityUnits=Lumens\nIntensity=%.6f\nLightColor=%s\nAttenuationRadius=%.6f\nVolumetricScatteringIntensity=0.4\nSourceRadius=%.6f\nSpecularScale=0\nMobility=Movable'%(26*max(.5,r),colour((1.,.36,.07)),180+260*r,60*r))
LAYER={None:2,'#a7e787cf':5,'#a5e784a9':3,'#a4e78316':4}
def decals(w,DC,mn,O):
    h=W[w]['hash']; OFF=W[w]['OFF']; no=collections.Counter()
    if w=='Nexus':
        for d in DC:
            q=uniq(d['mat'],mn,h); t,s=d['t'],d['s']
            if not q.startswith('dcl_') or not re.search(rb'(_col|_ao)(_[0-9a-f]{8})?\.ctxr',open(res(d['mat']),'rb').read()): no[q]+=1; continue
            O.add('DecalActor',d['n'],place(t,OFF),turn(V([-v for v in t[6:9]]),V(t[0:3]),V(t[3:6])),folder='decals',asset='/Game/Nexus/MI/'+q+'_i',props='DecalSize=(X=%f,Y=%f,Z=%f)'%(max(5,s[2]*50),s[0]*50,s[1]*50))
        return no
    import brk_props as P; ex=collections.defaultdict(list)
    for r,f in files(w):
        for x in P.tree(f):
            for c in x.c:
                if not c.is_('Decal'): continue
                t,_=P.xform(x); f4=lambda h,d: c.flt(0xe211bce2,h,d=d); lay=c.get(0xe211bce2,0x786f1e52,0x09258d3b); al=c.get(0xe211bce2,'Alpha'); al=struct.unpack('<f',al[-4:])[0] if al and (len(al)==4 or P.fnv('Value')==struct.unpack_from('<I',al,6)[0]) else 1.
                if t: ex[x.n].append((t[9:12],min(1,al),[f4(h,0.) for h in(0x462b11a6,0x472b1339,0x442b0e80)],LAYER.get(lay and '#%08x'%struct.unpack('<I',lay)[0],2),c.int(0xe211bce2,0x52c7884c,d=0)))
    for d in DC:
        q=uniq(d['mat'],mn,h)
        if off(d['fl']): continue
        if q=='dcl_full_ao': no[q]+=1; continue
        t,s=d['t'],d['s']; e=min(ex[d['n']],key=lambda r:math.dist(r[0],t[9:12]),default=None)
        if not e: no['no numbers '+q]+=1; continue
        c=[t[9+i]-.5*s[2]*t[6+i] for i in range(3)]; K=[min(60000,round(s[i]*100))*128+round(min(1,max(0,e[2][i]))*127) for i in range(3)]
        O.add('DecalActor',d['n'],(c[0]*100,c[2]*100,(c[1]-OFF)*100),turn(V(t[6:9]),V(t[3:6]),V(t[0:3])),folder='decals',asset='/Game/Ds/dcl/MI_'+q,props='DecalSize=(X=%f,Y=%f,Z=%f)\nSortOrder=%d\nDecalColor=(R=%f,G=%f,B=%f,A=%f)'%(s[2]*50*4/3,s[1]*50,s[0]*50,e[3]*8+int(e[4]),*K,e[1]))
    return no
LIFT={'nx_floor_dias_b':.8,'pf_o1604_blanket':.5,'nx_platform_lg_a_l':-.5,'m01_00_sec02_entrancearches_arch_sm':-.5,'nx_arcade_f1_facade_arch_small':-.3,'bol_t3_stairs_01_lg_03_8534a2ed':.5,'m01_00_sec02_center_stair_sections':.5,'nx_arcade_wall_pillar':.3}
WET=re.compile(r'(?<!pit)_water|cathedralwater|room_blood|fluid_plane|waterlake|backwater')
FAR=re.compile(r'^(c\d{4}_|augite_of_souls|player_telescope|arrow_|hd_m_|bd_m_|am_m_|lg_m_)|plane_xz|^sky_base|^ground_base|^sphere_|^boletaria_mountains_|t2_torch_01|t1_brazier_0[12]|candle_01_[bcfgh]|firewood_log_0[15]')
def pieces(w,I,N,O):
    B=[]; dead=0; num={}; have=collections.defaultdict(set); [have[x['r'],x['brk']].add(x['n']) for x in I if x['brk']>=0 and x['p'] in N and x['t']]
    for x in I:
        k=(x['r'],x['brk'])
        if len(have.get(k,()))==2: num[k]=0
    order={}; [order.setdefault(x['r'],len(order)) for x in I]; num={k:i for i,k in enumerate(sorted(num,key=lambda k:(order[k[0]],k[1])))}
    OFF=W[w]['OFF']; drg=w=='TutorialDragon'; whole={(N[x['p']].split('_havok')[0],tuple(round(v,2) for v in x['t'][9:12])) for x in I if x['p'] in N and x['t'] and '_havok' not in N[x['p']]} if drg else ()
    for x in I:
        m=N.get(x['p']); t,s=x['t'],x['s']
        if not m or t is None or 'plane_xz' in m: continue
        if drg:
            if off(x['fl']) or (x['r'].endswith('everywhere') and re.match(FAR.pattern.split('|plane')[0],m)) or ('_havok' in m and (m.split('_havok')[0],tuple(round(v,2) for v in t[9:12])) in whole): continue
        elif re.search('shadow_?caster|occluder',m) or (w!='Nexus' and off(x['fl'])): continue
        far=x['r'].endswith('_everywhere') and w=='Tutorial'
        if far and (FAR.search(m) or off(x['fl'])): continue
        k=num.get((x['r'],x['brk']))
        if k is not None and x['n']=='Simulated': continue
        at=list(place(t,OFF)); tags=[]; P=[]
        if k is not None: tags.append('brk_%d'%k); O.whole[standing(x['r'],t)].append((m,k))
        if w=='Nexus' and m in LIFT: at[2]+=LIFT[m]; tags.append('lifted')
        if WET.search(m) or far: P.append('CollisionEnabled=NoCollision')
        if WET.search(m): P.append('CastShadow=False')
        if far: tags.append('vis22_vista')
        if re.match('o0301_archstone_p[bw]$|o0300_archstone$',m) and w=='Boletaria': P+=['bVisible=False','CollisionEnabled=NoCollision','@bHidden=True']
        if 'portal_collision' in m: P+=['bVisible=False','@bHidden=True']
        rt=turn(V(t[0:3]),V(t[6:9]),V(t[3:6]))
        if m=='deadsoldier': m+='_'+'ab'[dead%2]; dead+=1; rt=(0,rt[1],0); P.append('CollisionEnabled=NoCollision')
        B.append(['StaticMeshActor',m,at,rt,V(s),x['r'],tags,'/Game/%s/SM/%s/clean.%s'%(w,m,m),P])
    O.brk=len(num)
    for c,m,at,rt,sc,r,tg,a,P in B: O.add(c,m,at,rt,sc,r,' '.join(tg),a,'\n'.join(P))
PLAIN='FogDensity=0.03\nFogHeightFalloff=0.02\nFogInscatteringLuminance=(R=0.01,G=0.01,B=0.01,A=1)\nFogMaxOpacity=0.8'
def single(w,O,L,out=''):
    sky=lambda y,i,c='': O.add('SkyLight','SkyLight',(0,y,6000),props='bRealTimeCapture=True\nbLowerHemisphereIsBlack=False\nMobility=Movable\nIntensity=%g'%i+c)
    pp=lambda s: O.add('PostProcessVolume','PostProcessVolume',(0,0,0),props='@bUnbound=True\n@Settings=('+','.join('bOverride_%s=True,%s=%s'%(k,k,v) for k,v in s)+')')
    fog=lambda at,p: O.add('ExponentialHeightFog','ExponentialHeightFog',at,props='bEnableVolumetricFog=True\n'+p); g=lambda v:'(X=%g,Y=%g,Z=%g,W=1)'%(v,v,v)
    if w=='Nexus':
        pp([('AmbientCubemapTint','(R=0.62,G=0.85,B=0.75,A=1)'),('AmbientCubemapIntensity','0.05'),('BloomIntensity','0.75'),('AutoExposureMinBrightness','-2'),('AutoExposureMaxBrightness','-2'),('AutoExposureBias','0'),('MotionBlurAmount','0'),('LumenSceneDetail','2')]); O.a[-1]=O.a[-1][:5]+(O.a[-1][5][:-1]+',AmbientCubemap="/Script/Engine.TextureCube\'/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube\'")',)+O.a[-1][6:]
        fog((0,0,-500),'FogDensity=0.03\nFogHeightFalloff=0.01\nFogInscatteringLuminance=(R=0.004,G=0.01,B=0.009,A=1)\nVolumetricFogAlbedo=(B=195,G=205,R=185,A=255)\nVolumetricFogExtinctionScale=1.6')
        O.add('StaticMeshActor','o1450_nx_portal_collision',(0,0,-48000),folder='seal',asset='/Game/Nexus/SM/o1450_nx_portal_collision/clean.o1450_nx_portal_collision',props='bVisible=False\n@bHidden=True')
        O.add('PlayerStart','PlayerStart',(0,800,-471),(0,-90,0)); O.add('PlayerStart','Start_king',where('m01_00','c0000_0004',100,480)[0],(0,180,0),props='@PlayerStartTag=king')
        O.add('DsArchstone','archstone_small_king',where('m01_00','o1000_0000',98,480)[0],props='@Level=/Game/Boletaria/Boletaria\n@Screen=/Game/Travel/T_travel.T_travel\n@Loading=/Game/Travel/T_load_bol.T_load_bol')
        M=lambda n:'/Game/Nexus/SM/%s/clean.%s'%(n,n); Pv=ringpivots(); se=seal()
        O.add('NexusSeal','seal',se,folder='seal',props='\n'.join(['@RingMeshes=('+','.join(M('seal_ring_%d'%b) for b in range(2,8))+')','@RingPivots=('+','.join('(X=%g,Y=%g,Z=%g)'%p for p in Pv)+')','@RingTurns=(0.12,-0.2,0.28,-0.36,-0.5,0.5)','@WaterMesh='+M('o1450_nx_portal'),'@WaterMaterial=/Game/Nexus/M/M_seal_water.M_seal_water','@WaterOffset=(X=%g,Y=%g,Z=%.8g)'%(-se[0],-se[1],-48000-se[2])]))
    if w=='Tutorial': sky(0,.5); pp([('ColorSaturation',g(.9)),('BloomIntensity','0.5'),('AutoExposureMinBrightness','-1'),('AutoExposureMaxBrightness','-1'),('MotionBlurAmount','0.15')]); fog((0,0,300),PLAIN+'\nVolumetricFogDistance=8000')
    if w=='TutorialDragon': sky(-25000,.5); fog((0,-25000,0),'VolumetricFogDistance=8000'); at,ya=where('m08_02','c0000_0000',92); O.add('PlayerStart','PlayerStart_m08_02',at,(0,ya,0))
    if w=='Boletaria':
        sky(0,5,'\nLightColor=(B=255,G=255,R=255,A=255)'); pp([('ColorSaturation',g(.82)),('ColorContrast',g(1.06)),('BloomIntensity','0.6'),('AutoExposureMinBrightness','0.7'),('AutoExposureMaxBrightness','0.7'),('MotionBlurAmount','0.15')]); fog((0,0,1800),PLAIN+'\nVolumetricFogDistance=12000')
        O.add('StaticMeshActor','sky_base',(0,0,0),sc=(4000,)*3,asset='/Game/Boletaria/SM/sky_base/clean.sky_base',props='CollisionEnabled=NoCollision\nCastShadow=False\nbVisibleInRayTracing=False\nbAffectDynamicIndirectLighting=False\nbAffectDistanceFieldLighting=False')
        at,ya=where('m02_00','c0000_0001',100); O.add('PlayerStart','Start',at,(0,ya,0))
        for n,at in(('archstone_start',where('m02_00','o0301_0000',44.5)[0]),('archstone_phalanx',where('m02_00','o0300_0001',44)[0])): O.add('DsArchstone',n,at,props='@Level=/Game/Nexus/Nexus\n@Arrive=king\n@bMenu=False\n@Reach=220\n@Screen=/Game/Travel/T_travel.T_travel\n@Loading=/Game/Travel/T_load_nexus.T_load_nexus')
    if w!='Nexus':
        at,lux,angle={'Tutorial':((0,0,5000),3,1),'TutorialDragon':((0,-25000,5000),3,1),'Boletaria':((0,0,6000),.22,12)}[w]; turn_,c=firstsun(w,out)
        O.add('DirectionalLight','Sun',at,turn_,props='Mobility=Movable\nIntensity=%g\nLightColor=(B=%d,G=%d,R=%d,A=255)\nLightSourceAngle=%g'%(lux,*c[::-1],angle)+('\nbAtmosphereSunLight=False\nVolumetricScatteringIntensity=0.6' if w=='Boletaria' else ''))
def walking(w,out):
    V_=[];T_=[];drop=[]; nv=0
    for m in W[w]['sets']:
        d=G+'cp11demonssouls/dvdroot/map/%s_00_00/%s_00_00.nvmbnd'%(m,m); b=open(G+'cp11demonssouls/dvdroot/map/mapstudio/%s_00_00.msb'%m,'rb').read(); used={}
        for q,h in msb(b): h[2]==8 and used.setdefault(sj(b,q+h[0])[:7],struct.unpack_from('<6f',b,q+0x20))
        f=open(d,'rb').read(); st=24 if struct.unpack_from('<I',f,12)[0]&4 else 20
        for i in range(struct.unpack_from('<I',f,0x10)[0]):
            _,sz,of,_,no=struct.unpack_from('<5I',f,0x20+i*st); k=sj(f,no).replace('/','\\').split('\\')[-1]; q=used.get(k[:7])
            if q is None: continue
            x=f[of:of+sz]; h=struct.unpack_from('<9I',x,0); v=np.frombuffer(x,'<f4',h[1]*3,h[4]).reshape(-1,3).astype(float); t=np.frombuffer(x,'<i4',h[2]*7,h[6]).reshape(-1,7).copy(); nt=len(T_); t[:,:3]+=nv; t[:,3:6][t[:,3:6]>=0]+=nt
            if any(abs(z)>1e-4 for z in q) and len(v): a=np.radians(q[4]); v=np.stack([v[:,0]*np.cos(a)+v[:,2]*np.sin(a),v[:,1],-v[:,0]*np.sin(a)+v[:,2]*np.cos(a)],1)+np.array(q[:3])
            drop+=[nt+j for j in np.nonzero(t[:,6].astype(np.int64)&0x10000000)[0]]; V_+=v.tolist(); T_+=t[:,:6].tolist(); nv+=len(v)
    V_=np.array(V_); P=np.stack([-V_[:,0]*100,V_[:,2]*100,(V_[:,1]-W[w]['OFF'])*100],1); t=np.array(T_)
    E=[(i,j) for i in range(len(t)) for j in range(3) if t[i,3+j]<0]; A=np.array([P[t[i,j]] for i,j in E]); C=np.array([P[t[i,(j+1)%3]] for i,j in E]); M=(A+C)/2
    for a,(i,j) in enumerate(E):
        if t[i,3+j]>=0: continue
        d=np.minimum(np.linalg.norm(A-C[a],axis=1)+np.linalg.norm(C-A[a],axis=1),np.linalg.norm(M-M[a],axis=1)*2); d[a]=1e9
        for c in np.argsort(d)[:4]:
            if d[c]<120 and E[c][0]!=i: t[i,3+j]=E[c][0]; break
    open(out+'nav_%s.bin'%w,'wb').write(struct.pack('<ii',len(P),len(t))+P.astype('<f4').tobytes()+t.astype('<i4').tobytes()); return w+''.join(' %d'%j for j in sorted(drop)),len(t)
def make(w,out,say=lambda x:None):
    T0=time.time(); O=Out(); I=[];L=[];DC=[]
    for r,p in files(w): a,b,c=room(r,p); I+=a; L+=b; DC+=c
    say(.2); mn={}; N=names(w,I,mn); say(.5); t1=time.time(); no=decals(w,DC,mn,O)
    if w=='Tutorial':
        J=[]; [J.extend(room(r,wd(r[:6])+'_cmn/'+r+'.cgpr')[0]) for r in('m08_00_everywhere','m08_01_everywhere')]; NE=names(w,J); pieces_far=(J,NE)
    pieces(w,I,N,O)
    if w=='Tutorial':
        n=O.brk; pieces(w,*pieces_far,O); O.brk=n
    t2=time.time(); say(.6); rows,bad=collision(w,O) if w!='TutorialDragon' else ([],{}); w=='Nexus' and (nexus_lamps(L,O),circles(I,O)); single(w,O,L,out); say(.9); O.write(out+w+'.dsl.part'); os.replace(out+w+'.dsl.part',out+w+'.dsl')
    O.told='%s: %s | breakables %d (%d with a body of their own) | shapes %d, filter rows %d | %.1f MB | seconds: names %.0f, pieces and decals %.0f, collision %.0f'%(w,dict(collections.Counter(a[0] for a in O.a)),O.brk,getattr(O,'stand',0),len(O.sh),len(O.cut),os.path.getsize(out+w+'.dsl')/1e6,t1-T0,t2-t1,time.time()-t2)+'\n  decals left out %s | collision %s'%(dict(no),dict(list(dict(bad).items())[:6])); return O,N
def check(w,O):
    import t3d; A=t3d.read(w); key=lambda s:s.strip('"').split("'")[1] if "'" in s else s.strip('"')
    def short(p): q=p.split('/'); return q[4] if len(q)>4 and q[3] in('SM','SM_fix','COL') else p.split('/')[-1].split('.')[-1]
    old=collections.defaultdict(list); new=collections.defaultdict(list)
    for a in A:
        c={}; [c.update(q['p']) for n,q in a['c'].items() if q['cls'].endswith('Component') and not re.search('Billboard|Arrow',q['cls'])]; cls=a['cls']; tg=sorted(v.strip('"') for k,v in a['p'].items() if k.startswith('Tags('))
        if cls=='StaticMeshActor':
            if 'flames' in a['p'].get('FolderPath',''): old['flame (taken out at the start by DsScene)'].append(None); continue
            if 'tut_col' in tg: cls='tut_col'
        g=t3d.vec; old[cls].append((short(key(c.get('StaticMesh',c.get('DecalMaterial','')))),g(c.get('RelativeLocation')),g(c.get('RelativeRotation')),g(c.get('RelativeScale3D'),(1,1,1)),tg,c,a))
    for a in O.a: new[a[0]].append((short(a[4]) if a[4] else '',a[6],a[7],a[8],sorted(a[3].split()),dict(l.split('=',1) for l in a[5].split('\n') if l),a))
    class KD:
        def __init__(s,P):
            s.P=P; s.g=collections.defaultdict(list); [s.g[tuple(int(v//10) for v in p)].append(i) for i,p in enumerate(P)]
        def query_ball_point(s,p,r):
            c=[int(v//10) for v in p]; return [i for a in(-1,0,1) for b in(-1,0,1) for d in(-1,0,1) for i in s.g.get((c[0]+a,c[1]+b,c[2]+d),()) if math.dist(s.P[i],p)<r]
    def q(r): p,y,z=[math.radians(v) for v in r]; cp,sp,cy,sy,cr,sr=math.cos(p),math.sin(p),math.cos(y),math.sin(y),math.cos(z),math.sin(z); return np.array([[cp*cy,cp*sy,sp],[sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp],[-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp]])
    for k in sorted(set(old)|set(new)):
        o,n=old.get(k,[]),new.get(k,[])
        if not o or not n or o[0] is None: print('  %-46s today %5d, ours %5d'%(k,len(o),len(n))); continue
        cls_=k; DF=dict(AttenuationRadius='1000',SourceRadius='0',InnerConeAngle='0',OuterConeAngle='44',LightColor='(B=255,G=255,R=255,A=255)',bVisible='True',CastShadow='True'); tr=KD([x[1] for x in o]); st=collections.Counter(); used=set(); lost=collections.Counter(); prop=collections.Counter(); ex={}; un=collections.Counter()
        for x in n:
            c=[i for i in tr.query_ball_point(x[1],2.5) if i not in used and o[i][0].lower()[:60]==x[0].lower()[:60]]
            if not c: lost[x[0]]+=1; continue
            i=min(c,key=lambda i:(math.dist(o[i][1],x[1])>.05,np.abs(q(o[i][2])-q(x[2])).sum())); used.add(i); y=o[i]; st['found']+=1; st['place']+=math.dist(y[1],x[1])<.02; st['turn']+=np.abs(q(y[2])-q(x[2])).max()<.002; st['scale']+=max(abs(a-b) for a,b in zip(y[3],x[3]))<1e-3; st['tags']+=y[4]==x[4]
            for pn in set(y[5])|set(x[5]):
                if pn in('StaticMesh','StaticMeshDerivedDataKey','DecalMaterial','AttachParent','Brush','BrushBodySetup') or pn.startswith(('Relative','@','Override')) or pn in('AreaClass','bUseDefaultCollision') or cls_=='PostProcessVolume' and pn=='BodyInstance' or (k=='tut_col'): continue
                a,b=y[5].get(pn,DF.get(pn)),x[5].get(pn,DF.get(pn)); fa=[float(v) for v in re.findall(r'-?\d+\.?\d*(?:e-?\d+)?',a or '')]; fb=[float(v) for v in re.findall(r'-?\d+\.?\d*(?:e-?\d+)?',b or '')]
                if pn=='BodyInstance': a,b='CollisionEnabled=NoCollision' if 1 else a,x[5].get('CollisionEnabled') and 'CollisionEnabled=NoCollision'
                elif pn=='CollisionEnabled': continue
                same=a==b or (len(fa)==len(fb)>0 and all(abs(u-v)<=max(1.01 if 'Color=' in pn+'=' and k!='DecalActor' else .02,abs(u)*1e-4) for u,v in zip(fa,fb)))
                prop[pn,same]+=1; same or ex.setdefault(pn,(x[0] or x[6][1],a,b))
        for i,y in enumerate(o):
            if i not in used: un[y[0] or str(y[6]['p'].get('ActorLabel'))]+=1
        print('  %-20s today %5d ours %5d | found %5d place %5d turn %5d scale %5d tags %5d'%(k,len(o),len(n),*[st[q_] for q_ in('found','place','turn','scale','tags')])); lost and print('       only ours',sum(lost.values()),lost.most_common(12)); un and print('       only today',sum(un.values()),un.most_common(12))
        for pn in sorted({p for p,_ in prop}): prop[pn,False] and print('       %s: same %d, different %d, e.g. %s'%(pn,prop[pn,True],prop[pn,False],ex[pn]))
def convert(game,out,say=lambda p,t:None,worlds=tuple(W)):
    global G; G=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; os.makedirs(out,exist_ok=True); rep={}; links=[]
    for k,w in enumerate(worlds):
        O,_=make(w,out,lambda x: say((k+x)/len(worlds),'Places, walls and lamps of '+{'Nexus':'the Nexus','Boletaria':'Boletaria 1-1','TutorialDragon':"the Dragon God's hall",'Tutorial':'the Tutorial'}[w])); rep[w]=O.told
        if w!='TutorialDragon': l,n=walking(w,out); links.append(l); O.told+='\n  walking mesh %d triangles, %d drops'%(n,l.count(' ')); rep[w]=O.told
        if '--check' in sys.argv: print(O.told); check(w,O)
    open(out+'navlink.txt','w',newline='\n').write('\n'.join(l for l in links if ' ' in l)+'\n'); say(1.,'Places, walls and lamps'); return rep
def piece_names(game,w):
    global G; G=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; I=[x for r,p in files(w) for x in room(r,p)[0]]; N=names(w,I)
    if w=='Tutorial': J=[x for r in('m08_00_everywhere','m08_01_everywhere') for x in room(r,wd(r[:6])+'_cmn/'+r+'.cgpr')[0]]; N={**names(w,J),**N}
    return N
if __name__=='__main__':
    o=dict(a[2:].split('=',1) for a in sys.argv[1:] if a.startswith('--') and '=' in a); L=[a for a in sys.argv[1:] if a in W] or list(W); rep=convert(o.get('game','F:/Demonssouls'),o.get('out',os.path.join(H_,'out')),worlds=L)
    if '--check' not in sys.argv: print('\n'.join(rep.values()))
