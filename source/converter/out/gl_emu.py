import re,struct,math
TK=re.compile(r'\s*(?:(0[xX][0-9a-fA-F]+[uU]?[lL]*|\d+\.\d*(?:[eE][-+]?\d+)?f?|\d+(?:[uU][lL]*)?f?|\.\d+f?)|([A-Za-z_]\w*)|(<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^~!?:()\[\],.<>=]))')
TYPES={'uint','int','float','uint64_t','int64_t','uint2','uint3','uint4','float2','float3','float4','bool','int2'}
def toks(s):
    o=[];p=0;s=s.strip()
    while p<len(s):
        m=TK.match(s,p); assert m,('tok',s[p:p+60]); o.append(m[1] or m[2] or m[3]); p=m.end()
    return o
PR={'||':1,'&&':2,'|':3,'^':4,'&':5,'==':6,'!=':6,'<':7,'>':7,'<=':7,'>=':7,'<<':8,'>>':8,'+':9,'-':9,'*':10,'/':10,'%':10}
FL={'asfloat','mad','fract_f32','rcp','saturate','floor','rsqrt','sqrt','trunc','round_ne','cos','sin','exp2','log2','med3_f32'}
class P:
    def __init__(s,t,ty): s.t=t;s.i=0;s.ty=ty
    def pk(s): return s.t[s.i] if s.i<len(s.t) else None
    def nx(s): s.i+=1; return s.t[s.i-1]
    def expr(s):
        a=s.bin(0)
        if s.pk()=='?': s.nx(); b=s.expr(); assert s.nx()==':'; c=s.expr(); return(b[0],'(%s if %s else %s)'%(b[1],a[1],c[1]))
        return a
    def bin(s,lv):
        a=s.un()
        while s.pk() in PR and PR[s.pk()]>lv:
            o=s.nx(); b=s.bin(PR[o]); f='float' in(a[0],b[0]); v=a[0] if a[0].endswith(('2','3','4')) and a[0]!='uint64_t' else b[0]
            if o in('&&','||'): a=('bool','(%s %s %s)'%(a[1],'and' if o=='&&' else 'or',b[1]))
            elif o in('==','!=','<','>','<=','>='):
                x,y=a[1],b[1]; a=('bool','(%s%s%s)'%(x,o,y)) if not v[-1] in'23' else ('bool','(%s%s%s)'%(x,o,y))
            elif f: a=('float','F(%s%s%s)'%(a[1],o,b[1]) if o!='/' else 'div(%s,%s)'%(a[1],b[1]))
            elif 'uint2' in(a[0],b[0]): a=('uint2','(%s%s%s)'%(a[1],o,b[1]))
            else:
                t='uint64_t' if 'uint64_t' in(a[0],b[0]) or 'int64_t' in(a[0],b[0]) else 'uint' if 'uint' in(a[0],b[0]) else a[0] if a[0]!='bool' else 'uint'
                y='(%s&31)'%b[1] if o in('<<','>>') and t!='uint64_t' else b[1]; e='(%s%s%s)'%(a[1],o if o!='/' else '//',y); a=(t,'(%s&0xffffffff)'%e if t=='uint' and o in('+','-','*','<<') else e)
        return a
    def un(s):
        t=s.pk()
        if t=='-': s.nx(); a=s.un(); return(a[0],'(-%s)'%a[1] if a[0]!='uint' else '((-%s)&0xffffffff)'%a[1])
        if t=='~': s.nx(); a=s.un(); return('uint2','((~%s)&0xffffffffffffffff)'%a[1]) if a[0]=='uint2' else ('uint','((~%s)&0xffffffff)'%a[1])
        if t=='!': s.nx(); a=s.un(); return('bool','(not %s)'%a[1])
        if t=='(' and s.t[s.i+1] in TYPES and s.t[s.i+2]==')':
            s.nx(); y=s.nx(); s.nx(); a=s.un(); 
            return (y,{'float':'F(float(%s))','int':'sint(%s)','uint':'(int(%s)&0xffffffff)','uint64_t':'int(%s)','int64_t':'int(%s)'}[y]%a[1])
        return s.post()
    def post(s):
        t=s.nx()
        if t=='(': a=s.expr(); assert s.nx()==')',s.t; a=(a[0],'(%s)'%a[1])
        elif re.match(r'0[xX]',t): a=('uint',str(int(t.rstrip('uUlL'),16)))
        elif re.match(r'[\d.]',t): a=('float',repr(float(t.rstrip('f')))) if '.' in t or t.endswith('f') else ('uint' if t[-1] in'uUlL' else 'int',t.rstrip('uUlL'))
        elif s.pk()=='(':
            s.nx(); A=[]
            while s.pk()!=')': A.append(s.expr()); (s.nx() if s.pk()==',' else None)
            s.nx(); g=','.join(x[1] for x in A)
            if t=='uint2' and len(A)==2: a=('uint2','(%s|(%s<<32))'%(A[0][1],A[1][1]))
            elif t in('uint3','uint4','float2','float3','float4'): a=(t,'[%s]'%g)
            elif t in FL: a=('float','%s_(%s)'%(t,g))
            elif t in('min','max','abs','clamp'): a=(A[0][0],('f' if any(x[0]=='float' for x in A) else 'i')+t+'(%s)'%g)
            elif t in('asuint',): a=('uint','U(%s)'%g) if not A[0][0].startswith('float4') else ('uint4','[U(q) for q in %s]'%g)
            elif t=='fmt_load': a=('uint','LD(%s+4*%s)'%(A[1][1],A[2][1]))
            elif t=='ballot': a=('uint2','(1 if %s else 0)'%g)
            elif t=='lane_on': a=('bool','bool(%s&1)'%g)
            elif t in('all','any'): a=('bool','bool(%s)'%g)
            elif t=='WaveReadLaneFirst' or t=='first_active': a=A[0]
            elif t in('ptr',): a=('uint64_t','ptr(%s)'%g)
            elif t=='mem_atomic': a=('uint','AT(%s)'%g)
            elif t=='buf_in': a=('bool','True')
            elif t=='uint': a=('uint','(int(%s)&0xffffffff)'%g)
            else: a=({'fclass':'bool'}.get(t,'uint'),'%s_(%s)'%(t,g))
        else: a=({'vcc':'uint2','exec':'uint2'}.get(t) or s.ty.get(t,'uint'),{'true':'True','false':'False','exec':'exec_'}.get(t,t))
        while s.pk() in('.','['):
            o=s.nx()
            if o=='[': i=s.expr(); assert s.nx()==']'; a=('uint','%s[%s]'%(a[1],i[1]))
            else:
                f=s.nx()
                if f=='Load':  s.nx(); x=s.expr(); s.nx(); a=('uint','LD(mb+%s)'%x[1])
                elif f=='SampleLevel': d=1
                elif a[0]=='uint2': a=('uint','(%s&0xffffffff)'%a[1] if f=='x' else '((%s>>32)&0xffffffff)'%a[1])
                else: a=('float' if a[0].startswith('float') else 'uint','%s[%d]'%(a[1],'xyzw'.index(f)))
        return a
def ex(x,ty): q=P(toks(x),ty); a=q.expr(); assert q.i==len(q.t),(x,q.t[q.i:]); return a
def compile_(path):
    src=open(path).read(); s=src[src.index('void main('):]; s=re.sub(r'//[^\n]*','',s); s=s[s.index('{')+1:]; o=['def run(s,v,LD,ST,TEX,env,AT=None):','  globals().update(env)' if 0 else '  pass','  vcc=0;exec_=1;o=0;T=0;S=0;m0=0xffffffff;scc=False;_null=0;act=True;mb=0;a=0;r=0;m=0;pc=0']
    i=s.index('bool act'); s=s[s.index('\n',i)+1:]
    for m in re.finditer(r'(?m)^\s*(v\[0\] = tid|s\[\d+\] = gid)',''): pass
    def st(x,ind,ty):
        x=x.strip(); I='  '*ind
        if not x or x=='return': 
            if x: o.append(I+'return')
            return
        if re.match(r'if \((act[^{]*?)\) ',x) and not x.endswith('}'):
            j=3;d=0
            while 1:
                d+=(x[j]=='(')-(x[j]==')'); j+=1
                if d==0: break
            o.append(I+'if %s:'%ex(x[3:j],ty)[1]); st(x[j:],ind+1,ty); return
        if x.startswith(('uint o','mark_dirty','lodstat','probe_rec','SamplerState','Texture','T = ','uint S','guard')) : return
        if x.startswith('RWByte'): o.append(I+'mb=a'); return
        if x=='break': o.append(I+'break'); return
        if 'SampleLevel' in x: g=re.search(r'float([23])\((.*)\), *([^,()]*)\)$',x) or re.search(r'float([23])\((.*)\)\s*,(.*)\)$',x); ty['r']='float4'; o.append(I+'r=TEX([%s])'%','.join(ex(q,ty)[1] for q in sp(g[2]))); return
        g=re.match(r'mb\.Store\(o \+ (\d+), (.*)\)$',x)
        if g: o.append(I+'ST(mb+%s,%s)'%(g[1],ex(g[2],ty)[1])); return
        g=re.match(r'(uint64_t|uint4|uint3|uint2|uint|float4|float|int|bool) (?=\w+\s*=)',x)
        if g:
            for q in sp(x[g.end():]):
                if '=' not in q: continue
                k,e=re.match(r'\s*(\w+)\s*=(?!=)(.*)',q,re.S).groups()
                if 'pre_res' in e or 'samp_lookup' in e: continue
                z=ex(e,ty); t=g[1]; ty[k]=t; y=z[1]
                if t=='float' and z[0]!='float': y='F(float(%s))'%y
                if t=='int': y='sint(%s)'%y
                o.append(I+'%s=%s'%(k,y))
            return
        g=re.match(r'((?:[sv]\[\d+\])|vcc\.[xy]|vcc|exec\.[xy]|exec|scc|m0|pc|act)\s*=(?!=)(.*)$',x,re.S)
        assert g,('stmt',x[:200]); k=g[1]
        y=ex(g[2],ty)[1]
        if k[:4] in('vcc.','exec') and '.' in k: b={'vcc':'vcc','exec':'exec_'}[k[:-2]]; o.append(I+(b+'=('+b+'&~0xffffffff)|('+y+')' if k[-1]=='x' else b+'=('+b+'&0xffffffff)|(('+y+')<<32)')); return
        o.append(I+'%s=%s'%({'exec':'exec_'}.get(k,k),y))
    def sp(x):
        d=0;q=['']
        for c in x:
            d+=(c in '([{')-(c in ')]}')
            if c==',' and d==0: q.append('')
            else: q[-1]+=c
        return q
    def body(p,ind,ty):
        n0=len(o)
        while True:
            while p<len(s) and s[p] in ' \n\t\r;': p+=1
            if p>=len(s) or s[p]=='}': 
                if len(o)==n0: o.append('  '*ind+'pass')
                return p+1
            m=re.compile(r'\[branch\] if (?=\()|if (?=\()|\[loop\] for|for').match(s,p)
            if s[p]=='{': p=body(p+1,ind,dict(ty)); continue
            if m:
                j=m.end(); d=0
                while s[j]!='(': j+=1
                b=j
                while 1:
                    d+=(s[j]=='(')-(s[j]==')'); j+=1
                    if d==0: break
                q=j
                while s[q] in ' \n': q+=1
                if s[q]=='{':
                    c='for _l in range(5000)' if 'for' in m[0] else 'if '+ex(s[b:j],ty)[1]; o.append('  '*ind+c+':'); p=body(q+1,ind+1,dict(ty))
                    g=re.compile(r'\s*else \{').match(s,p)
                    if g: o.append('  '*ind+'else:'); p=body(g.end(),ind+1,dict(ty))
                    continue
            e=p;d=0
            while not(s[e]==';' and d==0): d+=(s[e] in '([{')-(s[e] in ')]}'); e+=1
            st(s[p:e],ind,ty); p=e+1
    body(0,1,{}); return '\n'.join(o)
def F(x):
    try: return struct.unpack('<f',struct.pack('<f',x))[0]
    except OverflowError: return math.copysign(math.inf,x)
def U(x): return struct.unpack('<I',struct.pack('<f',x))[0] if isinstance(x,float) else int(x)&0xffffffff
def asfloat_(x): return struct.unpack('<f',struct.pack('<I',int(x)&0xffffffff))[0] if not isinstance(x,float) else x
def sint(x): x=int(x)&0xffffffff; return x-(1<<32) if x>>31 else x
def mad_(a,b,c): return F(F(a*b)+c) if isinstance(a,float) or isinstance(b,float) else (a*b+c)&0xffffffff
def div(a,b): return F(a/b) if b else math.copysign(math.inf,a)
def fract_f32_(x): return min(F(x-math.floor(x)),0.99999994) if math.isfinite(x) else math.nan
rcp_=lambda a:div(1.0,a); saturate_=lambda a:min(max(a,0.0),1.0) if a==a else 0.0; floor_=lambda a:F(float(math.floor(a))) if math.isfinite(a) else a; trunc_=lambda a:float(math.trunc(a)) if math.isfinite(a) else a; round_ne_=lambda a:float(round(a)) if math.isfinite(a) else a
rsqrt_=lambda a:F(1/math.sqrt(a)) if a>0 else math.inf; sqrt_=lambda a:F(math.sqrt(a)) if a>=0 else math.nan
cos_=lambda a:F(math.cos(a)); sin_=lambda a:F(math.sin(a)); exp2_=lambda a:F(2.0**a); log2_=lambda a:F(math.log2(a)) if a>0 else -math.inf
med3_f32_=lambda a,b,c:sorted([a,b,c])[1]
def _mm(f):
    def g(a,b): return b if a!=a else a if b!=b else f(a,b)
    return g
fmin=_mm(min); fmax=_mm(max); imin=min; imax=max; fabs=abs; iabs=abs; fclamp=lambda a,l,h:fmax(l,fmin(a,h)); iclamp=lambda a,l,h:max(l,min(a,h))
def fclass_(a,b):
    n=a!=a; inf=a in(math.inf,-math.inf); neg=math.copysign(1,a)<0; z=a==0; d=(not z) and abs(a)<1.17549435e-38
    return bool(b&(3 if n else (4 if neg else 512) if inf else (32 if neg else 64) if z else (16 if neg else 128) if d else (8 if neg else 256)))
def reversebits_(x): return int('{:032b}'.format(x)[::-1],2)
def ptr(a,b): return (b<<32)|a
def f2h_(x,r=False): return struct.unpack('<H',struct.pack('<e',x))[0]
