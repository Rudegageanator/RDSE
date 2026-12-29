import sys,re,hashlib; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); sys.setrecursionlimit(200000)
import sh_trace as S, lyr_gen as G, lv_mats6 as M6
isE=G.isE; num=G.num; Unsupported=G.Unsupported
AX='xyz'
def pos_leaves(vs):
    S.run(vs); r={}
    for k,v in dict(S.VOUT).items():
        if not k.startswith('o_a'): continue
        for c,comp in zip('xyzw',v):
            if isE(comp) and comp.op=='vfetch' and num(comp.a[-1]):
                a=comp.a[0]; b=a.a[0] if isE(a) and a.op=='ld' else None
                if isE(b) and b.op=='ld' and isE(b.a[0]) and b.a[0].op=='ud8' and b.a[1]==0 and a.a[1]==16: r.setdefault(c,set()).add(int(comp.a[-1]))
    return {c:next(iter(s)) for c,s in r.items() if len(s)==1}
def cube_args(x):
    for y in x.a[1:]:
        if isE(y) and y.op=='cube_id': return y.a
    return None
class Gen2(G.Gen):
    def __init__(s,*a,**k):
        super().__init__(*a,**k); s.room=s.piv=s.lp=s.noise=s.inmask=s.flat=False; s.axes=set(); s.cubes=set(); s.local={}
    def e(s,x):
        if isE(x) and x.id not in s.names and x.id not in s.frame:
            lb=S.label(x,s.cb)
            if s.inmask and(x.op=='exec' or x.op.startswith('.') and isE(x.a[0]) and x.a[0].op.startswith('texload')): s.noise=True; return 'NOISE'
            if lb=='FRM+2416': s.room=True; return 'GLOW'
            if lb in G.WPF: s.cam=True; return 'CAM.'+G.WPF[lb]
            n=G.inst_offset(x)
            if n is not None and n<48 and n%4==0:
                r,c=n//16,n%16//4
                if c==3: s.piv=True; return 'PIV.'+AX[r]
                s.axes.add(c); return 'MW%d.%s'%(c,AX[r])
            if x.op in('lo16','hi16') and num(x.a[0]) and x.a[0]==0: return '0.0'
            k=G.leaf(x)
            if k and k not in s.rel and k[0]=='uv' and k[3]=='f' and k[2] in s.local and k not in s.leafmap:
                s.lp=True; s.used_leaves.add(k); s.localused=True; return 'LP.'+AX[s.local[k[2]]]
            if x.op.startswith('tex') and len(x.a)>=4 and cube_args(x):
                lt=S.label(x.a[0],s.cb) if isE(x.a[0]) else None
                if not lt or not re.match(r'T\d+$',lt): raise Unsupported('cube picture not from the material record')
                sl=int(lt[1:]); d=[s.e(y) for y in cube_args(x)]; lod=s.e(x.a[4]) if x.op=='texl' and len(x.a)>4 else None
                if lod is None: raise Unsupported('cube picture without a level')
                s.cubes.add(sl); nm='s%d'%x.id; s.lines.append('float4 %s = CUBE(T%d, float3(%s, %s, %s), %s);'%(nm,sl,d[0],d[1],d[2],lod)); s.names[x.id]=nm; return nm
            if s.inmask and x.op in('tex','texb','texg','texl') and len(x.a)>=3 and isE(x.a[0]) and re.match(r'T\d+$',S.label(x.a[0],s.cb) or ''):
                sl=int(S.label(x.a[0],s.cb)[1:]); u,v=s.flat_uv(x.a[1]),s.flat_uv(x.a[2]); s.slots.add(sl); nm='s%d'%x.id; s.lines.append('float4 %s = SMP(T%d, float2(%s, %s));'%(nm,sl,u,v)); s.names[x.id]=nm; return nm
        return super().e(x)
    def flat_uv(s,x):
        keep=(len(s.lines),dict(s.names),set(s.slots),set(s.consts),set(s.used_leaves))
        try: return s.e(x)
        except (Unsupported,KeyError):
            del s.lines[keep[0]:]; s.names.clear(); s.names.update(keep[1]); s.slots=keep[2]; s.consts=keep[3]; s.used_leaves=keep[4]
            if not(isE(x) and x.op in('+','*')): raise
            if x.op=='*': return '(%s * %s)'%(s.flat_uv(x.a[0]),s.flat_uv(x.a[1]))
            r=[]
            for y in x.a:
                try: r.append(s.flat_uv(y))
                except (Unsupported,KeyError): pass
            if not r: raise
            s.flat=True; return '(%s)'%' + '.join(r)
HDR=['// Read from the original programs %s by tools/surf_gen.py (over tools/lyr_gen.py + tools/sh_trace.py); words as in ../README.md, new ones in tools/surf_gen.py.']
def _head(g,two):
    b=[]
    if two: b.append('float TSS = Parameters.TwoSided''Sign;')
    if g.frame_used:
        b.append('float3 TW = Parameters.TangentToWorld[0].xzy; float3 BW = Parameters.TangentToWorld[1].xzy; float3 NW = Parameters.TangentToWorld[2].xzy;')
        if two: b.append('NW = NW * TSS;')
    if g.osc: b.append('float3 OSC = float3(length(OSXin), length(OSZin), length(OSYin));')
    if g.svp: b.append('float4 SVP = Parameters.SvPosition;')
    if g.cam: b.append('float3 CAM = CAMin.xzy / 100.0;')
    for c in sorted(g.axes): b.append('float3 MW%d = %s.xzy;'%(c,('OSXin','OSZin','OSYin')[c]))
    if g.piv: b.append('float3 PIV = PIVin.xzy / 100.0;')
    if g.lp: b.append('float3 LP = LPin.xzy / 100.0;')
    return b
def mask_of(h,cb,vs,cutof):
    import cutrule as K
    lm=G.vs_leafmap(vs); pl=pos_leaves(vs); want=K.tests(h,cb); C=list(S.CONDS)
    if not want: raise Unsupported('no cut-out test found')
    if isinstance(lm,G._LM): lm.clear_for(*G.ps_reads([c for c in C if isE(c)]))
    T=[]; ln=[]; g=None; err=None
    for c in {c.id:c for c in want}.values():
        h_=Gen2(cb,{},lm,False); h_.inmask=True; h_.local=pl; h_.rel=G.rel_leaves(want,cb)
        try:
            t='(%s %s %s)'%(h_.e(c.a[0]),c.op,h_.e(c.a[1]))
        except (Unsupported,KeyError) as x: err=x; continue
        T.append(t); ln+=[y for y in h_.lines if y not in ln]
        if g is None: g=h_
        else: _merge(g,h_); g.used_leaves|=h_.used_leaves; g.osc|=h_.osc; g.noise|=h_.noise
    if g is None: raise err if isinstance(err,Unsupported) else Unsupported('cut-out test: vertex value %s'%err)
    ln=['{']+_head(g,False)+(['float NOISE = InterleavedGradientNoise(Parameters.Sv''Position.xy, View.StateFrameIndexMod8);'] if g.noise else [])+ln+['Mask = (%s) ? 0.0 : 1.0;'%' || '.join(dict.fromkeys(T)),'}']
    return ln,g
def _merge(a,b):
    for k in('slots','consts','inst','cubes','axes'): getattr(a,k).update(getattr(b,k))
    for k in('time','svp','osc','piv','lp','room','cam','wp'): setattr(a,k,getattr(a,k) or getattr(b,k))
def plain_normal(O,cb):
    Nk=set(G.vnormal(O)); seen=set()
    def f(x):
        k=G.leaf(x)
        if k: seen.add(k)
    B1=M6.bytes_of(O[1][0],{})
    for j in(0,1,2):
        if B1.get(j) is not None and isE(B1[j]): G.walk(B1[j],f)
    if not seen or seen-Nk or any(isE(B1.get(j)) and (G.has_tex(B1[j]) or G.has_mat(B1[j],cb)) for j in(0,1,2)): raise Unsupported('world normal is not the vertex normal')
    return (0.0,0.0,1.0),{}
def generate(h,cb,vs,glow=False,cut=None,metal=G.metal_of,grad=None):
    mk=None
    if cut: mk,mg=mask_of(cut[0],cb,cut[1],None)
    two=('asuint(ff ?' in open(S.H+h+'.hlsl').read()) and G.face_rule(h)
    leafmap=G.vs_leafmap(vs) if vs else None; pl=pos_leaves(vs) if vs else {}
    O,bad,first=S.run(h,collapse=True)
    if bad: raise Unsupported('%d statements not understood'%bad)
    alb,ao,rg=G.gbuf(O)
    try: nrm,frame=G.normal_terms(O,cb)
    except Unsupported as x:
        try: nrm,frame=plain_normal(O,cb)
        except Unsupported: raise x
    if isinstance(leafmap,G._LM): leafmap.clear_for(*G.ps_reads([y for o in O.values() for y in o]))
    lit=[y for y in list(O[5])[:3]] if glow else []
    g=Gen2(cb,frame,leafmap,False); g.local=pl; g.rel=G.rel_leaves([y for o in O.values() for y in o],cb)
    A=[g.e(y) for y in alb]; asl=G.colour_pictures(alb,cb); Rg=g.e(rg) if rg is not None else None; Ao=g.e(ao) if ao is not None else None
    N=[g.e(y) for y in nrm]; mo=metal(O) if metal else None; Mt=g.e(mo) if mo is not None else None
    E=[g.e(y) for y in lit]
    if two: N=['(TSS * %s)'%N[0],N[1] if two=='B' else '(TSS * %s)'%N[1],N[2]]
    body=(mk or [])+_head(g,two)+list(g.lines)
    body+=['BaseColor = float3(%s, %s, %s);'%tuple(A),'Roughness = saturate(%s);'%(Rg or '0.5'),'AO = saturate(%s);'%(Ao or '1.0'),'Metallic = saturate(%s);'%(Mt or '0.0'),
           'float3 nn = float3(%s, %s, %s);'%tuple(N),'Normal = normalize(nn);']
    if E: body.append('Ems = max(float3(%s, %s, %s), 0.0) * 1000.0 * Nit / max(Eye, 1e-10);'%tuple(E))
    if g.room: body.insert(0,'float GLOW = Glow / max(Nit, 1e-20);')
    ren={}; cnt=[0,0]
    def rn(m):
        k=m.group(0)
        if k not in ren: i=0 if k[0]=='v' else 1; cnt[i]+=1; ren[k]='%s%d'%(k[0],cnt[i])
        return ren[k]
    txt=re.sub(r'\b[vs]\d+\b',rn,'\n'.join(body)); lm=g.leafmap; own=[k for k in g.used_leaves if k in lm]; cols={lm[k][5] for k in own if lm[k].startswith('COL1.')}; uv1=any(lm[k].startswith('UV1') for k in own)
    if cut:
        _merge(g,mg); ml=mg.leafmap; mo_=[k for k in mg.used_leaves if k in ml]; cols|={ml[k][5] for k in mo_ if ml[k].startswith('COL1.')}; uv1=uv1 or any(ml[k].startswith('UV1') for k in mo_)
    txt=inst_words(txt)
    for k in grad or (): txt=re.sub(r'\bSMP\(T%d, float2\((\w+), 0\.5\)\)'%k,r'GRD(T%d, \1)'%k,txt)
    return dict(two_sided=bool(two),albedo_slots=asl,body=txt,header=HDR[0]%('+'.join([h]+([cut[0]] if cut else []))),slots=sorted(g.slots|g.cubes),cubes=sorted(g.cubes),consts=sorted(g.consts),reads_col1=sorted(cols),reads_uv1=uv1,wp=g.wp,cam=g.cam,
                svp=g.svp,osc=g.osc,time=g.time,inst=sorted(g.inst),frame=g.frame_used,glow=bool(E),cut=bool(cut),leaves=sorted(g.used_leaves))
INST={112:'x',116:'y',120:'z',124:'w'}
def inst_words(t): return re.sub(r'\bINST(\d+)\b',lambda m: 'InstV.'+INST[int(m[1])] if int(m[1]) in INST else '0.0',t)
def code_name(body,plain,glow,cut): return 'code/%s%s.hlsl'%(('x' if glow and cut else 'e' if glow else 'c') if glow or cut else ('p' if plain else 'q'),hashlib.md5(body.encode()).hexdigest()[:10])
