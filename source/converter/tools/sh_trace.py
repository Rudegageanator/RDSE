import re,sys,glob,struct,math
H='E:/DemonsSouls/cache/hlsl/'
NODES={}; ORDER=[]
class E:
    __slots__=('op','a','id')
    def __new__(cls,op,*a):
        k=(op,)+tuple(x.id if isinstance(x,E) else ('c',x) for x in a)
        if k in NODES: return NODES[k]
        o=object.__new__(cls); o.op=op; o.a=a; o.id=len(ORDER); NODES[k]=o; ORDER.append(o); return o
    def __bool__(self): return True
    def __getattr__(self,n):
        if n in('x','y','z','w'): return E('.'+n,self)
        raise AttributeError(n)
    def __hash__(self): return self.id
for nm,op in(('add','+'),('sub','-'),('mul','*'),('truediv','/'),('lshift','<<'),('rshift','>>'),('and','&'),('or','|'),('xor','^'),('lt','<'),('le','<='),('gt','>'),('ge','>='),('eq','=='),('ne','!=')):
    def f(s,o,op=op): return mk(op,s,o)
    def r(s,o,op=op): return mk(op,o,s)
    setattr(E,'__%s__'%nm,f); setattr(E,'__r%s__'%nm,r)
E.__neg__=lambda s: mk('neg',s); E.__invert__=lambda s: mk('~',s)
num=lambda x: isinstance(x,(int,float)) and not isinstance(x,bool)
def mk(op,*a):
    if all(num(x) for x in a):
        try:
            x=a[0]; y=a[1] if len(a)>1 else None
            return {'+':lambda:x+y,'-':lambda:x-y,'*':lambda:x*y,'/':lambda:x/y,'<<':lambda:(int(x)<<int(y))&0xffffffff,'>>':lambda:int(x)>>int(y),'&':lambda:int(x)&int(y),'|':lambda:int(x)|int(y),'^':lambda:int(x)^int(y),
                    'neg':lambda:-x,'~':lambda:(~int(x))&0xffffffff,'<':lambda:int(x<y),'<=':lambda:int(x<=y),'>':lambda:int(x>y),'>=':lambda:int(x>=y),'==':lambda:int(x==y),'!=':lambda:int(x!=y)}[op]()
        except Exception: pass
    if op=='*':
        if any(num(x) and x==0 for x in a): return 0.0
        if num(a[0]) and a[0]==1: return a[1]
        if num(a[1]) and a[1]==1: return a[0]
    if op=='+':
        if num(a[0]) and a[0]==0: return a[1]
        if num(a[1]) and a[1]==0: return a[0]
    if op=='-' and num(a[1]) and a[1]==0: return a[0]
    if op in('>>','<<') and num(a[1]) and a[1]==0: return a[0]
    return E(op,*a)
def fn(name):
    def f(*a): return mk(name,*a)
    return f
def asfloat(x):
    if isinstance(x,int) and not isinstance(x,bool): return struct.unpack('<f',struct.pack('<I',x&0xffffffff))[0]
    return x
asuint=lambda x:x
def mad(a,b,c): return mk('+',mk('*',a,b),c)
def f16tof32(x):
    hi=isinstance(x,E) and x.op=='>>' and num(x.a[1]) and x.a[1]==16
    y=x.a[0] if hi else x
    if isinstance(y,E) and y.op=='|' and isinstance(y.a[0],E) and y.a[0].op=='h':
        b=y.a[1]
        if hi: return b.a[0].a[0] if isinstance(b,E) and b.op=='<<' and isinstance(b.a[0],E) and b.a[0].op=='h' else 0.0
        return y.a[0].a[0]
    if isinstance(y,E) and y.op=='h': return 0.0 if hi else y.a[0]
    return mk('hi16' if hi else 'lo16',y)
true=True; false=False
vid=E('vid'); iid=E('iid')
def ip_index(x): return E('vindex')
def ip_first_instance(): return 0
def WaveGetLaneIndex(): return E('lane')
class P2:
    def __init__(s,x,y=None): s.x=x; s.y=x if y is None else y
    def __or__(s,o): return P2(mk('|',s.x,getattr(o,'x',o)),mk('|',s.y,getattr(o,'y',o)))
    __and__=__or__
    def __invert__(s): return s
    def __eq__(s,o): return E('pair==',s.x)
    def __ne__(s,o): return E('pair!=',s.x)
    __hash__=object.__hash__
def uint2(a,b=None): return P2(a,b)
def float2(a,b): return (a,b)
def float3(a,b,c): return (a,b,c)
def float4(*a): return a
uint4=float4; int3=float3; int4=float4
CONDS=[]
def ballot(c):
    CONDS.append(c); return P2(c)
def lane_on(c): return c.x if isinstance(c,P2) else c
def sel(c,b,a):
    if num(c): return b if c else a
    return mk('sel',c,b,a)
def wqm32(x): return x
def all_(x): return E('all',x)
def any_(x): return E('any',x)
class Mem:
    def __init__(s,base,off): s.base=base; s.off=off
    def Load(s,k): return load(s.base,s.off+k)
def name_of(b):
    return b
def load(base,off):
    if isinstance(off,E) or isinstance(base,P2): return mk('ld',base,off)
    return mk('ld',base,int(off))
def ptr(lo,hi=None): return lo
def win(a,o=None): return a
WaveReadLaneFirst=lambda x:x
class Tex:
    def __init__(s,d): s.d=d
    def Sample(s,sm,uv,*a): return mk('tex',s.d,*uv) if isinstance(uv,tuple) else mk('tex',s.d,uv)
    def SampleLevel(s,sm,uv,l): return mk('texl',s.d,*uv,l)
    def SampleBias(s,sm,uv,b): return mk('texb',s.d,*uv,b)
    def SampleGrad(s,sm,uv,*a): return mk('texg',s.d,*uv)
    def SampleCmpLevelZero(s,sm,uv,r): return mk('cmp',s.d,*uv,r)
    def CalculateLevelOfDetailUnclamped(s,*a): return 0
    def Load(s,a): return mk('texload',s.d,*a)
class Heap:
    def __getitem__(s,i): return Tex(i)
ResourceDescriptorHeap=Heap(); SamplerDescriptorHeap=Heap()
def res_lookup(d1,d2,n): return P2(mk('T',d1[0]),0)
def samp_lookup(*a): return 0
OUT={}
def mkosel(i):
    def f(fl,u): OUT[i]=fl; return fl
    return f
for i in range(8): globals()['OSEL%d'%i]=mkosel(i)
def f2h(x,rtz=False): return mk('h',x)
COLLAPSE=[False]
def GetAttributeAtVertex(a,k): return E('vtx',a,0 if COLLAPSE[0] else k)
for k in('saturate','rcp','rsqrt','sqrt','log2','exp2','abs','floor','round','frac','fract_f32','isnan','max','min','clamp','med3_f32','round_ne','sin','cos','dpp16','read_lane','sdwa_sel','sdwa_dst','fclass','firstbitlow','buf_in','fmt_load','cos','sin','countbits','reversebits'):
    globals()[k]=fn(k)
def lodstat(*a): pass
VOUT={}
def fmt_load(vs,a,n=0): return mk('vfetch',a.base,a.off,n) if isinstance(a,Mem) else mk('vfetch',a,n)
def probe_rec(*a): pass
def probe_at(*a): pass
def LDS_SYNC(): pass
def translate(line):
    l=re.sub(r'\s*//.*$','',line.strip())
    if l in('IP_SET_BODY',): return []
    if not l or l.startswith('#') or l.startswith('//'): return []
    if re.match(r'(\[branch\] )?if \(.*\) \{$',l) or l in('{','}','} else {','break;','return;','if (!act) discard;') or l.startswith('[unroll]') or l.startswith('[loop]') or l.startswith('while'): return []
    l=re.sub(r'^if \(act[d]?\) ','',l)
    l=re.sub(r'(?<![\w.])(0x[0-9a-fA-F]+)u?ll\b',r'\1',l); l=re.sub(r'(?<![\w.])(0x[0-9a-fA-F]+)u\b',r'\1',l)
    l=re.sub(r'(?<![\w.])(\d+\.\d*(?:e[-+]?\d+)?)f\b',r'\1',l); l=re.sub(r'(?<![\w.x])(\d+)u\b',r'\1',l)
    l=re.sub(r'\((uint|int|float|uint64_t|int64_t)\)','',l)
    m=re.match(r'^(o_a\d+|o_pos) = (float4\(.*\));$',l)
    if m: return ['VOUT["%s"]=%s'%m.groups()]

    l=re.sub(r'\b(Texture2DArray<\w+>|Texture2D<\w+>|Texture3D<\w+>|TextureCube<\w+>|SamplerComparisonState|SamplerState|RWByteAddressBuffer|uint64_t|int64_t|float4|float3|float2|float|uint4|uint3|uint2|uint|int|bool)\s+(?=[A-Za-z_]\w*\s*(=|;|,))','',l)
    l=l.replace('&&',' and ').replace('||',' or '); l=re.sub(r'!(?!=)',' not ',l)
    l=re.sub(r'\ball\(','all_(',l); l=re.sub(r'\bany\(','any_(',l)
    l=re.sub(r'\(rel \+ \d+ <= lim \? (mb\.Load\(o \+ \d+\)) : \d+\)',r'\1',l)
    l=re.sub(r'buf_in\([^;]*?\) \? (mb\.Load\(o \+ \d+\)|fmt_load\([^;]*?\)) : \d+',r'\1',l)
    l=re.sub(r'([\w\[\]\.]+) = ([^;?]+?) \? ([^;:]+?) : ([^;]+);',lambda m:'%s = sel(%s, %s, %s);'%m.groups(),l)
    st=[]; depth=0; cur=''
    for ch in l:
        if ch in'([': depth+=1
        if ch in')]': depth-=1
        if ch==';' and depth==0: st.append(cur); cur=''
        else: cur+=ch
    st.append(cur); out=[]
    for s in st:
        s=s.strip().strip('{}').strip()
        if not s: continue
        if s.startswith('uint o') or s=='o' or s.startswith('lim =') or s.startswith('rel =') : continue
        parts=[]; depth=0; cur=''
        for ch in s:
            if ch in'([': depth+=1
            if ch in')]': depth-=1
            if ch==',' and depth==0: parts.append(cur); cur=''
            else: cur+=ch
        parts.append(cur)
        if len(parts)>1 and all(re.match(r'\s*[A-Za-z_]\w*\s*=(?!=)',p) for p in parts): out+= [p.strip() for p in parts]
        else: out.append(s)
    return out
class _Bary:
    x=1.0; y=0.0; z=0.0
def reset():
    NODES.clear(); ORDER.clear(); OUT.clear(); VOUT.clear(); CONDS.clear()
def run(h,cb=None,outs=None,collapse=False):
    reset(); COLLAPSE[0]=collapse
    f=glob.glob(H+h+'*.hlsl')[0]; L=open(f).read().split('\n'); n=next((i for i,l in enumerate(L) if l.startswith('void VS_ENTRY')),None) or next(i for i,l in enumerate(L) if l.startswith('void main'))
    env=dict(globals()); s=[E('ud%d'%i) for i in range(128)]; v=[E('v0_%d'%i) for i in range(256)]
    env.update(s=s,v=v,vcc=P2(0),exec=P2(E('exec')),m0=0,scc=E('scc'),_null=0,L=E('lane'),g_bary=_Bary() if collapse else E('bary'),fpos=E('fpos'),ff=E('frontface'),act=True,actd=True,wr=True,pc=0,o=0,g_miss=0,g_probe_on=0)
    for i in range(16): env['i_a%d'%i]=E('a%d'%i); env['ia_%d'%i]=E('ia%d'%i)
    bad=0; first=[]
    for k,line in enumerate(L[n+1:]):
        if 'PRIM_MASK' in line: s[2]=0; continue
        if 'g_ud4' in line or 'for (uint k' in line or 'VALUE_PROBE' in line or 'STENCIL' in line or 'pm.' in line or 'key =' in line: continue
        if 'act = lane_on' in line or 'exec' in line and '=' in line and ('exec.x' in line or 'exec =' in line): continue
        if re.search(r'o_c\d = 0;',line): continue
        if line.strip().startswith('uint s') and 'vcc' in line: continue
        for stmt in translate(line):
            m=re.match(r'^a = ptr\((.+?)\) \+ (.+)$',stmt)
            if m:
                parts=m.group(1).split(','); env['a']=Mem(eval(parts[0],env),eval(m.group(2).replace('vcc.x','vcc.x'),env)); continue
            if stmt.startswith('mb = win'): env['mb']=env['a']; continue
            try: exec(stmt,env)
            except Exception as e:
                bad+=1
                if len(first)<15: first.append((n+2+k,stmt[:120],str(e)[:60]))
    return OUT,bad,first
def fmt(x,cb,names):
    if isinstance(x,bool): return str(x)
    if num(x): return ('%.6g'%x) if isinstance(x,float) else (hex(x) if x>255 else str(x))
    if isinstance(x,P2): return fmt(x.x,cb,names)
    if isinstance(x,tuple): return '('+', '.join(fmt(y,cb,names) for y in x)+')'
    return names.get(x.id) or str(x.op)
def label(x,cb):
    if x.op=='ld':
        b,o=x.a
        if isinstance(b,E) and b.op=='ld' and isinstance(b.a[0],E) and b.a[0].op=='ud0' and b.a[1]==24 and num(o):
            if cb and o>=cb: return 'TEXDESC%d+%d'%((o-cb)//32,(o-cb)%32)
            return 'MAT+%d'%o
        if isinstance(b,E) and b.op=='ld' and isinstance(b.a[0],E) and b.a[0].op=='ud0' and b.a[1]==8 and num(o): return 'FRM+%d'%o
    if x.op=='T':
        d=label(x.a[0],cb) if isinstance(x.a[0],E) else None
        if d and d.startswith('TEXDESC'): return 'T%s'%d[7:].split('+')[0]
    return None
def listing(roots,cb):
    seen=set(); order=[]
    def walk(x):
        if not isinstance(x,E) or x.id in seen: return
        seen.add(x.id)
        if label(x,cb) is None:
            for y in x.a:
                if isinstance(y,P2): walk(y.x)
                elif isinstance(y,tuple): [walk(z) for z in y]
                else: walk(y)
        order.append(x)
    for r in roots: walk(r)
    names={}; lines=[]
    uses={}
    for x in order:
        for y in x.a:
            if isinstance(y,E): uses[y.id]=uses.get(y.id,0)+1
    for x in sorted(order,key=lambda e:e.id):
        lb=label(x,cb)
        if lb: names[x.id]=lb; continue
        if x.op.startswith('ud') or x.op.startswith('v0_') or x.op in('a0','a1','a2','a3','a4','a5','ia0','ia1','exec','bary','fpos','frontface','lane','scc'): names[x.id]=x.op; continue
        a=[fmt(y,cb,names) for y in x.a]
        if x.op=='vtx': e='%s[%s]'%(a[0],a[1])
        elif x.op.startswith('.'): e=a[0]+x.op
        elif x.op in('+','-','*','/','<<','>>','&','|','^','<','<=','>','>=','=='): e='%s %s %s'%(a[0],x.op,a[1])
        elif x.op=='neg': e='-'+a[0]
        else: e='%s(%s)'%(x.op,', '.join(a))
        if len(e)<40 and uses.get(x.id,0)<=1 and not x.op.startswith('tex'): names[x.id]='('+e+')' if ' ' in e else e
        else: nm='t%d'%x.id; names[x.id]=nm; lines.append('%s = %s'%(nm,e))
    return lines,names
if __name__=='__main__':
    h=sys.argv[1]; cb=int(sys.argv[2]) if len(sys.argv)>2 else None; want=[int(x) if x.isdigit() else x for x in sys.argv[3].split(',')] if len(sys.argv)>3 else None
    OUTS,bad,first=run(h)
    print('# program',h,'statements not understood:',bad); [print('#  ',x) for x in first]
    if VOUT: OUTS={k:v for k,v in VOUT.items()}
    if len(sys.argv)>4 and sys.argv[4]=='conds':
        def has_tex(x,seen=set()):
            if not isinstance(x,E) or x.id in seen: return False
            seen.add(x.id)
            return x.op=='tex' or any(has_tex(y) for y in x.a if isinstance(y,E))
        C=[c for c in CONDS if isinstance(c,E) and has_tex(c,set())]
        lines,names=listing(C,cb); print('\n## conditions on pictures'); print('\n'.join(lines)); print([fmt(c,cb,names) for c in C])
    for i,o in sorted(OUTS.items()):
        if want and i not in want: continue
        lines,names=listing([y for y in o if isinstance(y,E)],cb)
        print('\n## export %s'%i); print('\n'.join(lines)); print('o_%s = (%s)'%(i,', '.join(fmt(y,cb,names) for y in o)))
