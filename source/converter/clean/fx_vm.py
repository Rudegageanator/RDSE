import os,sys,ctypes,struct,types
import numpy as np
HERE=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
try: import ds_vfs as VF
except ImportError: VF=None
_ex=VF._exists if VF else os.path.exists; _HERE=(VF.HERE if VF else HERE)
CSDR='E:/DemonsSouls/data/shaders/particles/!cookedparticleshaders/version01/_ps5/'; KEEP='E:/DemonsSouls/source/nexus_ue/out/fxvm/'
u32p=ctypes.POINTER(ctypes.c_uint32); u64p=ctypes.POINTER(ctypes.c_uint64); L=None
def lib():
    global L
    if L: return L
    p=next((x for x in(os.path.dirname(sys.executable).replace('\\','/')+'/ds_fxvm.dll',_HERE+'ds_fxvm.dll',_HERE+'native/ds_fxvm.dll') if _ex(x)),None)
    if not p: raise FileNotFoundError('ds_fxvm.dll is missing')
    L=ctypes.CDLL(p); V=ctypes.c_void_p; I=ctypes.c_int
    for n,r,a in(('fx_compile',V,(ctypes.c_char_p,I,ctypes.c_char_p,I)),('fx_free',None,(V,)),('fx_size',I,(V,)),('fx_save',I,(V,V,I)),('fx_load',V,(ctypes.c_char_p,I)),('fx_volume',I,(I,I,I,I,I,V)),('fx_trace',None,(I,I,V,V)),('fx_log',I,(V,I)),('fx_run',I,(V,V,V,I,V,I,V,I,V,V,I,V)),('fx_recsize',I,()),('fx_track',I,(V,V,V,I,V,I,V,I,ctypes.c_double,ctypes.c_double,I,V,V,V)),('fx_cmps',I,(V,V,I)),('fx_many',None,(V,V,V,I,I,I,V,V,V,V,V,V,V))): f=getattr(L,n); f.restype=r; f.argtypes=a
    return L
def parts(d):
    n=struct.unpack_from('<I',d,4)[0]; R=[]
    for i in range(n):
        e=8+20*i; _,_,c,h,o=struct.unpack_from('<5I',d,e); a=e+16+o; H=d[a+c:a+c+h]
        if d[a+c:a+c+4]!=b'1234': raise ValueError('program %d of the file'%i)
        R.append((d[a:a+c],H))
    return R
def live(h,at):
    h=bytearray(h); base=at+((struct.unpack_from('<I',h,0x44)[0]+255)&~255); v=struct.unpack_from('<Q',h,0x20)[0]; n=struct.unpack_from('<I',h,0x4c)[0]
    if v and n:
        r=v+0x20
        for i in range(n-1):
            a=r+8*i
            if a<0 or a+16>len(h): break
            o,lo=struct.unpack_from('<II',h,a)
            if o not in(0x20C,0x008,0x088,0x0C8,0x148,0x108) or struct.unpack_from('<I',h,a+8)[0]!=o+1: continue
            hi=struct.unpack_from('<I',h,a+12)[0]; q=at+((lo<<8)|((hi&255)<<40)); struct.pack_into('<I',h,a+4,(q>>8)&0xffffffff); struct.pack_into('<I',h,a+12,(hi&~255)|((q>>40)&255)); break
    return bytes(h)
SC=None
def text(code,hdr):
    global SC
    if SC is None:
        for q in(_HERE+'gcn',):
            if q not in sys.path: sys.path.insert(0,q)
        import shaderconv as SC_; SC=SC_; import collections; g=SC.__dict__; g['LAST_TEX']=[]
    regs=SC.header_regs(live(hdr,0x4000000000)); r2=regs.get(0x213,0x84); nt=tuple(regs.get(r,1) if 0<regs.get(r,1)<=1024 else 1 for r in(0x207,0x208,0x209)); pgm=(regs.get(0x20C,0)<<8)|((regs.get(0x20D,0)&255)<<40)
    c=SC.Conv(struct.unpack('<%dI'%(len(code)//4),code[:len(code)//4*4]),pgm,((r2>>15)&0x1ff)*128,'cs',regs); w=SC.detect_wave(c.insts); c.pre_sites={}; c.nd_mode=0; s=c.convert(nt,r2,w)
    if c.unsupported: raise ValueError('not known: '+str(dict(c.unsupported))[:120])
    return s
PRG={}; FILES=None
def file_of(p8):
    global FILES
    if FILES is None: FILES={x[:8]:x for x in os.listdir(CSDR) if x.endswith('.csdr') and '_trinity' not in x}
    return FILES[p8]
def unspill(s):
    import re
    W=re.findall(r'if \(L == \((\d+)u & 63\)\) v\[(\d+)\] = ',s)
    if not W: return s
    n=int(re.search(r'uint s\[(\d+)\]',s)[1]); K={}; [K.setdefault((v,l),n+len(K)) for l,v in W]; f=lambda m,a,b:'s[%d]'%K[m[a],m[b]] if (m[a],m[b]) in K else m[0]
    s=re.sub(r'if \(L == \((\d+)u & 63\)\) v\[(\d+)\] = ',lambda m:'s[%d] = '%K[m[2],m[1]],s); s=re.sub(r'read_lane\(v\[(\d+)\], (\d+)u & 63\)',lambda m:f(m,1,2),s)
    return s.replace('uint s[%d]'%n,'uint s[%d]'%(n+len(K)),1)
def build(h,i,src=None):
    b,e=lib(),ctypes.create_string_buffer(300); s=unspill(src or text(*parts(open(CSDR+file_of(h),'rb').read())[i])).encode('latin1','replace'); q=b.fx_compile(s,len(s),e,300)
    if not q: raise ValueError('%s_%d: %s'%(h,i,e.value.decode('latin1')))
    return q
def pack(q):
    n=L.fx_save(q,None,0); o=ctypes.create_string_buffer(n); L.fx_save(q,o,n); return o.raw
def handle(p):
    q=PRG.get(p)
    if q is None:
        f=KEEP+p+'.bin'; lib()
        if os.path.exists(f):
            b=open(f,'rb').read(); q=L.fx_load(b,len(b))
        if not q:
            q=build(p[:8],int(p[9:])); os.makedirs(KEEP,exist_ok=True); t=f+'.%d'%os.getpid(); open(t,'wb').write(pack(q)); os.replace(t,f)
        PRG[p]=q
    return q
def make(h):
    try:
        P=parts(open(CSDR+file_of(h),'rb').read())
        for i in range(len(P)): handle('%s_%d'%(h,i))
        return h,None
    except Exception as x: return h,repr(x)[:200]
NAMES={1:'USR',2:'CB',3:'CTX',4:'FRM',5:'LIST',6:'INST',7:'IVAR',8:'PART',9:'OUT'}; CAP=8192
OA=np.zeros(CAP,np.uint64); OV=np.zeros(CAP,np.uint32); SEEN=np.zeros(1,np.uint64); OAp,OVp,SEp=OA.ctypes.data,OV.ctypes.data,SEEN.ctypes.data
def image(d):
    n=len(d); return np.fromiter(d.keys(),np.uint64,n),np.fromiter(d.values(),np.uint32,n),n
class Log:
    def __init__(s,m): s.m=m
    def __iter__(s): return iter([((NAMES.get(k) or '?%x'%(k<<8)),0) for k in range(64) if s.m>>k&1])
    def items(s): return [(k,0) for k in s]
BOUND=[None,None]; CUT=[False]
def pictures(f):
    q=(getattr(f,'flat',None),getattr(f,'solid',None))
    for k,(x,d) in enumerate(((q[0],2),(q[1],3))):
        if x is not BOUND[k]:
            BOUND[k]=x
            if x is None: L.fx_volume(d,0,0,0,0,None)
            else: y=np.ascontiguousarray(x,np.float32); L.fx_volume(d,y.shape[-2],y.shape[-3],y.shape[0] if d==3 else 1,int(getattr(f,'wrap',0)),y.ctypes.data)
FL={}; ARM=['']; LOG=[]; HEAR=set()
SYM={}
def trace(p):
    q=handle(p); n=L.fx_cmps(q,None,0); a=np.zeros(max(n,1),np.int32); L.fx_cmps(q,a.ctypes.data,n); return set(a[:n].tolist())
def run(p,m,s,v,tex=None):
    a,w,n=image(m.d); S=np.array(s[:16],np.uint32); V=np.array(v[:8],np.uint32); q=handle(p); pictures(tex); arm=p in HEAR or FL and p==ARM[0]
    if arm: k=np.array(list(FL) if p==ARM[0] else [],np.int32); w_=np.array([FL[x] for x in k.tolist()],np.int32); L.fx_trace(1,len(k),k.ctypes.data,w_.ctypes.data)
    k=L.fx_run(q,a.ctypes.data,w.ctypes.data,n,S.ctypes.data,16,V.ctypes.data,8,OAp,OVp,CAP,SEp)
    if arm:
        n=L.fx_log(None,0); z=np.zeros((max(n,1),5),np.uint32); L.fx_log(z.ctypes.data,n); LOG[:]=z[:n].tolist(); L.fx_trace(0,0,None,None)
    for x,y in zip(OA[:k].tolist(),OV[:k].tolist()): m.st[NAMES.get(x>>40) if not (x>>32)&255 and (x>>40) in NAMES else '?%x'%(x>>32),x&0xffffffff]=y; m.d[x]=y
    m.log=Log(int(SEEN[0]))
class Prg(dict):
    def __init__(s,p): s['run']=lambda S,V,LD,ST,TEX,env,AT=None: run(p,LD.__self__,S,V,TEX)
OPS='MOV MOVQ INSLO INSHI PACK HI ADDQ MULQ SHRQ SHLQ SUBQ ANDQ ORQ XORQ NOTQ EQQ NEQ GTQ SELQ SEL ADD SUB MUL DIVU MODU AND OR XOR NOT SHL SHR SAR NEGU EQ NE LTU LEU LTI LEI MINU MAXU MINI MAXI FADD FSUB FMUL FDIV FNEG FABS FMAD FEQ FNE FLT FLE'.split(); FLO=OPS.index('FEQ'); LESS={OPS.index(x) for x in('LTU','LEU','LTI','LEI','FLT','FLE')}
REC=np.dtype([('ms','<u8'),('mq','<u4'),('mm','<u4'),('st','<u4',64),('q','<u4',32),('m','<u4',12)]); BUF=np.zeros(2600,REC); BUFP=BUF.ctypes.data; NSTEP=[0,0]
class Raw:
    __slots__=('a','m')
    def __init__(s,a,m): s.a=a; s.m=m
    def get(s,o,d=None): return int(s.a[o>>2]) if o<128 and s.m>>(o>>2)&1 else d
    def __getitem__(s,o):
        x=s.get(o)
        if x is None: raise KeyError(o)
        return x
    def __contains__(s,o): return o<128 and bool(s.m>>(o>>2)&1)
    def items(s): return [(4*i,int(s.a[i])) for i in range(32) if s.m>>i&1]
    def __iter__(s): return iter([4*i for i in range(32) if s.m>>i&1])
    def __bool__(s): return s.m!=0
class State(dict): pass
def install():
    import fx2_run as FR, gl_run as GR, fx2_one as ON, fx2_all as AL, fx2_sim as SS
    if getattr(SS,'_vm',0): return SS
    lib(); SS._vm=1; pc={}
    C={}; pk=struct.Struct('<f').pack; uk=struct.Struct('<I').unpack
    def mf(s,seg,o,x):
        y=C.get(x) if x else None
        if y is None:
            y=uk(pk(x))[0]
            if len(C)<200000 and x==x: C[x]=y
        s.d[(seg<<40)+o]=y
    GR.Mem.f=mf
    def prog(p):
        q=GR.PRG.get(p)
        if q is None: handle(p); q=GR.PRG[p]=Prg(p)
        return q
    for m in(FR,GR,ON,AL,SS): m.prog=prog
    base={}
    def setup(e,age=0.5,life=2.0,seed=7,now=10.0,cbo=0x40,pre=None):
        k=(id(e),cbo,CUT[0]); d=base.get(k)
        if d is None or d[0] is not e:
            m=su0(e,now=now,cbo=cbo)
            if CUT[0]: z=(2<<40)+struct.unpack_from('<I',e['raw'],0)[0]; m.d={q:x for q,x in m.d.items() if not z<=q<(3<<40)}
            base[k]=d=(e,m.d)
            if len(base)>64: base.pop(next(iter(base)))
        m=GR.Mem(); m.d=dict(d[1]); m.u(4,0,int(now*1000))
        if pre: pre(m)
        return m
    su0=ON.setup
    for m in(ON,AL,SS): m.setup=setup
    fl=np.float32
    old=SS.track
    def track(e,now,T={},seed=1,idx=0,dt=1/60,maxs=20,every=1):
        if 'mats' in T or T.get('slow'): return old(e,now,T,seed,idx,dt,maxs,every)
        m,g=SS.spawn(e,now,T,seed,idx); P=None; K=None
        for k,x in g.items():
            if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and k=='?2300'): P=dict(x);K=k
        for k in('?2400','?2700'):
            if k in g and 28 in g[k] and 32 in g[k]: P=dict(g[k]);K=k
        if P is None: return None,[]
        out=[(0.0,dict(P),SS.quad({k:v for k,v in g.items() if k!=K}),SS.mtx(g))]; T=dict(T); T['dt']=dt
        n=0
        while n*dt<maxs: n+=1
        if not n: return P,out
        if n>len(BUF): return old(e,now,T,seed,idx,dt,maxs,every)
        if max(P)>=256: return old(e,now,T,seed,idx,dt,maxs,every)
        mesh=any(p.endswith('.cmsh') for p in e['paths'])
        def pre(m):
            SS.mats(T)(m); T.get('pre',lambda m:0)(m)
            if mesh: SS.meshbind(m)
        def im(t):
            m=SS.setup(e,now=t); m.now=int(round(t*1000)); AL.base(m,e); m.u(4,0,m.now); m.u(6,196,(getattr(AL.go,'start',5000))); pre(m); return m.d
        A=im(now+dt); B=im(now+n*dt) if 'pre' in T else A
        t4=4<<40
        if B is not A and any(B.get(k)!=v for k,v in A.items() if k!=t4) or len(B)!=len(A): return old(e,now,T,seed,idx,dt,maxs,every)
        a,w,c=image(A); S=np.zeros(64,np.uint32); mk=np.zeros(1,np.uint64); q=0
        for o,x in P.items(): S[o>>2]=x; q|=1<<(o>>2)
        mk[0]=q; r=np.zeros(16,np.uint32); r[1]=256; v=np.zeros(8,np.uint32)
        pictures(T.get('field'))
        f=L.fx_track(handle(e['prog']+'_2'),a.ctypes.data,w.ctypes.data,c,r.ctypes.data,16,v.ctypes.data,8,now,dt,n,S.ctypes.data,mk.ctypes.data,BUFP); NSTEP[0]+=f; NSTEP[1]+=1
        if T.get('raw'): return out[0],BUF[:f].copy()
        R=BUF[:f].copy(); st=R['st']; Q=R['q']; QF=Q.view(np.float32).astype(np.float64); M=R['m'].view(np.float32); ms=R['ms'].tolist(); mq=R['mq'].tolist(); mm=R['mm'].tolist(); keys={}
        for i in range(f):
            k=keys.get(ms[i])
            if k is None: k=keys[ms[i]]=[j for j in range(64) if ms[i]>>j&1]
            P=dict(zip([4*j for j in k],st[i,k].tolist())); u=None
            if mq[i]:
                z=np.where([mq[i]>>j&1 for j in range(32)],QF[i],0.0).tolist() if mq[i]!=0xffffffff and mq[i]!=0x7fffffff else QF[i].tolist()
                u=dict(p=z[0:3],rgb=z[4:7],op=z[7],w=(z[8]**2+z[9]**2+z[10]**2)**.5,h=(z[12]**2+z[13]**2+z[14]**2)**.5,ax=z[8:11],ay=z[12:15],add=z[15],lit=int(Q[i,27]) if mq[i]>>27&1 else None,frame=z[28],f116=z[29],f120=int(Q[i,30]) if mq[i]>>30&1 else None,f124=int(Q[i,31]) if mq[i]>>31&1 else None,uv=z[16:26],raw=Raw(Q[i],mq[i]),fi=0)
            out.append(((i+1)*dt,P,u,M[i].tolist() if mm[i]>>11&1 else None))
        return P,out
    SS.track=track
    try: import fx2_front as FT, fx2_force as FO
    except ImportError: FT=FO=None
    if FT:
        import fx2_place as PL
        FT.arm=lambda p: HEAR.add(p)
        def frun(e,age,y,seed=1):
            LOG.clear(); SS.MESHY=y; m,g=PL.spawn(e,20.,{'u':.5,'start':int(round(20000-1000*age)),'par':FT.par(e),'burst_index':-1},seed=seed,idx=7); SS.MESHY=0.0; f=lambda x:struct.unpack('<f',struct.pack('<I',x))[0]; C=trace(e['prog']+'_1')
            return {z[0]:(f(z[2]),f(z[3])) for z in LOG if z[0] in C and FLO<=z[1]<=FLO+3},PL.pstate(g) is not None
        FT.run=frun
        class Turn(dict):
            def __setitem__(s,k,v): dict.__setitem__(s,k,v); FL[k]=int(v)
            def clear(s): dict.clear(s); FL.clear()
        FO.FL=Turn()
        def find(e,vals={},age=.5):
            p=e['prog']+'_1'; ARM[0]=p; HEAR.add(p); C=trace(p); T={'u':.5,'start':int(20000-1000*age),'par':FO.par(e),'burst_index':-1}; FL.clear(); LOG.clear(); PL.spawn(e,20.,T,seed=1,idx=4); Z=[z for z in LOG if z[0] in C]; R=[]
            for k in dict.fromkeys(z[0] for z in reversed(Z)):
                x=[z for z in Z if z[0]==k][-1]; FL.clear(); FL[k]=1-(x[4]&1)
                try: m,g=PL.spawn(e,20.,T,seed=1,idx=4)
                except Exception: continue
                if PL.pstate(g) is not None and any(g.get('?2700',g.get('?2400',{})).values()): R.append((k,x[2],x[3],x[4]&1,'<' if x[1] in(FLO+2,FLO+3,FLO+2-0) or x[1] in LESS else '='))
            FL.clear(); return R
        FO.find=find
    for n in('fx2_stat','fx2_rates','fx2_place','fx2_export'):
        q=sys.modules.get(n)
        if q: q.track=track; q.prog=prog; q.setup=setup
    return SS
