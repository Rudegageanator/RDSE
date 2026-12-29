import sys,os,re,json,struct,glob,collections
R='E:/DemonsSouls/source/nexus_ue/'; T=R+'tools/'; sys.path.insert(0,T); sys.setrecursionlimit(200000)
import numpy as np, sh_trace as S
D='E:/DemonsSouls/data/'; H='E:/DemonsSouls/cache/hlsl/'; OUT=R+'export_mats6/'
NM=json.load(open(T+'lv_names.json')); PAT=re.compile(r'lava|organic_web|deco_gems|wall_sewer_01_dmg')
REF={'head':'/Game/Ds/MI/cc_m_head','m_hairstyle_buzzcut':'/Game/Ds/MI/m_hairstyle_buzzcut','default_cc_hair_m_wavy':'/Game/Ds/MI/default_cc_hair_m_wavy','c4021_silverskeleton_eyes':'/Game/Ds/MI/c4021_silverskeleton_eyes','c4022_blackskeleton_eyes':'/Game/Ds/MI/c4022_blackskeleton_eyes'}
EXTRA=re.compile(r'^(black_bg|obj_tol_monk_throne_glass|cmn_bol_falseinterior_room_b|m02_fallen_leaves_a_1|m02_handrail_1|m06_wall01_1|'+'|'.join(REF)+')$')
def cmat(p):
    f=D+'materials/'+p[2:].replace('/****/','/_cmn/')
    if not os.path.exists(f): f=(glob.glob(D+'materials/'+glob.escape(p[2:]).replace('/\\*\\*\\*\\*/','/*/'))+glob.glob(D+'materials/'+p[2:].replace('/****/','/*/'))+[f])[0]
    b=open(f,'rb').read(); n=b[0x20]; sh=b[0x21:0x21+n].decode(); tx=[]; j=0x21+n
    while True:
        i=b.find(b'.ctxr',j)
        if i<0: break
        st=b.rfind(b'$/',j,i); tx.append(b[st:i+5].decode().split('/')[-1][:-5]); j=i+5
    if tx: i=b.rfind(b'.ctxr')+5
    else: i=b.find(b'.csdr')+5+4+8*struct.unpack_from('<I',b,b.find(b'.csdr')+5)[0]+4
    z=struct.unpack_from('<I',b,i)[0]; z=min(z,len(b)-i-4); c=list(struct.unpack_from('<%df'%(z//4),b,i+4))
    return dict(file=f,csdr=sh,tex=tx,const=[float('%.7g'%x) for x in c],block=z)
_bins=None
def programs(csdr):
    global _bins
    sys.path.insert(0,'E:/DemonsSouls/source/tools'); import allshaders as Q
    out={}
    for var in('_trinity',''):
        p=D+'shaders/'+csdr[2:].replace('/****/','/_ps5/')[:-5]+var+'.csdr'
        if not os.path.exists(p): continue
        progs=[code for o,code,hdr in Q.parse_csdr(open(p,'rb').read())]
        if _bins is None:
            _bins=collections.defaultdict(list)
            for e in os.scandir('E:/DemonsSouls/cache/shaders'):
                if e.name.endswith('.bin'): _bins[e.stat().st_size].append(e.path)
        for i,code in enumerate(progs):
            if i in out: continue
            for f in _bins.get(len(code),[]):
                if open(f,'rb').read()==code and os.path.exists(H+os.path.basename(f)[:-4]+'.hlsl'): out[i]=os.path.basename(f)[:-4]; break
        out['count']=len(progs) if 'count' not in out else out['count']
    return out
class Unsupported(Exception): pass
num=S.num
def isE(x): return isinstance(x,S.E)
def has_tex(x,seen=None):
    seen=set() if seen is None else seen
    if not isE(x) or x.id in seen: return False
    seen.add(x.id); return x.op.startswith('tex') or any(has_tex(y,seen) for y in x.a if isE(y))
def leaf(x):
    if not isE(x): return None
    if x.op in('lo16','hi16') and isE(x.a[0]) and x.a[0].op.startswith('.') and isE(x.a[0].a[0]) and x.a[0].a[0].op=='vtx':
        return ('uv',x.a[0].a[0].a[0].op,x.a[0].op[1],x.op)
    if x.op.startswith('.') and isE(x.a[0]) and re.match(r'i?a\d+$',x.a[0].op): return ('uv',x.a[0].op,x.op[1],'f')
    if x.op=='*':
        k,y=(x.a[0],x.a[1]) if num(x.a[0]) else (x.a[1],x.a[0])
        if num(k) and isE(y) and abs(k-1/255)<1e-6:
            sh=0; z=y
            if z.op=='&' and num(z.a[1]) and z.a[1]==255: z=z.a[0]
            if z.op=='>>' and num(z.a[1]): sh=z.a[1]; z=z.a[0]
            if isE(z) and z.op.startswith('.') and isE(z.a[0]) and z.a[0].op=='vtx': return ('col',z.a[0].a[0].op,z.op[1],sh//8)
        if num(k) and isE(y) and abs(k-1/65535)<1e-9 and y.op=='sdwa_sel':
            z=y.a[0]
            if isE(z) and z.op.startswith('.') and isE(z.a[0]) and z.a[0].op=='vtx': return ('col',z.a[0].a[0].op,z.op[1],int(y.a[1])-4)
    return None
def walk(x,f,seen=None):
    seen=set() if seen is None else seen
    if not isE(x) or x.id in seen: return
    seen.add(x.id); f(x)
    if leaf(x) is None:
        for y in x.a:
            if isE(y): walk(y,f,seen)
            elif isinstance(y,tuple): [walk(z,f,seen) for z in y]
def base(x):
    k=leaf(x)
    if k: return k
    if not isE(x) or x.op.startswith('tex'): return None
    for y in x.a:
        if isE(y) and not has_tex(y):
            b=base(y)
            if b: return b
    return None
class Ctx:
    def __init__(s,cb,texnames):
        s.cb=cb; s.tn=texnames; s.lines=[]; s.names={}; s.rows=set(); s.slots=set(); s.uv={}; s.col={}; s.time=False
    def plan(s,roots):
        pairs={}; cols=set(); texs=[]
        def f(x):
            if x.op.startswith('tex'): texs.append(x)
            k=leaf(x)
            if k and k[0]=='col': cols.add(k)
        for r in roots: walk(r,f)
        for t in texs:
            sl=s.slot(t.a[0]); bu=base(t.a[1]); bv=base(t.a[2])
            if not bu or not bv: raise Unsupported('picture %s read with no vertex UV'%sl)
            pairs.setdefault((bu,bv),set()).add(sl)
        P=sorted(pairs,key=lambda p:(not any('_nml' in s.tn[k] for k in pairs[p]),str(p)))
        if len(P)>2: raise Unsupported('more than two UV pairs %s'%P)
        for i,(u,v) in enumerate(P): s.uv[u]='UV%d.x'%i; s.uv[v]='UV%d.y'%i
        for i,k in enumerate(sorted(cols,key=lambda k:(k[1],k[2],k[3]))): s.col[k]='VC.'+'rgba'[i]
        s.nuv=len(P); return s
    def slot(s,tnode):
        lb=S.label(tnode,s.cb) if isE(tnode) else None
        if not lb or not re.match(r'T\d+$',lb): raise Unsupported('picture not from the material record')
        return int(lb[1:])
    def lit(s,x):
        if isinstance(x,bool): raise Unsupported('bool')
        return '%.9g'%x if ('.' in '%.9g'%x or 'e' in '%.9g'%x) else '%.9g.0'%x
    def e(s,x):
        if num(x): return s.lit(float(x))
        if isinstance(x,S.P2): return s.e(x.x)
        if not isE(x): raise Unsupported(type(x).__name__)
        if x.id in s.names: return s.names[x.id]
        k=leaf(x)
        if k:
            if k[0]=='uv':
                if k not in s.uv: raise Unsupported('vertex value %s not used as UV'%(k,))
                return s.uv[k]
            if k not in s.col: raise Unsupported('colour %s'%(k,))
            return s.col[k]
        lb=S.label(x,s.cb)
        if lb:
            if lb.startswith('MAT+'):
                n=int(lb[4:]); s.rows.add(n//16); return 'R%d.%s'%(n//16,'xyzw'[(n%16)//4])
            if lb=='FRM+768': s.time=True; return 'Time'
            raise Unsupported(lb)
        a=x.a; o=x.op
        if o.startswith('tex'):
            sl=s.slot(a[0]); s.slots.add(sl)
            uv='float2(%s, %s)'%(s.e(a[1]),s.e(a[2]))
            ex='Texture2DSample(T%d, T%dSampler, %s)'%(sl,sl,uv) if o=='tex' else 'Texture2DSampleLevel(T%d, T%dSampler, %s, %s)'%(sl,sl,uv,s.e(a[3])) if o=='texl' else None
            if not ex: raise Unsupported(o)
            nm='s%d'%x.id; s.lines.append('float4 %s = %s;'%(nm,ex)); s.names[x.id]=nm; return nm
        if o.startswith('.'):
            if isE(a[0]) and a[0].op.startswith('tex'): return '%s.%s'%(s.e(a[0]),o[1])
            raise Unsupported('component of '+str(a[0].op if isE(a[0]) else a[0]))
        if o=='sel':
            c,b,d=a
            if isinstance(c,bool): ex=s.e(b)
            else: ex='((%s) ? (%s) : (%s))'%(s.e(c),s.e(b),s.e(d))
        elif o in('+','-','*','/'): ex='(%s %s %s)'%(s.e(a[0]),o,s.e(a[1]))
        elif o in('<','<=','>','>=','==','!='): ex='(%s %s %s)'%(s.e(a[0]),o,s.e(a[1]))
        elif o=='neg': ex='(-%s)'%s.e(a[0])
        elif o=='rcp': ex='(1.0 / %s)'%s.e(a[0])
        elif o in('saturate','rsqrt','sqrt','log2','exp2','abs','floor','round','max','min','clamp'): ex='%s(%s)'%(o,', '.join(s.e(y) for y in a))
        elif o in('frac','fract_f32'): ex='frac(%s)'%s.e(a[0])
        elif o=='med3_f32': p,q,r=[s.e(y) for y in a]; ex='max(min(%s, %s), min(max(%s, %s), %s))'%(p,q,p,q,r)
        else: raise Unsupported(o)
        nm='v%d'%x.id; s.lines.append('float %s = %s;'%(nm,ex)); s.names[x.id]=nm; return nm
def bytes_of(n,d):
    if not isE(n): return d
    if n.op=='|': [bytes_of(y,d) for y in n.a]
    elif n.op=='&': bytes_of(n.a[0],d)
    elif n.op=='<<' and num(n.a[1]): d.setdefault(int(n.a[1])//8,n.a[0])
    elif n.op=='clamp': d.setdefault(0,n)
    return d
def inner(c):
    while isE(c) and c.op in('clamp','round'): c=c.a[0]
    return c
def unsrgb(v):
    if isE(v) and v.op=='*' and num(v.a[0]) and v.a[0]==255:
        w=v.a[1]
        if isE(w) and w.op=='exp2' and isE(w.a[0]) and w.a[0].op=='*' and abs(w.a[0].a[0]-0.454545)<1e-4 and w.a[0].a[1].op=='log2' and w.a[0].a[1].a[0].op=='abs': return w.a[0].a[1].a[0].a[0]
    return None
def unbyte(v):
    if num(v): return v/255
    if isE(v) and v.op=='*' and num(v.a[0]) and v.a[0]==255: return v.a[1]
    return None
def tangent_normal(roots,ctx):
    found=[]
    def f(x):
        if x.op=='sqrt' and isE(x.a[0]) and x.a[0].op=='max' and isE(x.a[0].a[1]) and x.a[0].a[1].op=='-' and num(x.a[0].a[1].a[0]) and x.a[0].a[1].a[0]==1:
            q=x.a[0].a[1].a[1]
            if isE(q) and q.op=='+' and all(isE(y) and y.op=='*' and y.a[0] is y.a[1] for y in q.a): found.append((q.a[0].a[0],q.a[1].a[0]))
    for r in roots: walk(r,f)
    if not found: return None
    a,b=found[0]
    def chan(z):
        c=[]
        walk(z,lambda y: c.append(y.op) if y.op in('.x','.y') and isE(y.a[0]) and y.a[0].op.startswith('tex') else None)
        return c[0] if c else ''
    return (a,b) if chan(a)=='.x' or chan(b)=='.y' else (b,a)
def gbuffer(h,cb,tn):
    O,bad,first=S.run(h,collapse=True)
    if bad: raise Unsupported('%d statements not understood'%bad)
    B0=bytes_of(O[0][0],{}); B1=bytes_of(O[1][0],{})
    alb=[unsrgb(inner(B0[k])) for k in(0,1,2)]
    if any(a is None for a in alb): raise Unsupported('colour bytes')
    rg=unbyte(inner(B1.get(3)))
    roots=alb+[rg]; nrm=tangent_normal([O[1][0]],None); ems=list(O[5][:3]) if 5 in O else []
    if nrm: roots+=list(nrm)
    roots+=[y for y in ems if isE(y)]
    c=Ctx(cb,tn).plan([y for y in roots if isE(y)])
    A=[c.e(y) for y in alb]; Rg=c.e(rg) if rg is not None else '0.5'
    N=(c.e(nrm[0]),c.e(nrm[1])) if nrm else None; Em=[c.e(y) for y in ems] if ems else None
    body=c.lines+['Rough = %s;'%Rg]
    body.append('Nrm = float3(%s, %s, sqrt(max(0.0, 1.0 - %s*%s - %s*%s)));'%(N[0],N[1],N[0],N[0],N[1],N[1]) if N else 'Nrm = float3(0.0, 0.0, 1.0);')
    body.append('Ems = %s;'%('float3(%s, %s, %s) * 1000.0 * Nit / max(Eye, 1e-10)'%tuple(Em) if Em else 'float3(0.0, 0.0, 0.0)'))
    body+=['Opac = 1.0;','return float3(%s, %s, %s);'%tuple(A)]
    return dict(body=body,rows=sorted(c.rows),slots=sorted(c.slots),uv=c.nuv,vc=len(c.col),time=c.time,emissive=bool(Em),blend='opaque')
def web_a(h,cb,tn):
    O,bad,first=S.run(h,collapse=True); o=O[0]; c=Ctx(cb,tn); orig=c.e; import types
    def e(s,x):
        if isE(x) and x.id not in s.names:
            lb=S.label(x,s.cb); k=leaf(x)
            if lb and lb.startswith('FRM') and lb!='FRM+768': return 'VIEW'
            if k==('uv','a1','w','hi16'): return 'UV0.x'
            if k==('uv','a3','x','lo16'): return 'UV0.y'
            if k and k[0]=='col': return 'VC.r'
            if k: return 'VIEW'
            if x.op.startswith('.') and not(isE(x.a[0]) and x.a[0].op.startswith('tex')): return 'VIEW'
        return orig(x)
    c.e=types.MethodType(e,c); Op=c.e(o[3]); keep=[]; dirty=set(); off=[]
    for l in c.lines:
        n,x=re.match(r'float4? (\w+) = (.*);$',l).groups(); w=set(re.findall(r'\w+',x))
        if 'VIEW' in w or w&dirty:
            if re.search(r'\bUV0\.[xy]\b',x) and '+' in x: ax=re.search(r'UV0\.([xy])',x)[1]; keep.append('float %s = (UV0.%s + R8.x * VTS.%s);'%(n,ax,ax)); off.append(ax); continue
            dirty.add(n); continue
        keep.append(l)
    assert sorted(off)==['x','y'],off
    c.rows|={2,3,8}
    body=['float3 VTS = normalize(mul(Parameters.TangentToWorld, Parameters.CameraVector));']+keep
    alb,em,rg=lit_rows(o,cb); M=lambda n: (c.rows.add(n//16),'R%d.%s'%(n//16,'xyzw'[(n%16)//4]))[1]; c.lines=[]
    try: Rg=c.e(rg[0]); extra=list(c.lines)
    except Unsupported: Rg='0.5'; extra=[]
    body+=extra+['Rough = saturate(%s);'%Rg,'Nrm = float3(0.0, 0.0, 1.0);','Ems = float3(%s, %s, %s) * Nit / max(Eye, 1e-10);'%tuple(M(n) for n in em),'Opac = saturate(%s);'%Op,'return float3(%s, %s, %s);'%tuple(M(n) for n in alb)]
    return dict(body=body,rows=sorted(c.rows),slots=sorted(c.slots),uv=1,vc=1,time=True,emissive=True,blend='translucent',bad_statements=bad)
def lit_rows(o,cb):
    alb=[]; em=[]; rg=[]
    def f(x):
        if x.op=='*' and num(x.a[0]) and abs(x.a[0]-0.31831)<1e-4 and isE(x.a[1]) and x.a[1].op=='*' and isE(x.a[1].a[0]) and x.a[1].a[0].op=='*':
            lb=S.label(x.a[1].a[0].a[0],cb) if isE(x.a[1].a[0].a[0]) else None
            if lb and lb.startswith('MAT+'): alb.append(int(lb[4:]))
        if x.op=='*' and num(x.a[1]) and abs(x.a[1]-0.001)<1e-9 and isE(x.a[0]):
            lb=S.label(x.a[0],cb)
            if lb and lb.startswith('MAT+'): em.append(int(lb[4:]))
        if x.op=='max' and num(x.a[0]) and abs(x.a[0]-0.06)<1e-6: rg.append(x)
    for y in o: walk(y,f)
    alb=sorted(set(alb)); em=sorted(set(em))
    if len(alb)!=3 or len(em)!=3 or not rg: raise Unsupported('lit sum not as expected %s %s %d'%(alb,em,len(rg)))
    return alb,em,rg
def forward(h,cb,tn):
    O,bad,first=S.run(h,collapse=True); o=O[0]
    alb=[]; em=[]; rg=[]
    def f(x):
        if x.op=='*' and num(x.a[0]) and abs(x.a[0]-0.31831)<1e-4 and isE(x.a[1]) and x.a[1].op=='*' and isE(x.a[1].a[0]) and x.a[1].a[0].op=='*':
            lb=S.label(x.a[1].a[0].a[0],cb) if isE(x.a[1].a[0].a[0]) else None
            if lb and lb.startswith('MAT+'): alb.append(int(lb[4:]))
        if x.op=='*' and num(x.a[1]) and abs(x.a[1]-0.001)<1e-9 and isE(x.a[0]):
            lb=S.label(x.a[0],cb)
            if lb and lb.startswith('MAT+'): em.append(int(lb[4:]))
        if x.op=='max' and num(x.a[0]) and abs(x.a[0]-0.06)<1e-6: rg.append(x)
    for y in o: walk(y,f)
    alb=sorted(set(alb)); em=sorted(set(em))
    if len(alb)!=3 or len(em)!=3 or not rg: raise Unsupported('lit sum not as expected %s %s %d'%(alb,em,len(rg)))
    nrm=tangent_normal([y for y in o if isE(y)],None)
    roots=[rg[0],o[3]]+(list(nrm) if nrm else [])
    c=Ctx(cb,tn).plan([y for y in roots if isE(y)])
    M=lambda n: (c.rows.add(n//16),'R%d.%s'%(n//16,'xyzw'[(n%16)//4]))[1]
    Rg=c.e(rg[0]); Op=c.e(o[3]); N=(c.e(nrm[0]),c.e(nrm[1])) if nrm else None
    body=c.lines+['Rough = %s;'%Rg,'Nrm = float3(%s, %s, sqrt(max(0.0, 1.0 - %s*%s - %s*%s)));'%(N[0],N[1],N[0],N[0],N[1],N[1]) if N else 'Nrm = float3(0.0, 0.0, 1.0);',
        'Ems = float3(%s, %s, %s) * Nit / max(Eye, 1e-10);'%tuple(M(n) for n in em),'Opac = saturate(%s);'%Op,'return float3(%s, %s, %s);'%tuple(M(n) for n in alb)]
    return dict(body=body,rows=sorted(c.rows),slots=sorted(c.slots),uv=c.nuv,vc=len(c.col),time=c.time,emissive=True,blend='translucent',bad_statements=bad)
def water_params(q,const):
    sys.path.insert(0,R+'export_water'); src=open(R+'export_water/make_water.py',encoding='utf8').read()
    g={}; exec(src[src.index('def refr'):src.index('K={')],g)
    P={}
    for k,o in g['CHAP'].items():
        o,m=o if isinstance(o,tuple) else (o,1); v=const[o//4:o//4+m]; P[k]=v if m>1 else v[0]
    return P
def homes(lv):
    st=json.load(open(R+'export_%s/stats.json'%lv)); w=lv[:3]
    prev=[k for k in sorted(NM) if k[:3]==w and k<lv]; MB={}
    for p in prev:
        try: s2=json.load(open(R+'export_%s/stats.json'%p))
        except OSError: continue
        dn=R+'out/lv_%s_mesh_done.json'%p; rd=set(json.load(open(dn))) if os.path.exists(dn) else set(); dk=R+'NexusUE/Content/'+NM[p]+'/'
        for k,v in s2.items():
            if k in MB or v.get('bol') or k not in st or st[k]!=v: continue
            if k in rd or os.path.exists(dk+'SM/%s/SM_READY'%k): MB[k]=NM[p]
    return MB
def gl(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); m=struct.unpack_from('<I',b,20+n)[0]; return j,bytearray(b[28+n:28+n+m])
def streams(path):
    b=open(path,'rb').read(); i=b.find(b'0SOP'); base=i-8; n=struct.unpack_from('<H',b,base)[0]; st={}
    for k in range(n):
        o=i+24*k; tag=b[o:o+4][::-1].decode(); fmt,_=struct.unpack_from('<HH',b,o+4); off,size=struct.unpack_from('<QQ',b,o+8); st[tag]=(fmt,base+off,size)
    return st,b
_idx=None
def cmsh_for(name,P):
    global _idx
    import cmsh
    if _idx is None:
        _idx={}
        for f in glob.glob(D+'models/**/*.cmsh',recursive=True): _idx.setdefault(re.sub(r'_[0-9a-f]{8}$','',os.path.basename(f)[:-5].lower()),[]).append(f)
    base=re.sub(r'_[0-9a-f]{8}$','',name).lower()
    for n,F in _idx.items():
        if n==base or n.startswith(base+'_instalod') or n.startswith(base+'_lod'):
            for c in F:
                try: m=cmsh.read(c)
                except Exception: continue
                if m['pos'].shape==P.shape and np.array_equal(m['pos'].astype('<f4'),P): return c,m
    return None,None
def add_attr(j,bn,data,ctype,typ,norm=False):
    d=data.tobytes(); d+=b'\0'*(-len(d)%4); o=len(bn); bn+=d
    j['bufferViews'].append({'buffer':0,'byteOffset':o,'byteLength':len(d),'target':34962})
    a={'bufferView':len(j['bufferViews'])-1,'componentType':ctype,'count':len(data),'type':typ}
    if norm: a['normalized']=True
    if typ=='VEC2': a['min']=data.min(0).tolist(); a['max']=data.max(0).tolist()
    j['accessors'].append(a); return len(j['accessors'])-1
def model_glb(lv,k,uv1,colour):
    MJ=json.load(open(R+'export_lyr/meshes.json',encoding='utf8')) if os.path.exists(R+'export_lyr/meshes.json') else {}
    key=next((x for x in(k,k+'__'+lv) if MJ.get(x,{}).get('export')=='export_'+lv and os.path.exists(R+'export_lyr/mesh/'+x+'.glb')),None)
    src=R+'export_lyr/mesh/'+key+'.glb' if key else R+'export_%s/mesh/%s.glb'%(lv,k)
    j,bn=gl(src); pr=j['meshes'][0]['primitives']
    a=j['accessors'][pr[0]['attributes']['POSITION']]; v=j['bufferViews'][a['bufferView']]
    P=np.frombuffer(bytes(bn[v['byteOffset']+a.get('byteOffset',0):v['byteOffset']+v['byteLength']]),'<f4')[:a['count']*3].reshape(-1,3)
    c,m=cmsh_for(k,P); notes=[]
    if not c: return None,'no .cmsh with the same vertices'
    if uv1 and 'TEXCOORD_1' not in pr[0]['attributes']:
        a=j['accessors'][pr[0]['attributes']['TEXCOORD_0']]; v=j['bufferViews'][a['bufferView']]
        U=np.frombuffer(bytes(bn[v['byteOffset']+a.get('byteOffset',0):v['byteOffset']+v['byteLength']]),'<f4')[:a['count']*2].reshape(-1,2)
        if 'uv1' not in m: return None,'.cmsh has no TEX1'
        if np.array_equal(U,m['uv0']): u=m['uv1'].copy()
        elif np.allclose(U,np.stack([m['uv0'][:,0],1-m['uv0'][:,1]],1),atol=1e-6): return None,'TEXCOORD_0 is v-flipped against TEX0: the programs read original UVs, not handled'
        else: return None,'TEXCOORD_0 is not the .cmsh TEX0'
        ix=add_attr(j,bn,u.astype('<f4'),5126,'VEC2'); [p['attributes'].__setitem__('TEXCOORD_1',ix) for p in pr]; notes.append('uv1')
    if colour:
        st,b=streams(c)
        if colour not in st and 'COLOR_0' not in pr[0]['attributes']:
            ix=add_attr(j,bn,np.zeros((len(P),4),'u1'),5121,'VEC4',True); [p['attributes'].__setitem__('COLOR_0',ix) for p in pr]; notes.append('no %s in the .cmsh: COLOR_0 = 0'%colour)
        elif 'COLOR_0' in pr[0]['attributes']:
            notes.append('COLOR_0 already there (%s)'%('lyr COL1' if key else 'glb'))
            if colour!='COL1' and key: return None,'paint conflict: lyr COL1 vs '+colour
        else:
            f,off,size=st[colour]; nv=len(P)
            arr=np.frombuffer(b,'u1',nv*4,off).reshape(nv,4) if f==4 else np.round(np.clip(np.frombuffer(b,'<f2',nv*4,off).reshape(nv,4).astype(float),0,1)*255).astype('u1') if size==nv*8 else None
            if arr is None: return None,'%s format %d size %d'%(colour,f,size)
            ix=add_attr(j,bn,np.ascontiguousarray(arr),5121,'VEC4',True); [p['attributes'].__setitem__('COLOR_0',ix) for p in pr]; notes.append(colour)
    j['buffers'][0]['byteLength']=len(bn); js=json.dumps(j).encode(); js+=b' '*(-len(js)%4)
    os.makedirs(OUT+'mesh',exist_ok=True); dst=OUT+'mesh/%s__%s.glb'%(k,lv)
    open(dst,'wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bytes(bn))
    return dst,' '.join(notes)
def pngs():
    m={}
    for f in glob.glob(R+'export_*/tex/*.png'): m.setdefault(os.path.basename(f)[:-4],f.replace('\\','/'))
    return m
if __name__=='__main__':
    os.makedirs(OUT+'code',exist_ok=True); W=json.load(open(R+'export_water/water.json',encoding='utf8'))
    PNG=pngs(); RES={}; CODE={}; TEX={}; MESH=[]; gaps=[]; cache={}
    for lv in sorted(NM):
        MP=json.load(open(R+'export_%s/matparams.json'%lv)); sc=json.load(open(R+'export_%s/scene.json'%lv)); SL=json.load(open(R+'export_%s/slots.json'%lv))
        used=collections.Counter(i['m'] for i in sc['inst'] if 'x' not in i and not i.get('bol')); MB=homes(lv); part={}
        for q,mp in MP.items():
            if not((mp['mode']=='skip' and (PAT.search(q) or EXTRA.match(q)) and not q.startswith('dcl_')) or mp['mode']=='water'): continue
            models=sorted(k for k,s in SL.items() if q in s and used.get(k))
            if not models: continue
            d=sc['mats'][q]; cm=cmat(d['cmat']); r=dict(models={k:MB.get(k,NM[lv]) for k in models},
                pieces=sum(used[k] for k in models),cmat=cm['file'].replace('\\','/'),csdr=cm['csdr'],tex=cm['tex'],const=cm['const'])
            kind='lava' if 'lava' in q else 'web' if 'organic_web' in q else 'gem' if 'deco_gems' in q else 'sewer' if 'sewer' in q else 'ref' if q in REF else 'old' if q.endswith('_1') and EXTRA.match(q) else 'extra' if EXTRA.match(q) else 'water'
            r['kind']=kind
            try:
                if kind=='sewer':
                    r.update(master='M_lv_plain',col=cm['tex'][0],nml=cm['tex'][1],rgh=cm['tex'][2],rule='plain surface, colour picture %s'%cm['tex'][0])
                elif kind=='ref': r.update(master=REF[q],rule="the characters' own instance")
                elif kind=='old': r.update(master='M_lv_plain',col=cm['tex'][0],nml='neutral_nml',rgh='neutral_rgh',rule='own colour picture on a flat matt surface (ASSUMED)')
                elif q=='cmn_bol_falseinterior_room_b': r.update(kind='ref',master='BLACK',rule='black pane (ASSUMED)')
                elif kind=='water':
                    if q=='cmn_water_pond_91d40c93': r.update(master='MI_cmn_water_pond_91d40c93',rule='the same material as 1-1 (same file, same program 9d0f94ef): 1-1 instance reused',colour='COL0')
                    elif q=='bol_water_pond_chapel_eb19dd68':
                        r.update(master='M_water',water=water_params(q,cm['const']),colour='COL0',rule='chapel layout: its colour program reads the same 135 constant offsets as 1-1 bol_water_pond_chapel (7194a52a); numbers its own')
                    else: raise Unsupported('water program with its own layout (not one of 1-1\'s)')
                else:
                    if cm['csdr'] not in cache: cache[cm['csdr']]=programs(cm['csdr'])
                    pg=cache[cm['csdr']]; fwd=pg.get('count',0)<=4; h=pg.get(1 if fwd else 7)
                    if not h: raise Unsupported('program not in cache/hlsl')
                    if h not in CODE: CODE[h]=(web_a if h.startswith('ad7f3781') else forward if fwd else gbuffer)(h,cm['block'],cm['tex'])
                    c=CODE[h]; r.update(master='M_lv6_'+h[:8],program=h,rule=('forward lit program %s'%h) if fwd else ('G-buffer program %s'%h))
                    r['rows']={'R%d'%k:[cm['const'][4*k+i] if 4*k+i<len(cm['const']) else 0.0 for i in range(4)] for k in c['rows']}
                    r['pictures']={'T%d'%k:cm['tex'][k] for k in c['slots']}
                    for k in c['slots']:
                        n=cm['tex'][k]
                        if n not in PNG: raise Unsupported('picture %s not exported'%n)
                        TEX[n]=PNG[n]
                    if c['uv']>1 or c['vc']:
                        r['colour']='COL1' if c['vc'] else None; r['uv1']=c['uv']>1
            except Unsupported as e:
                gaps.append((lv,q,kind,r['pieces'],str(e))); continue
            part[q]=r
        RES[lv]=part
    d=json.load(open(R+'export_bol/scene.json'))['mats']['white_emissive']; cm=cmat(d['cmat']); h=programs(cm['csdr']).get(7); CODE[h]=gbuffer(h,cm['block'],cm['tex'])
    RES['m02_02']['white_emissive']=dict(models={},pieces=0,kind='extra',master='M_lv6_'+h[:8],program=h,rule='G-buffer program '+h,rows={'R%d'%k:cm['const'][4*k:4*k+4] for k in CODE[h]['rows']},pictures={})
    for lv,part in RES.items():
        want={}
        for q,r in part.items():
            if r.get('uv1') or r.get('colour'):
                for k in r['models']: w=want.setdefault(k,[False,None]); w[0]|=bool(r.get('uv1')); w[1]=w[1] or r.get('colour')
        for k,(u,c) in sorted(want.items()):
            f,note=model_glb(lv,k,u,c); home=next(r2['models'][k] for r2 in part.values() if k in r2['models'])
            MESH.append(dict(part=lv,model=k,key=home,glb=f.replace('\\','/') if f else None,note=note))
    for h,c in CODE.items():
        hdr=['// From the original pixel program %s (E:/DemonsSouls/cache/hlsl/%s.hlsl) by tools/lv_mats6.py + tools/sh_trace.py.'%(h,h),
             '// Rn = material record bytes 16n..16n+15 (the .cmat constant block), Tn = picture n of the .cmat (raw, linear), UV0/UV1/VC = vertex data, Time = game clock (frame byte 768).',
             '// Outputs: return = base colour (linear), Rough, Nrm (tangent space, as stored), Ems (Unreal emissive), Opac.']
        open(OUT+'code/%s.hlsl'%h,'w',newline='\n').write('\n'.join(hdr+c['body'])+'\n')
        c['code']='code/%s.hlsl'%h
    from PIL import Image
    os.makedirs(OUT+'tex',exist_ok=True)
    for n,cc in(('neutral_nml',(128,128,255,0)),('neutral_rgh',(128,255,0,0)),('neutral_col',(128,128,128,0))): Image.new('RGBA',(16,16),cc).save(OUT+'tex/%s.png'%n); TEX[n]=OUT+'tex/%s.png'%n
    J=dict(about=''.split('\n')[0],parts=RES,programs={h:{k:v for k,v in c.items() if k!='body'} for h,c in CODE.items()},meshes=MESH,gaps=gaps)
    json.dump(J,open(OUT+'mats6.json','w'),indent=1); json.dump(TEX,open(OUT+'tex.json','w'),indent=1)
    cnt=collections.Counter();
    for lv,p in RES.items():
        for q,r in p.items(): cnt[r['kind']]+=r['pieces']
    print('pieces fixed per kind',dict(cnt)); print('programs',{h[:8]:(c['blend'],'uv%d'%c['uv'],'vc%d'%c['vc']) for h,c in CODE.items()}); print('pictures',len(TEX)); print('models re-made',len(MESH),[(m['model'],m['note']) for m in MESH])
    print('gaps'); [print('  ',g) for g in gaps]
