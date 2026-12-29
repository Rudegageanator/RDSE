import os,sys,re,io,json,struct,glob,time,pickle,hashlib,collections,math
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
try: import ds_vfs as VF; H_=VF.HERE
except ImportError: VF=None
for _p in(H_,H_+'../tools'):
    if _p not in sys.path: sys.path.append(_p)
if H_+'gcn' not in sys.path: sys.path.append(H_+'gcn')
sys.setrecursionlimit(200000)
import ops as V
if __name__=='__main__': sys.modules.setdefault('ds_surf',sys.modules['__main__'])
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; OUT=R+'out/surf/'
VER=3
WORLDS='export export_bol export_tut export_void/tut/m08_02 export_b12 export_m02_02 export_m02_03 export_m03_00 export_m03_01 export_m03_02 export_m03_03 export_m04_00 export_m04_01 export_m04_02 export_m05_00 export_m05_01 export_m05_02 export_m06_00 export_m06_01 export_m06_02 export_nexusdeep'.split()
def steps(step):
    step('surflist','ds_surf','list','help')
    for k in range(8): step('surf%d'%k,'ds_surf','part %d 8'%k,'surflist')
    step('surf','ds_surf','join',' '.join('surf%d'%k for k in range(8)))
def res(p):
    return D+'materials/'+p[2:].replace('/****/','/_cmn/')
_C={}
def where(p):
    f=res(p)
    if not os.path.exists(f): a,b=res(p).split('/_cmn/') if '/_cmn/' in res(p) else (os.path.dirname(f),os.path.basename(f)); q=[a+'/'+x+'/'+b for x in (sorted(os.listdir(a)) if os.path.isdir(a) else []) if os.path.exists(a+'/'+x+'/'+b)]; f=(q+[f])[0]
    return f
def read(p):
    if p in _C: return _C[p]
    f=where(p)
    b=open(f,'rb').read(); n=b[0x20]; sh=b[0x21:0x21+n].decode(); tx=[]; j=0x21+n
    while True:
        i=b.find(b'.ctxr',j)
        if i<0: break
        tx.append(b[b.rfind(b'$/',j,i):i+5].decode()); j=i+5
    if tx: i=j
    else: i=b.find(b'.csdr')+5; i+=8+8*struct.unpack_from('<I',b,i)[0]
    z=min(struct.unpack_from('<I',b,i)[0],len(b)-i-4)
    _C[p]=dict(csdr=sh,tex=tx,num=[float('%.7g'%x) for x in struct.unpack_from('<%df'%(z//4),b,i+4)],two=struct.unpack_from('<I',b,0x14)[0]==2,film=p.startswith('$/cinematics/')); return _C[p]
def name(t): return re.sub(r'[^0-9A-Za-z_]','_',t.split('/')[-1].rsplit('.',1)[0])
def kind(t): return re.sub(r'_[0-9a-f]{8}$','',name(t)).split('_')[-1].lower()
def parts(csdr):
    import fx_vm as F
    for v in('_trinity',''):
        for x in('_ps5','_cmn'):
            f=D+'shaders/'+csdr[2:].replace('/****/','/%s/'%x)[:-5]+v+'.csdr'
            if os.path.exists(f): return F.parts(open(f,'rb').read())
    raise FileNotFoundError(csdr)
MEM={}; T_=None; STRICT=[]
BODY=(0.,0.)
class No(Exception): pass
def tools():
    global T_
    if T_: return T_
    f=R+'export_lyr/fade.json'
    if not os.path.exists(f): os.makedirs(os.path.dirname(f),exist_ok=True); open(f,'w').write('{"a": -0.3333333333333333, "b": 5.0}')
    import shaderconv as SC, fx_vm as F, sh_trace as S, lyr_gen as LG, lv_mats6 as M6, surf_gen as SG
    class Pairs(dict):
        pass
    if 'lyr_all' not in sys.modules: import types; m=types.ModuleType('lyr_all'); m.program=None; sys.modules['lyr_all']=m
    import cutrule as K
    def op(p,*a,**k):
        n=os.path.basename(p)[:-5]; return io.StringIO(MEM[n]) if n in MEM else open(p,*a,**k)
    class gl: glob=staticmethod(lambda p:[p.replace('*','')])
    for m in(S,LG,SG,M6): m.open=op
    _ex=os.path.exists
    S.glob=gl; S.H='mem/'
    tr=S.translate
    def translate(l):
        m=re.match(r'\s*if \(L == \((\d+)u? & 63\)\) (v\[\d+\]) = (.+);\s*$',l)
        return ['%s = LANE(%s, %s, %s)'%(m[2],m[2],m[1],m[3])] if m else tr(l)
    class Lane:
        def __init__(s,d): s.d=d
    CO={}
    def ex(s,env):
        c=CO.get(s)
        if c is None:
            try: c=CO[s]=compile(s,'<line>','exec')
            except SyntaxError as x: c=CO[s]=x
        if isinstance(c,SyntaxError): raise c
        exec(c,env)
    def evl(s,env):
        c=CO.get(('e',s))
        if c is None: c=CO['e',s]=compile(s.strip(),'<line>','eval')
        return eval(c,env)
    S.exec=ex; S.eval=evl
    S.LANE=lambda v,k,x: Lane({**(v.d if isinstance(v,Lane) else {}),k:x}); rl=S.read_lane
    S.read_lane=lambda v,k: v.d.get(k,0) if isinstance(v,Lane) else rl(v,k)
    un=M6.unsrgb; FACE=LG.FACE; T2={}
    def lines(l):
        k=(FACE[0],l); r=T2.get(k)
        if r is None: r=T2[k]=translate(l)
        return r
    S.translate=lines
    def unsrgb(v):
        r=un(v)
        if r is None and M6.isE(v) and v.op=='*' and S.num(v.a[0]) and v.a[0]==255:
            w=v.a[1]
            if M6.isE(w) and w.op=='exp2' and M6.isE(w.a[0]) and w.a[0].op=='*' and S.num(w.a[0].a[0]) and abs(w.a[0].a[0]-0.454545)<1e-4 and w.a[0].a[1].op=='log2' and M6.isE(w.a[0].a[1].a[0]) and w.a[0].a[1].a[0].op in('saturate','max'): return w.a[0].a[1].a[0]
        return r
    M6.unsrgb=unsrgb
    class LM(LG._LM):
        extra={}
        def clear_for(s,*a): LG_clear(s,*a); s.update(LM.extra)
    LG_clear=LG._LM.clear_for; LG._LM.clear_for=LM.clear_for; vn=LG.vnormal; miss=LG._LM.__missing__
    def more(s,k):
        if len(k)>3 and tuple(k[1:4]) in NAMED: return NAMED[tuple(k[1:4])]
        q=LG._key(k); need=s.RS.get(k[1]) or (); q=(q[0],q[1],2*k[3]) if q and k[0]=='col' and k[1:] in s.U16 else q
        c={lay.get(q) for lay in s.TA.values() if need and all(x in lay for x in need)} if q else set()
        if c and all(x and x[0]=='v160' for x in c): return '-9.0'
        if c=={('v128',3)} or ('v128',3) in c and q[1]=='word' and set(need)=={q}: return 'BSG'
        if c and not any(x and x[0] in LG.STREAM for x in c): STRICT.append(k); raise KeyError(k)
        return miss(s,k)
    LG._LM.__missing__=more
    def turned(O,cb):
        import random
        isE=M6.isE; C=[]
        def f(x):
            if x.op=='rsqrt':
                q=LG.flat(x.a[0],'+')
                if len(q)==3 and all(isE(y) and y.op=='*' and y.a[0] is y.a[1] for y in q): C.append((x.id,[y.a[0] for y in q]))
        LG.walk(O[1][0],f); fr=lambda y: isE(y) and not LG.has_tex(y) and not LG.has_mat(y,cb) and bool(LG.leaves_under(y)); why='world normal not found'
        def ev(x,v):
            k=LG.leaf(x)
            if k: return v[k]
            if S.num(x): return x
            a=[ev(y,v) for y in x.a]; return {'+':lambda:a[0]+a[1],'-':lambda:a[0]-a[1],'*':lambda:a[0]*a[1],'neg':lambda:-a[0]}[x.op]()
        for _,co in sorted(C,key=lambda p:-p[0]):
            G=[]; X=[]
            for c in co:
                one={}; cr=None
                for q in LG.flat(c,'+'):
                    fs=LG.flat(q,'*'); a=[y for y in fs if fr(y)]; b=tuple(sorted(y.id if isE(y) else -1 for y in fs if not fr(y)))
                    if len(a)==1 and LG.leaf(a[0]): one[b]=LG.leaf(a[0])
                    elif a: cr=[y for y in a if not LG.leaf(y)]
                G.append(one); X.append(cr)
            if any(len(g)!=2 or set(g)!=set(G[0]) for g in G) or any(not x or len(x)!=1 for x in X): why='bump sum of another form'; continue
            A,B=[[g[k] for g in G] for k in G[0]]; v={k:random.uniform(-1,1) for k in A+B}; got=set()
            try:
                for i in range(3):
                    j,k=(i+1)%3,(i+2)%3; w=ev(X[i][0],v); p=v[A[j]]*v[B[k]]-v[A[k]]*v[B[j]]; got.add(1 if abs(w-p)<1e-6 else -1 if abs(w+p)<1e-6 else 0)
            except KeyError: why='cross product of other values'; continue
            if got=={1}: return A
            if got=={-1}: return B
            why='cross product with other signs'
        raise LG.Unsupported('vertex normal: '+why)
    CB=[0]
    def vnormal(O):
        try: r=vn(O)
        except LG.Unsupported: r=turned(O,CB[0])
        LM.extra={k:'NW.'+'xyz'[i] for i,k in enumerate(r)}; return r
    LG.vnormal=vnormal
    G2=SG.Gen2
    class Gen3(G2):
        def e(s,x):
            if M6.isE(x) and x.id not in s.names and x.op.startswith('tex') and x.a and M6.isE(x.a[0]) and x.a[0].op=='T' and M6.isE(x.a[0].a[0]):
                lb=S.label(x.a[0].a[0],s.cb)
                if lb in('FRM+2912','FRM+2880','FRM+2944'):
                    nm='s%d'%x.id; s.lines.append('float4 %s = %s;'%(nm,'WAVE' if lb!='FRM+2944' else 'float4(0.5, 0.5, 1.0, 1.0)')); s.names[x.id]=nm; return nm
            if M6.isE(x) and x.op=='ld' and S.label(x,s.cb) in('FRM+1716','FRM+1720'): return '-1.0'
            if M6.isE(x) and x.op=='ld' and S.label(x,s.cb) in('FRM+1552','FRM+1556','FRM+1560','FRM+1584','FRM+1588','FRM+1592'): return '1.0' if S.label(x,s.cb) in('FRM+1552','FRM+1592') else '0.0'
            if M6.isE(x) and x.op=='ld' and S.label(x,s.cb) in('FRM+680','FRM+684'): return '%.9g'%(1/1920 if S.label(x,s.cb)=='FRM+680' else 1/1080)
            return super().e(x)
    ng=LG.normal_terms
    def terms(O,cb): CB[0]=cb; return ng(O,cb)
    LG.normal_terms=terms; pn=SG.plain_normal
    def plain(O,cb): CB[0]=cb; return pn(O,cb)
    SG.plain_normal=plain; SG.Gen2=Gen3; T_=dict(SC=SC,F=F,S=S,LG=LG,M6=M6,SG=SG,K=K,LM=LM); return T_
def oneform(t):
    o=[]; q=None
    for l in t.split('\n'):
        m=re.match(r'(\s*)uint4 r = (buf_in\(vs, bi, bo, \d+\)) \? fmt_load_v\(vs, a, (\d)u\) : uint4\(',l)
        if m: q=(m[1],m[2],int(m[3])); continue
        m=re.match(r'\s*(v\[\d+\]) = r\.([xyzw]);\s*$',l) if q else None
        if m: o.append('%s%s = %s ? fmt_load(vs, a, %d) : 0u;'%(q[0],m[1],q[1],'xyzw'.index(m[2])-(4-q[2]))); continue
        if q and l.strip(): q=None
        o.append(l)
    return '\n'.join(o)
def text(L,i,loops=False):
    t=tools(); SC=t['SC']; code,hdr=L[i]; h=hashlib.md5(code).hexdigest()[:16]+('n' if loops else '')
    if h not in MEM:
        regs=SC.header_regs(t['F'].live(hdr,0x4000000000)); st=SC.stage_of(regs) or 'cs'; r2=regs.get(0x213,0x84); g=lambda a,b: (regs.get(a,0)<<8)|((regs.get(b,0)&255)<<40)
        pgm=g(0x20C,0x20D) if st=='cs' else (g(0x0C8,0x0C9) if 0x0C8 in regs else g(0x088,0x089)) if st=='vs' else g(8,9)
        c=SC.Conv(struct.unpack('<%dI'%(len(code)//4),code[:len(code)//4*4]),pgm,0,st,regs); w=SC.detect_wave(c.insts); c.pre_sites={}; c.nd_mode=0; s=c.convert((1,1,1),r2,w)
        if c.unsupported: raise No('GPU code: '+str(dict(c.unsupported))[:80])
        if loops and 'switch (pc)' in s: import sc_structure; s=sc_structure.restructure_hlsl(s)
        MEM[h]=oneform(s)
    return h
def stages(L): t=tools(); return [t['SC'].stage_of(t['SC'].header_regs(h)) for _,h in L]
_P={}; NAMED={}
def by_trying(L,j,like):
    import ds_water as WA
    WA.tools(); vm,_=WA.vertex(text(L,j-1),{4*i:x for i,x in enumerate(like['num'])}); o={}
    for i,q in WA.links(L[j-1][1],L[j][1]).items():
        for k,m in vm.items():
            p=k.split('.')
            if p[0]!='a%s'%q or len(p)<3 or m is None or p[2] not in('lo','hi'): continue
            if m[0] in('nrm','tan','bit'): v={'nrm':'NW.','tan':'TW.','bit':'BW.'}[m[0]]+'xyz'[m[1]]
            elif m[0]=='str' and m[1] in(64,80) and m[2]<2: v={64:'UV0.',80:'UV1.'}[m[1]]+'xy'[m[2]]
            elif m[0]=='str' and m[1]==48: v='COL1.'+'xyzw'[m[2]]
            elif m[0]=='prel': v='VD.'+'xyz'[m[1]]
            elif m[0]=='const': v='%.6f'%m[1]
            else: continue
            o[('a%d'%i,p[1],p[2]+'16')]=v
    return o
def program(csdr,like):
    if csdr in _P: return _P[csdr]
    t=tools(); S,SG,K=t['S'],t['SG'],t['K']; r=_P[csdr]={}
    try:
        L=parts(csdr); cb=len(like['num'])*4
        if len(L)<8: raise No('%d programs: see-through or sky'%len(L))
        j=gbuffer(L,cb)
        if j is None: raise No('no surface buffer')
        t['LM'].extra={}; h={i:text(L,i) for i in(0,1,j-1,j)}
        S.run(h[j],collapse=True); E=list(S.OUT.get(5,()))[:3]; light=any(not S.num(y) or y!=0 for y in E)
        try: cut=bool(K.tests(h[1],cb))
        except Exception: cut=False
        try: g=SG.generate(h[j],cb,h[j-1],glow=light,cut=(h[1],h[0]) if cut else None)
        except t['LG'].Unsupported as x:
            if not str(x).startswith('vertex value'): raise
            n=by_trying(L,j,like); NAMED.update(n); r['named']=True
            try: g=SG.generate(h[j],cb,h[j-1],glow=light,cut=(h[1],h[0]) if cut else None)
            finally: NAMED.clear()
        b=re.sub(r'\bSMP\(T(\d+), float2\((\w+), 0\.5\)\)',r'GRD(T\1, \2)',g['body'])
        b=re.sub(r'\bSMP\(T\d+, float2\(-9\.0, -9\.0\)\)','float4(%s, %s, 0.0, 0.0)'%BODY,b); N,out=V.graph(b); r.update(N=N,out=out,cut=cut,light=light,body=b)
    except (No,V.Cannot,t['LG'].Unsupported,t['M6'].Unsupported) as x: r['why']=str(x)[:160]
    except (KeyError,ValueError,IndexError,TypeError,AttributeError,FileNotFoundError,struct.error) as x: r['why']=type(x).__name__+' '+str(x)[:140]
    return r
def word2(csdr,like):
    p=program(csdr,like); t=tools(); S,M6=t['S'],t['M6']; num=like['num']; cb=len(num)*4; r=dict(kind=0,thru=0.,back=1.)
    if 'w2' not in p:
        p['w2']=None
        try:
            L=parts(csdr); i=gbuffer(L,cb) if len(L)>=8 else None
            if i is not None: h=text(L,i); O,_,_=S.run(h,collapse=True); p['w2']=(O[2][0],'asuint(ff ?' in MEM[h])
        except (No,FileNotFoundError,KeyError,ValueError): pass
    if not p['w2']: return r
    r['back']=0. if p['w2'][1] else 1.; T=[]; KN={}
    F={'+':lambda a:a[0]+a[1],'-':lambda a:a[0]-a[1],'*':lambda a:a[0]*a[1],'/':lambda a:a[0]/a[1],'saturate':lambda a:min(1,max(0,a[0])),'clamp':lambda a:min(a[2],max(a[1],a[0])),'max':max,'min':min,'floor':lambda a:a[0]//1,'round':lambda a:round(a[0]),'neg':lambda a:-a[0],
       'exp2':lambda a:2.**a[0],'log2':lambda a:math.log2(a[0]) if a[0]>0 else -200.,'abs':lambda a:abs(a[0]),'rcp':lambda a:1/a[0],'sqrt':lambda a:a[0]**.5,'&':lambda a:int(a[0])&int(a[1]),'|':lambda a:int(a[0])|int(a[1]),'<<':lambda a:int(a[0])<<int(a[1])}
    def val(x):
        if S.num(x): return x
        if not M6.isE(x): return None
        if x.id not in KN: KN[x.id]=val_(x)
        return KN[x.id]
    def val_(x):
        l=S.label(x,cb)
        if l and l.startswith('MAT+'): n=int(l[4:])//4; return num[n] if n<len(num) else 0.
        f=F.get(x.op); a=[val(y) for y in x.a] if f else [None]
        try: return None if None in a else f(a)
        except (ZeroDivisionError,OverflowError,ValueError): return None
    def terms(x,sh=0):
        if S.num(x): T.append((sh,int(x))); return
        if x.op=='|': [terms(y,sh) for y in x.a]; return
        if x.op=='&' and S.num(x.a[1]): terms(x.a[0],sh); return
        if x.op=='&' and S.num(x.a[0]): terms(x.a[1],sh); return
        if x.op=='<<' and S.num(x.a[1]): terms(x.a[0],sh+int(x.a[1])); return
        v=val(x); T.append((sh,None if v is None else int(v)))
    terms(p['w2'][0]); w=0
    for sh,v in T:
        if v is not None: w|=v<<sh
    r['kind']=w>>2&3; r['word']=w; r['open']=sorted(sh for sh,v in T if v is None)
    if r['kind']==0: r['thru']=(.1545 if p.get('cut') else 0.) if 16 in r['open'] else round(((w>>16&15)/15)**2.2,4)
    return r
def gbuffer(L,cb):
    t=tools(); S,M6=t['S'],t['M6']; st=stages(L)
    for i in (7,11,9,13):
        if i<len(L) and st[i]=='ps':
            try: O,_,_=S.run(text(L,i),collapse=True)
            except No: continue
            if {0,1,2,3}<=set(O) and {0,1,2}<=set(M6.bytes_of(O[0][0],{})): return i
    return None
NONE=re.compile(r'^(shadow_caster|occluder)$')
_OWN=None
def owned():
    global _OWN
    if _OWN is None: _OWN=pickle.load(open(OUT+'own.pkl','rb')) if os.path.exists(OUT+'own.pkl') else {}
    return _OWN
_R={}; LISTS={}; _AHEAD=False
def recipe(p):
    global _AHEAD
    if not _AHEAD: _AHEAD=True; ahead()
    if p not in _R: _R[p]=make(p)
    return _R[p]
def ahead(whole=True):
    for f in([OUT+'all.pkl'] if whole and os.path.exists(OUT+'all.pkl') else sorted(glob.glob(OUT+'part_*.pkl'))):
        try: d=pickle.load(open(f,'rb'))
        except Exception: continue
        if d.get('ver')==VER: _R.update(d['recipes']); LISTS.update(d['lists'])
def make(p):
    c=read(p); o=dict(master='M_plain',pictures={},numbers={},colours={},cut=False,two_sided=c['two'],glow=False,paint=False,uv1=False,own4=False,cubes=[],known=True,why='')
    if NONE.match(name(p)): o['master']='M_lv6_none'; return o
    if '/projecteddecal/' in c['csdr']: return decal(p) or dict(o,master='M_lv6_none')
    q=program(c['csdr'],c); why=q.get('why')
    if not why:
        try: b=build(p,c,q)
        except V.Cannot as x: why=str(x)
        else:
            if b.get('bad') is not None and b['bad']>.02: why='the list gives other numbers (%.3g)'%b['bad']
    if why: return forward(p,c) or other(p,c,o,why)
    n='ops_'+hashlib.md5(repr(b['rows']).encode()).hexdigest()[:12]; LISTS[n]=(b['places'],b['cube'] is not None,[tuple(float(x) for x in r) for r in b['rows']])
    o.update(master=n,pictures={'T%d'%i:c['tex'][t] for i,t in enumerate(b['pics']) if t<len(c['tex'])},cut=q['cut'],glow=bool(b['flags']&4),paint='COL1RAW' in b['reads'],uv1='UV1' in b['reads'],own4='INST' in b['reads'],diff=b['diff'],steps=b['ops'],places=b['places'])
    if b['cube'] is not None and b['cube']<len(c['tex']): o['pictures']['C0']=c['tex'][b['cube']]; o['cubes']=['C0']
    thru(o,c); return o
def forward(p,c):
    import ds_water as WA
    g=c['csdr'].split('/')[4] if c['csdr'].count('/')>4 else ''; h=WA.head(p)
    if not(g=='water' or g=='skybox' and (h['cut'] or h['mix'] and 'background' not in name(p)) or g=='pbr' and h['mix'] in(1,7)): return None
    try: return WA.recipe(p)
    except V.Cannot: return None
def thru(o,c):
    w=word2(c['csdr'],c)
    if w['kind']==0 and w['thru']>0:
        o['numbers']['Thru']=w['thru']
        if w['back']: o['numbers']['ThruBack']=1.
def build(p,c,q):
    N,out=q['N'],list(q['out']); k=owned().get(p,{}); usual=max(k.items(),key=lambda x:x[1])[0] if k else (1.,)*4; inst=usual if len(k)<=1 else None
    tx=c['tex']; one={i:tx.index(t) for i,t in enumerate(tx) if tx.index(t)!=i}
    if one: N=[(n[0],one.get(n[1],n[1]))+tuple(n[2:]) if n[0] in('S','S0','CU') else n for n in N]
    if q['light'] and not k and gone(N,out,c): N=N+[('c',0.)]; out[9]=out[10]=out[11]=len(N)-1
    return V.build(N,out,c['num'],inst,default=usual)
def gone(N,out,c):
    ids=V.order(N,out[9:12])
    if not any(N[i][0]=='S0' for i in ids) or not any(N[i][0]=='IN' and V.IN[N[i][1]]=='INST' and N[i][2]==3 for i in ids): return False
    g,o=V.fold(N,out,c['num'],(1.,1.,1.,0.)); return all((g.k(i) or 0.)==0 and g.k(i) is not None or g.R[i][1]<=0 for i in o[9:12])
def roles(p):
    c=read(p); q=program(c['csdr'],c)
    if 'why' in q or q.get('named'): return None
    g,o=V.fold(q['N'],q['out'],c['num'],(1.,)*4); rep=V.same(g,o)
    if rep: g,o,_=V.rebuild(g,o,rep)
    o,_=V.final(g,o); rep=V.bumps(g,o)
    if rep: g,o,_=V.rebuild(g,o,rep)
    def pics(ids,kinds,lanes=None):
        n=collections.defaultdict(set); [n[g.N[i][1]].add(g.N[i][-1]) for i in V.order(g.N,ids) if g.N[i][0] in kinds]; return n
    r={}; k=pics(o[:3],('S',)); k={a:b for a,b in k.items() if {0,1,2}<=b}
    if k: c_=[a for a in k if a<len(c['tex']) and kind(c['tex'][a])=='col']; r['Col']=min(c_ or k)
    def rank(i):
        q=[g.N[j] for j in V.order(g.N,list(g.N[i][2:4]))]; ins=[(V.IN[n[1]],n[2]) for n in q if n[0]=='IN']
        return None if not any(a=='UV' for a,_ in ins) else int(any(a!='UV' for a,_ in ins) or any(n[0] in V.SRC and n[0]!='IN' for n in q))
    k=[(rank(i),g.N[i][1]) for i in V.order(g.N,o[6:9]) if g.N[i][0] in('BM','BN')]; k=[x for x in k if x[0] is not None and not(x[1]<len(c['tex']) and 'soulform' in c['tex'][x[1]])]
    if k: r['Nml']=min(k)[1]
    k=pics(o[3:4],('S',)); k={a:b for a,b in k.items() if a!=r.get('Col') or len(k)==1}
    if k: r['Rgh']=max(k,key=lambda a:(kind(c['tex'][a])=='rgh' if a<len(c['tex']) else 0,-a))
    if q['cut']:
        k=pics(o[12:13],('S',))
        if k: r['Alpha']=max(k,key=lambda a:(kind(c['tex'][a])=='alpha' if a<len(c['tex']) else 0,-a))
    m=g.k(o[5])
    if m is not None: r['Metal']=m
    else: r['Metal']=1.; r['MetalPic']=1.
    return r
GLOWOFF=0x53e06041; _LIVE={}
def named_at(p,h):
    b=open(where(p),'rb').read(); c=read(p); i=b.rfind(struct.pack('<I',h)); return struct.unpack_from('<H',b,i+4)[0] if i>=0 and i>len(b)-400 and struct.unpack_from('<H',b,i+4)[0]+4<=4*len(c['num']) else None
def living(p):
    if p in _LIVE: return _LIVE[p]
    _LIVE[p]=None; c=read(p); q=program(c['csdr'],c)
    if q.get('why') or not q.get('body'): return None
    off=named_at(p,GLOWOFF); w=word2(c['csdr'],c); tr=next((i for i,x in enumerate(c['tex']) if '_trns' in x and '/enginesupport/' not in x and 'default' not in x),None); s=str(q['w2'][0]) if q.get('w2') else ''
    thin=tr is not None and w['kind']==0 and 16 in (w.get('open') or [])
    if off is None and not thin: return None
    b=q['body']
    if off is not None and 'M(%d)'%off not in b: off=None
    if off is None and not thin: return None
    if off is not None: b=b.replace('M(%d)'%off,'InstV.x')
    L=[]
    for l in b.split('\n'):
        m=re.match(r'BaseColor = float3\((.*), (.*), (.*)\);$',l) if thin else None
        if m:
            L+=['float4 zs = SMP(T%d, float2(UV0.x, UV0.y));'%tr,'float zt = saturate(zs.r);','float ze = ((3.14159265 * zt) + (1.0 - zt));','float zq = ((3.14159265 * zt) / ze);','float zf = ((NOISE < zq) ? (1.0) : (0.0));']+['float zc%d = %s;'%(i,x) for i,x in enumerate(m.groups())]+['float zg = (((0.3 * zc0) + (0.59 * zc1)) + (0.11 * zc2));']
            L+=['float zd%d = saturate(((zc%d + ((zf * 0.5) * (zc%d - zg))) * ze));'%(i,i,i) for i in range(3)]+['BaseColor = float3(zd0, zd1, zd2);']; continue
        m=re.match(r'Roughness = (.*);$',l) if thin else None
        if m: L.append('Roughness = saturate(max((%s), zf));'%m[1]); continue
        m=re.match(r'float3 nn = float3\((.*), (.*), (.*)\);$',l) if thin else None
        if m: L+=['float zn = (1.0 - (2.0 * zf));','float3 nn = float3((zn * %s), (zn * %s), (zn * %s));'%m.groups()]; continue
        L.append(l)
    N,out=V.graph('\n'.join(L)); tx=c['tex']; one={i:tx.index(x) for i,x in enumerate(tx) if tx.index(x)!=i}
    if one: N=[(n[0],one.get(n[1],n[1]))+tuple(n[2:]) if n[0] in('S','S0','CU') else n for n in N]
    dark=c['num'][off//4] if off is not None else 1.
    try: b=V.build(N,out,c['num'],None,default=(float(dark),1.,1.,1.))
    except V.Cannot: return None
    if b.get('bad') is not None and b['bad']>.02: return None
    n='ops_'+hashlib.md5(repr(b['rows']).encode()).hexdigest()[:12]; LISTS[n]=(b['places'],b['cube'] is not None,[tuple(float(x) for x in r) for r in b['rows']])
    o=dict(master=n,pictures={'T%d'%i:tx[t] for i,t in enumerate(b['pics']) if t<len(tx)},numbers={},colours={},cut=q['cut'],two_sided=c['two'],glow=bool(b['flags']&4),paint='COL1RAW' in b['reads'],uv1='UV1' in b['reads'],own4='INST' in b['reads'],cubes=[],known=True,why='',diff=b['diff'],steps=b['ops'],places=b['places'],kind=w['kind'],thin=thin,off=off)
    _LIVE[p]=o; return o
STILL=re.compile(r'c(5000|5001|6050)_')
def alive(p):
    if '/characters/' not in p or STILL.match(name(p)) or not re.match(r'c\d{4}',name(p)): return None
    r=living(p)
    if r: return dict(r)
    if not any('_ems' in x and '/enginesupport/' not in x for x in read(p)['tex']) and '_eye' not in name(p): return None
    r=recipe(p); return dict(r,kind=word2(read(p)['csdr'],read(p))['kind']) if r['known'] and r['glow'] and r['master'][:4]=='ops_' else None
def body(p,lists=False):
    if lists: return recipe(p)
    al=alive(p)
    if al: return al
    c=read(p); n=name(p); w=word2(c['csdr'],c); r=roles(p); tx=c['tex']; k=[kind(t) for t in tx]; g=lambda *w: next((t for x in w for t,y in zip(tx,k) if y==x and '/enginesupport/' not in t and 'soulform' not in t),None)
    o=dict(master='M_char',pictures={},numbers=dict(Metal=0.),colours={},cut=False,two_sided=c['two'],glow=False,paint=False,uv1=False,own4=False,cubes=[],known=r is not None,why=program(c['csdr'],c).get('why',''),kind=w['kind'])
    if r is None: P=dict(Col=g('col'),Nml=g('nml'),Rgh=g('rgh'),Alpha=g('alpha') if 'rgb' not in k else None)
    else: P={x:tx[r[x]] for x in('Col','Nml','Rgh','Alpha') if x in r and r[x]<len(tx)}; o['numbers']['Metal']=r['Metal'] if w['kind']==0 else 0.; P.setdefault('Rgh',g('rgh')); P.setdefault('Col',g('col'))
    if r is not None and P.get('Rgh') and kind(P['Rgh'])!='rgh' and g('rgh') and '/cc_textures/' not in p: P['Rgh']=g('rgh')
    if r is not None and 'Nml' not in P and g('nml') and name(g('nml')).startswith(n): P['Nml']=g('nml')
    P={x:t for x,t in P.items() if t}; o['pictures']=P; o['cut']='Alpha' in P; o['master']='M_char_cut' if o['cut'] else 'M_char'
    if w['kind']==2:
        s=g('rgb','col') or P.get('Col'); a=g('alpha') or P.get('Alpha'); o.update(master='M_hair',cut=True,numbers={},pictures={x:t for x,t in dict(Var=s,Col=s,Alpha=a,Nml=g('nml')).items() if t}); q=next((c['num'][i:i+4] for i in(20,24,28) if len(c['num'])>=i+4 and abs(c['num'][i+3]-1)<1e-6 and all(0<=x<=1 for x in c['num'][i:i+3])),None)
        if q: o['colours']['HairCol']=q
        import ds_ownpics as OP; h=OP.hair(s,a) if s and a and kind(s)=='rgb' else None
        if h: o['pictures'].update(Var=h[0],Alpha=h[1]); o['numbers']['Strand']=h[2]; o['pictures'].pop('Col',None)
        if 'HairCol' in o['colours'] and h: o['colours']['HairCol']=OP.sheen(o['colours']['HairCol'])
        o['pictures'].setdefault('Var',a)
    elif re.match(r'c500[01]_slimescroll',n):
        import ds_ownpics as OP; h=OP.slime(p)
        if h: P.update(h)
    elif '/cc_textures/' in p and n.endswith('_head'): o.update(master='M_face',numbers=dict(BrowOn=0.,ScalpOn=0.),pictures=face(n=='cc_f_head'))
    elif n=='cc_eyes':
        u=c['num']; o.update(master='M_eye',numbers=dict(IrisSize=.5/u[20]) if len(u)>31 and u[20]>1 else {},colours={k:[*u[i:i+3],1.] for k,i in(('ColA',24),('ColB',28))} if len(u)>31 else {},pictures={x:t for x,t in dict(White=g('col'),Iris=g('rgb')).items() if t})
    elif '/cc_textures/' in p and w['kind']==1: o['master']='M_skin'
    elif '/heads/npcs/' in p and w['kind']==1: o.update(master='M_head',numbers=dict(BrowOn=0.,ScalpOn=0.))
    elif '/heads/common/' in p and (w['kind']==1 or n.startswith('teeth')): o['master']='M_skin'
    elif n.startswith('wp_') and (r is None or any(name(q).startswith(n+'_gradientmap') for q in tx)) and recipe(p)['known']: return dict(recipe(p),kind=w['kind'])
    elif n.startswith('wp_') and not o['cut']:
        o['master']='M_char_wpglow'
        q=dict(GlowEms=g('ems'),GlowMsk=next((t for t,y in zip(tx,k) if y=='msk' and name(t)[:5]!='white' and not name(t).startswith('charring')),None),GlowChr=next((t for t in tx if name(t).startswith('charring')),None)); P.update({x:t for x,t in q.items() if t}); u=c['num']
        j=72 if len(u)>79 and u[72] else 76
        o['numbers'].update(dict(GlowK=u[j],GlowSx=u[j+2],GlowSy=u[j+3]) if q['GlowEms'] and q['GlowChr'] and len(u)>j+3 else dict(GlowK=0.))
    return o
def face(woman):
    H='$/parts/cc_textures/heads/****/'; k='head_02' if woman else 'head_01'; at=lambda q: D+'textures/'+q[2:].replace('/****/','/_ps5/'); d=os.path.dirname(at(H+'x.ctxr')); E=lambda q: q if os.path.exists(at(q)) else None
    r=H+k+('_rgh_00060b02' if woman else '_rgh_0e9bc74e')+'.ctxr'; r=E(r) or next((H+x for x in sorted(os.listdir(d)) if re.match(k+r'_rgh(_[0-9a-f]{8})?\.ctxr$',x)),None) if os.path.isdir(d) else r
    o=dict(Col=H+k+'_col.ctxr',Nml=H+k+'_nml.ctxr',Rgh=r,AgeN=H+'head_01_age_nml.ctxr',Stubble=H.replace('****','beard/****')+'beard_stubble_msk.ctxr',Brow=H.replace('****','eyebrows/****')+'eyebrows_02_msk.ctxr',BrowN=H.replace('****','eyebrows/****')+'eyebrows_02_nml.ctxr')
    for q in('a','b'):
        f=R+'export_bol/face/tex/face_parts_%s.dst'%q
        if os.path.exists(f): o['Parts'+q.upper()]=f
        else: print('LEFT OUT the picture of the parts of the face:',f,'is not there (step creator)')
    return {x:t for x,t in o.items() if t}
def other(p,c,o,why):
    tx=c['tex']; k=[kind(t) for t in tx]; g=lambda *w: next((t for x in w for t,y in zip(tx,k) if y==x and '/enginesupport/' not in t),None); sh=c['csdr'].split('/')[4] if c['csdr'].count('/')>4 else ''; o.update(known=False,why=why); a=g('alpha')
    def put(**x): o['pictures']={n:t for n,t in x.items() if t}
    if sh=='skybox': o['master']='M_tutsky'; put(Sky=tx[0] if tx else None); return o
    if sh=='simple' or not tx and sh=='pbr' and '4 programs' in why: o['master']='M_lv6_none'; return o
    if sh=='water':
        flat=g('col')
        if flat: o['master']='M_tutwater'; put(Col=flat,Nml=g('nml'),Rgh=g('rgh')); o['colours']['Tint']=[.004,.01,.009,1.]
        else: o['master']='M_lv_water'
        return o
    if '4 programs' in why:
        o['cut']=bool(a); o['master']='M_cut' if a else 'M_plain'; put(Col=g('col','ems') or (tx[0] if tx else None),Nml=g('nml'),Rgh=g('rgh'),Alpha=a); return o
    if not tx: return o
    o['cut']=bool(a) and 'rgb' not in k; o['master']='M_cut' if o['cut'] else 'M_plain'; put(Col=g('col','rgb'),Nml=g('nml'),Rgh=g('rgh'),Alpha=a if o['cut'] else None); return o
_D=None
def decal(p):
    global _D
    if _D is None: _D=json.load(open(R+'clean/rules/decal_rules.json'))
    c=read(p); e=_D.get(c['csdr']); tx=c['tex']; o=dict(master='M_dcl_col_r',pictures={},numbers={},colours={},cut=False,two_sided=False,glow=False,paint=False,uv1=False,own4=False,cubes=[],known=bool(e),why='' if e else 'decal program not in the table')
    if e and e.get('skip'): return None
    if not e:
        k=[kind(t) for t in tx]; e=dict(kind='col' if 'col' in k else 'none',nml=int('nml' in k),colour=1,rough=1,TA=k.index('col') if 'col' in k else -1,TB=k.index('nml') if 'nml' in k else -1,Metre=0,AlphaTiled=0,Add=0,at={},**{'is':{'Til.0':1.,'Til.1':1.,'Rough':.8}})
    o['master']='M_dcl_%s%s%s%s'%(e['kind'],'_n' if e['nml'] else '','' if e['colour'] else '_x','_r' if e['rough'] else '')+('_keepn' if e.get('keepn') else '')
    o['pictures']={k:tx[e[k]] for k in('TA','TB') if 0<=e[k]<len(tx)}
    F=dict(e['is'],**{f:c['num'][i] if i<len(c['num']) else 0. for f,i in e['at'].items()}); o['numbers']=dict(Metre=float(e['Metre']),AlphaTiled=float(e['AlphaTiled']),Rough=F.pop('Rough',.5),Add=float(e['Add']))
    for f,x in F.items(): k,i=f.split('.'); o['colours'].setdefault(k,[0.,0.,0.,1. if k=='Tint' else 0.])[int(i)]=x
    return o
MARK=dict(cut=1,two_sided=2,glow=4,paint=8,uv1=16,own4=32)
_w=lambda t: struct.pack('<H',len(t.encode()))+t.encode()
def slider(p):
    import numpy as np
    c=read(p); q=program(c['csdr'],c)
    if 'why' in q or not q.get('light'): return None
    N,out,u=q['N'],list(q['out']),c['num']; g=out[9:12]; E=V.sample(5,400); I=dict(E['I']); k=np.array(I['COL1RAW']); k[3]=1.; I['COL1RAW']=k; E=dict(E,I=I); lit=lambda n: max(float(np.nanmax(x)) for x in [V.ev(N,g,E,n)[i] for i in g])
    if lit(u)>0: return None
    for j in sorted({N[i][1]//4 for i in V.order(N,g) if N[i][0]=='m'}):
        if j<len(u) and u[j]==0 and lit([*u[:j],1.,*u[j+1:]])>0: return j
    return None
def burnt(p):
    j=slider(p)
    if j is None: return recipe(p)
    c=read(p); c['num'][j]=1.
    try: return make(p)
    finally: c['num'][j]=0.
def ember(p):
    c=read(p); t=[name(x) for x in c['tex']]; q=program(c['csdr'],c)
    if 'why' in q: return None
    N,out=q['N'],list(q['out']); ids=set(V.order(N,out[9:12])); u=c['num']
    for i in ids:
        n=N[i]
        if n[0] not in('S','S0') or n[1]>=len(t) or not t[n[1]].startswith('charring'): continue
        d=[next((N[y][1]//4 for x in(N[w][1:3] if N[w][0]=='add' else ()) if N[x][0]=='mul' for y in N[x][1:3] if N[y][0]=='m'),None) for w in n[2:4]]
        if None in d or max(d)>=len(u) or d[0]<2: continue
        for j in ids:
            if N[j][0]!='mul' or i not in N[j][1:3]: continue
            o=N[j][1] if N[j][2]==i else N[j][2]; e=[k for k in V.order(N,[o]) if N[k][0]=='S' and N[k][1]<len(t)]; e=sorted({N[k][1] for k in e})
            if len(e)!=1 or 'ems' not in t[e[0]] or u[d[0]-2]<=0: continue
            return dict(master='M_char_wpglow',pictures=dict(GlowEms=c['tex'][e[0]],GlowChr=c['tex'][n[1]]),numbers=dict(GlowK=u[d[0]-2],GlowSx=u[d[0]],GlowSy=u[d[1]]),colours={},cut=False,two_sided=False,glow=True,paint=False,uv1=False,own4=False,cubes=[],known=True,why='')
    return None
def wetting(p,c):
    b=program(c['csdr'],c).get('body','')
    if 'float4(%s, %s, 0.0, 0.0)'%BODY not in b: return None
    K=[]
    for m in re.finditer(r'float (\w+) = \(M\((\d+)\) \* (\w+)\);\s*float (\w+) = \(-(\w+)\);\s*float (\w+) = \((\w+) \+ (\w+)\);\s*float \w+ = \((\w+) \* (\w+)\);',b):
        if m[3]==m[5]: K.append(float(c['num'][int(m[2])//4]))
    return (K[0],K[-1]) if len(K)>1 and 0<K[0]<=1 and 0<K[-1]<=1 else None
def bloody(p):
    at=named_at(p,0x0d937ebd); c=read(p); u=c['num']
    if at is None or at<40 or tuple(round(x,4) for x in u[at//4-10:at//4-7])!=(.0395,.0015,.0015): return None
    w=body(p); w=w['master'] if w else ''
    if w not in('M_char','M_skin','M_head','M_face','M_char_cut'): return None
    m=next((x for x in c['tex'] if kind(x)=='msk' and not re.search('whitenoise|charring|_nml_msk|/enginesupport/',x)),None)
    if not m: return None
    import ds_ownpics as OP
    o=dict(master=w+'_wpglow',pictures={},numbers=dict(GlowK=0.) if w=='M_char' else {},colours={},cut=w=='M_char_cut',two_sided=False,glow=w=='M_char',paint=False,uv1=False,own4=False,cubes=[],known=True,why='')
    k=wetting(p,c); o['numbers'].update(dict(WetDark=k[0],WetShine=k[1]) if k else {})
    return dict(o,pictures=dict(o['pictures'],GlowMsk=OP.half(m)))
def block(p,picture,what=None):
    r=(what or recipe)(p); r=dict(r,colours=dict(r['colours'],SunDir=[*SUN,0.])) if r.get('sun') else r; used.add(r['master']); m=sum(v for k,v in MARK.items() if r[k])+64*bool(r['cubes']); P=[(k,picture(t)) for k,t in r['pictures'].items()]
    return _w(r['master'])+struct.pack('<BH',m,len(P))+b''.join(_w(k)+struct.pack('<i',i) for k,i in P)+struct.pack('<H',len(r['numbers']))+b''.join(_w(k)+struct.pack('<f',v) for k,v in r['numbers'].items())+struct.pack('<H',len(r['colours']))+b''.join(_w(k)+struct.pack('<4f',*v) for k,v in r['colours'].items())
used=set(); SUN=(0.,0.,1.)
def save(f,names=None):
    L=sorted((n,LISTS[n]) for n in (names if names is not None else LISTS) if n in LISTS)
    with open(f,'wb') as h:
        h.write(b'DSO2'+struct.pack('<I',len(L)))
        for n,(pl,cu,rows) in L: h.write(_w(n)+struct.pack('<BBH',pl,int(cu),len(rows))+b''.join(struct.pack('<4f',*r) for r in rows))
    return len(L)
def paint(f,nv,w=()):
    q={k for x in w if x['paint'] for k in(x.get('stream') or (48,)) if k in(32,48)}; col=b'0LOC' if q=={32} else b'1LOC'; b=open(f,'rb').read(); i=b.find(b'0SOP'); k0=i-8
    for k in range(struct.unpack_from('<H',b,k0)[0]):
        o=i+24*k
        if b[o:o+4]==col:
            off,size=struct.unpack_from('<QQ',b,o+8); a=b[k0+off:k0+off+size]
            if size==nv*8: import numpy as np; return np.rint(np.clip(np.nan_to_num(np.frombuffer(a,'<f2').astype('f4')),0,1)*255).astype('u1').tobytes()
            return a if size==nv*4 else None
    return bytes(nv*4) if any('_water' in x.get('machine','') for x in w if x['paint']) else None
def second(m,w):
    if not any(x['uv1'] for x in w): return None
    u=m.get('uv1'); return u if u is not None or not any('_water' in x.get('machine','') for x in w if x['uv1']) else m['uv0']*0
def extra(f,m,cmats):
    w=[recipe(c) for c in cmats if c]; n=len(m['pos']); a=paint(f,n,w) if any(x['paint'] for x in w) else None; u=second(m,w)
    return struct.pack('<B',(a is not None)+2*(u is not None))+(a or b'')+(u.astype('<f4').tobytes() if u is not None else b'')
def models():
    import inst_pieces as IP; from b12_scene import S,model
    M=collections.defaultdict(collections.Counter)
    for d,_,fs in os.walk(IP.W):
        if '/test' in d.replace('\\','/')+'/' and '/test/' in d.replace('\\','/')+'/': continue
        for f in fs:
            if not f.endswith('.cgpr'): continue
            try: P=IP.pieces(os.path.join(d,f))
            except Exception: continue
            for m,_,_,n,v in P:
                if m and n!='Simulated' and '_havok' not in m: M[m][tuple(round(x,6)+0. for x in v) if v else (1.,)*4]+=1
    C=collections.defaultdict(collections.Counter)
    from concurrent.futures import ThreadPoolExecutor
    def one(m):
        try: return set(model(S.res(m,'models'))[1].values())
        except Exception: return None
    with ThreadPoolExecutor(24) as X:
        for (m,k),L in zip(M.items(),X.map(one,M,chunksize=1)):
            for c in L or (): C[c].update(k)
    return {c:dict(k) for c,k in C.items()}
def wanted():
    L=set(owned())
    for w in WORLDS:
        f=R+w+'/scene.json'
        if os.path.exists(f): L|={m['cmat'] for m in json.load(open(f,encoding='utf8'))['mats'].values() if m.get('cmat')}
    return sorted(L)
def main(a):
    os.makedirs(OUT,exist_ok=True); t0=time.time()
    if a[0]=='list': C=models(); pickle.dump(C,open(OUT+'own.pkl','wb')); print('surfaces',len(C),'%.0f s'%(time.time()-t0))
    elif a[0]=='part':
        k,n=int(a[1]),int(a[2]); by=collections.defaultdict(list); lost=[]
        for c in wanted():
            try: by[read(c)['csdr']].append(c)
            except Exception as x: lost.append((c,repr(x)[:60]))
        for s in sorted(by,key=lambda s:hashlib.md5(s.encode()).hexdigest())[k::n]:
            t1=time.time()
            for c in by[s]: _R[c]=make(c)
            if time.time()-t1>8: print('slow',s,len(by[s]),'%.0f s'%(time.time()-t1),flush=True)
            MEM.clear(); _P.clear()
        pickle.dump(dict(ver=VER,recipes=_R,lists=LISTS),open(OUT+'part_%d.pkl'%k,'wb')); print('part',k,'surfaces',len(_R),'lists',len(LISTS),'not read',len(lost),lost[:2],'%.0f s'%(time.time()-t0))
    elif a[0]=='join':
        ahead(False); pickle.dump(dict(ver=VER,recipes=_R,lists=LISTS),open(OUT+'all.pkl','wb')); f=R+'NexusUE/Content/Ds/Data/surf.ops'; os.makedirs(os.path.dirname(f),exist_ok=True); n=save(f); why=collections.Counter(r['why'][:60] for r in _R.values() if r['why'])
        print('surfaces',len(_R),'as lists',sum(r['master'].startswith('ops_') for r in _R.values()),'lists',n,'KB',os.path.getsize(f)//1024,'others',why.most_common(8),'%.0f s'%(time.time()-t0))
if __name__=='__main__': main(sys.argv[1:])
