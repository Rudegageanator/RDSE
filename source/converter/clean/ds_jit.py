import re,struct,math,os,sys
import ds_dxc as D
OPS='MAD LERP MADS SEL SNAP NMIX MUL ADD MAX MIN GE GT DP3 RDP CUBE SMP SMPN SMPM SMP0 NZ MOV SQRT RSQ RCP ABS EXP2 LOG2 FRAC IN SIN'.split()
MODES=[tuple('xyzw'.index(h) for h in m) for m in 'xyzw xxxx yyyy zzzz wwww zwxy xyxy zwzw'.split()]; HOLE=400
class Cannot(Exception): pass
def f32(x): 
    try: return struct.unpack('<f',struct.pack('<f',x))[0]
    except OverflowError: return math.copysign(math.inf,x)
def lit(x): return '0x%016X'%struct.unpack('<Q',struct.pack('<d',f32(x)))[0]
def num(t):
    if t[:2]=='0x': return struct.unpack('<d',struct.pack('<Q',int(t,16)))[0]
    try: return float(t)
    except ValueError: return None
class Sums:
    def __init__(s): s.n=[]; s.ix={}
    def put(s,*k):
        i=s.ix.get(k)
        if i is None: i=s.ix[k]=len(s.n); s.n.append(k)
        return i
    def c(s,v): v=f32(v); return s.put('k',0. if v==0 else v)
    def k(s,i): n=s.n[i]; return n[1] if n[0]=='k' else None
    def mul(s,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return s.c(x*y if x*y==x*y else 0.)
        if x==0 or y==0: return s.c(0)
        if x==1: return b
        if y==1: return a
        return s.put('fmul',*sorted((a,b)))
    def add(s,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return s.c(x+y)
        if x==0: return b
        if y==0: return a
        return s.put('fadd',*sorted((a,b)))
    def sub(s,a,b):
        x,y=s.k(a),s.k(b)
        if a==b: return s.c(0)
        if x is not None and y is not None: return s.c(x-y)
        if y is not None: return s.add(a,s.c(-y))
        return s.put('fsub',a,b)
    def mad(s,a,b,c): return s.add(s.mul(a,b),c)
    def lerp(s,a,b,t):
        x=s.k(t)
        if x==0 or a==b: return a
        if x==1: return b
        return s.add(a,s.mul(s.sub(b,a),t))
    F={6:abs,7:lambda a:min(max(a,0.),1.) if a==a else 0.,13:math.sin,21:lambda a:2.**a if a<128 else math.inf,22:lambda a:a-math.floor(a),23:lambda a:math.log2(a) if a>0 else -math.inf,24:lambda a:math.sqrt(max(a,0)),25:lambda a:1/math.sqrt(a) if a>0 else math.inf}
    def un(s,o,a):
        x=s.k(a)
        if x is not None and abs(x)<math.inf: return s.c(s.F[o](x))
        if s.n[a][:2]==('un',o) and o in(6,7): return a
        return s.put('un',o,a)
    def rcp(s,a):
        x=s.k(a)
        return s.c(1/x if x else math.inf) if x is not None else s.put('rcp',a)
    def two(s,o,a,b):
        x,y=s.k(a),s.k(b)
        if a==b: return a
        if x is not None and y is not None: return s.c(max(x,y) if o==35 else min(x,y))
        return s.put('bin',o,*sorted((a,b)))
    def cmp(s,o,a,b):
        x,y=s.k(a),s.k(b)
        if x is not None and y is not None: return {'oge':x>=y,'ogt':x>y,'une':x!=y}[o]
        if o!='une':
            for q,g in((y,True),(x,False)):
                if q is not None and abs(q)==math.inf: return (q<0)==g
        n=s.n[a]
        if o=='une' and y==0 and n[0]=='sel' and s.k(n[2])==1 and s.k(n[3])==0: return n[1]
        return s.put('cmp',o,a,b)
    def sel(s,c,a,b):
        if c is True or a==b: return a
        if c is False: return b
        return s.put('sel',c,a,b)
    def dot(s,a,b,n=3): 
        r=s.mul(a[0],b[0])
        for x,y in zip(a[1:n],b[1:n]): r=s.add(r,s.mul(x,y))
        return r
def carry(rows,E,holes=False):
    nq,nk,nh,fl=[int(x) for x in rows[0]]; Z=E.c(0); o=[int(x) for x in rows[1]]+[int(x) for x in rows[2]]
    inp=lambda k,c: E.put('in',4*k+c); R=[[Z]*4 for _ in range(32)]; R[0]=[inp(0,c) for c in range(4)]
    def rd(v):
        if v>=256: return [E.c(x) for x in rows[v-253]]
        return [R[v>>3][l] for l in MODES[v&7]]
    def ready(x,q):
        n={1:4,2:4,10:4,14:4,18:4}.get(x,3)
        if x==8: return [inp(6,1),inp(7,1),inp(5,1),Z]
        if x==11: c=E.cmp('ogt',inp(11,0),E.c(.5)); return [E.sel(c,E.sub(inp(11,l),E.c(1)),E.c(rows[q-253][l])) for l in range(4)]
        if x==20: return [inp(20,0),inp(20,1),E.c(1),E.c(1)]
        if x==21: return [inp(21,0)]*4
        if x in(15,16,17,22,23) or x<20: return [inp(x,l) for l in range(n)]+[Z]*(4-n)
        raise Cannot('ready value %d'%x)
    for q in rows[3+nk:3+nk+(nh if holes else nq)]:
        w,qa,qb,qc=[int(x) for x in q]; op=OPS[w&31]; d=w>>5&31; x=w>>14; a=rd(qa) if op!='IN' else None; i=OPS.index(op); b=rd(qb) if i<=14 else None; c=rd(qc) if i<=5 else None; m=[l for l in range(4) if w>>10+l&1]; r=[Z]*4
        v=lambda f: [f(l) if l in m else Z for l in range(4)]
        if op=='MAD': r=v(lambda l:E.mad(a[l],b[l],c[l]))
        elif op=='MADS': r=v(lambda l:E.un(7,E.mad(a[l],b[l],c[l])))
        elif op=='LERP': r=v(lambda l:E.lerp(a[l],b[l],c[l]))
        elif op=='SEL': r=v(lambda l:E.sel(E.cmp('une',a[l],Z),b[l],c[l]))
        elif op=='SNAP': r=v(lambda l:E.sel(E.cmp('oge',b[l],a[l]),Z,E.sel(E.cmp('oge',a[l],c[l]),E.c(1),a[l])))
        elif op=='NMIX': r=[E.mad(a[0],b[2],E.mul(b[0],a[2])),E.mad(a[1],b[2],E.mul(b[1],a[2])),E.mad(a[2],b[2],c[0]),Z]
        elif op=='MUL': r=v(lambda l:E.mul(a[l],b[l]))
        elif op=='ADD': r=v(lambda l:E.add(a[l],b[l]))
        elif op=='MAX': r=v(lambda l:E.two(35,a[l],b[l]))
        elif op=='MIN': r=v(lambda l:E.two(36,a[l],b[l]))
        elif op in('GE','GT'): r=v(lambda l:E.sel(E.cmp('oge' if op=='GE' else 'ogt',a[l],b[l]),E.c(1),Z))
        elif op=='DP3': r=[E.dot(a,b)]*4
        elif op=='RDP': r=[E.un(25,E.dot(a,b))]*4
        elif op=='NZ': r=[E.un(24,E.two(35,Z,E.sub(E.c(1),E.dot(a,a,2))))]*4
        elif op=='CUBE': r=[E.put('cube',a[0],a[1],a[2],b[0],l) for l in range(4)]
        elif op in('SMP','SMPN','SMPM','SMP0'):
            r=[E.put('pic',x,a[0],a[1],op=='SMP0',l) for l in range(4)]
            if op in('SMPN','SMPM'):
                nx,ny=[E.mad(t,E.c(2),E.c(-1)) for t in r[:2]]; l2=E.mad(nx,nx,E.mul(ny,ny)); n=[nx,ny,E.un(24,E.two(35,Z,E.sub(E.c(1),l2)))]
                if op=='SMPM': f=E.un(25,E.two(35,E.c(1),l2)); n=[E.mul(t,f) for t in n]
                r=n+[r[2]]
        elif op=='MOV': r=a
        elif op=='RCP': r=v(lambda l:E.rcp(a[l]))
        elif op in('SQRT','RSQ','ABS','EXP2','LOG2','FRAC','SIN'): u=dict(SQRT=24,RSQ=25,ABS=6,EXP2=21,LOG2=23,FRAC=22,SIN=13)[op]; r=v(lambda l:E.un(u,a[l]))
        elif op=='IN': r=ready(x,qa)
        else: raise Cannot(op)
        R[d]=[r[l] if l in m else R[d][l] for l in range(4)]
    if holes: return {10:[rd(o[3])[0],Z,Z,Z]}
    t=lambda i: rd(o[i])
    return {0:t(0)[:3]+[t(4)[0]],1:t(1)[:3]+[t(5)[0]],2:(t(2)[:3] if fl&4 else [Z]*3)+[t(6)[0]],3:[E.c(1. if fl&b else 0.) for b in(1,2,4,8)],4:t(3)[:3]+[Z],5:t(7)[:3]+[Z]}
VAL=re.compile(r'%(?:[\w.$-]+|"[^"]*")'); DEF=re.compile(r'^(%[\w.$-]+) = (.*)$',re.S); READ='@dx.op.textureLoad.f32('; SMPL='@dx.op.sampleLevel.f32('
KEEP=re.compile(r'^(call void |br |ret|switch |store |unreachable|.*@dx\.op\.(atomic|bufferUpdateCounter|wave|quad|hitShaderReport|traceRay|callShader|rayQuery|allocateRay|barrier|discard|checkAccess))')
def body(L,first):
    B=[[first,[]]]; hold=None
    for l in L:
        m=re.match(r'^; <label>:(\d+)',l)
        if m: B.append(['%'+m[1],[]]); continue
        m=re.match(r'^([\w.$-]+):',l)
        if m:
            if B[-1][1] or len(B)>1: B.append(['%'+m[1],[]])
            else: B[0][0]='%'+m[1]
            continue
        if hold is not None:
            hold.append(l.strip())
            if l.strip().startswith(']'): B[-1][1].append(' '.join(hold)); hold=None
            continue
        q=l.find('  ;'); l=(l[:q] if q>=0 else l).strip()
        if not l or l[0]==';': continue
        if l.startswith('switch ') and l.endswith('['): hold=[l]; continue
        B[-1][1].append(l)
    return B
def fold(t,V):
    m=re.match(r'^fcmp (?:fast )?(\w+) float (\S+), (\S+)$',t)
    if m:
        a,b=num(m[2]),num(m[3])
        if a is None or b is None: return None
        r={'eq':a==b,'ne':a!=b,'gt':a>b,'ge':a>=b,'lt':a<b,'le':a<=b}.get(m[1][1:]); return None if r is None else str(bool(r)).lower()
    m=re.match(r'^select i1 (true|false), (\S+) (.+), \2 (.+)$',t)
    if m: return m[3] if m[1]=='true' else m[4]
    m=re.match(r'^(and|or|xor) i1 (\S+), (\S+)$',t)
    if m:
        o,a,b=m.groups()
        if a in('true','false'): a,b=b,a
        if b not in('true','false'): return None
        if o=='and': return a if b=='true' else 'false'
        if o=='or': return a if b=='false' else 'true'
        return a if b=='false' else {'true':'false','false':'true'}.get(a)
    return None
def settle(B,V):
    def rep(t):
        if '%' not in t: return t
        def f(m):
            x=m[0]
            for _ in range(99):
                if x not in V: break
                x=V[x]
            return x
        return VAL.sub(f,t)
    for _ in range(12):
        ch=False
        for x in B:
            K=[]
            for l in x[1]:
                m=DEF.match(l); t=rep(m[2] if m else l)
                if m:
                    r=fold(t,V) if t[:4] in('fcmp','sele') or t[:3] in('and','or ','xor') else None
                    if r is not None: V[m[1]]=r; continue
                    K.append(m[1]+' = '+t)
                else:
                    q=re.match(r'^br i1 (true|false), label (%\S+), label (%[\w.$-]+)',t)
                    if q: t='br label '+(q[2] if q[1]=='true' else q[3]); ch=True
                    K.append(t)
            x[1]=K
        nx={x[0]:re.findall(r'label (%[\w.$-]+)',x[1][-1]) for x in B}; seen={B[0][0]}; st=[B[0][0]]
        while st:
            for y in nx[st.pop()]:
                if y not in seen: seen.add(y); st.append(y)
        if len(seen)<len(B): ch=True
        B=[x for x in B if x[0] in seen]; pre={}
        for x in B:
            for y in nx[x[0]]: pre.setdefault(y,set()).add(x[0])
        for x in B:
            K=[]
            for l in x[1]:
                m=re.match(r'^(%\S+) = phi (?:fast )?(.+?) (\[.*)$',l) if ' = phi ' in l else None
                if not m: K.append(l); continue
                w=re.findall(r'\[ (.+?), (%[\w.$-]+) \]',m[3]); z=[q for q in w if q[1] in pre.get(x[0],())]; s={q[0] for q in z}-{m[1]}
                if len(s)==1 and (not next(iter(s)).startswith('%') or len(z)==1): V[m[1]]=next(iter(s)); ch=True; continue
                if len(z)<len(w): l='%s = phi %s %s'%(m[1],m[2],', '.join('[ %s, %s ]'%q for q in z)); ch=True
                K.append(l)
            x[1]=K
        if not ch: break
    D_={}; want=[]; live=set(); Q=[]
    for x in B:
        K=[]; Q.append((x[0],K))
        for l in x[1]:
            m=DEF.match(l)
            if m: n,t=m[1],rep(m[2]); D_[n]=t; K.append((n,t))
            else: n,t=None,rep(l); K.append((None,t))
            if not n or KEEP.match(t): want+=VAL.findall(t)+([n] if n else [])
    while want:
        v=want.pop()
        if v in live or v not in D_: continue
        live.add(v); want+=VAL.findall(D_[v])
    return [[b,[t if n is None else n+' = '+t for n,t in K if n is None or n in live]] for b,K in Q]
def marks(B):
    df={}; where={}; reads={}; pics={}; ex={}
    for b,(n,I) in enumerate(B):
        for i,l in enumerate(I):
            m=DEF.match(l)
            if not m: continue
            n,t=m.groups(); df[n]=t; where[n]=(b,i)
            if READ in t:
                a=[x.split(' ',1)[1] for x in t[t.index(READ)+len(READ):-1].split(', ')]
                if a[4].isdigit() and 20000<=int(a[4])<31000: reads[n]=(int(a[4]),a[3],a[2])
            elif SMPL in t:
                a=[x.split(' ',1)[1] for x in t[t.index(SMPL)+len(SMPL):-1].split(', ')]; y=num(a[4])
                if y and y==int(y) and 22000<=y<23000: pics[n]=(int(y),a[1],a[2])
            elif t.startswith('extractvalue'):
                m=re.match(r'^extractvalue %dx\.types\.ResRet\.f32 (%\S+), (\d+)$',t)
                if m: ex.setdefault(m[1],[]).append((n,int(m[2])))
    return df,where,reads,pics,ex
def ready(L,first):
    B=body(L,first); df,where,reads,pics,ex=marks(B); V={e:'1.000000e+00' for n,(y,_,_) in reads.items() if y in(30000,30000+HOLE) for e,_ in ex.get(n,())}
    return settle(B,V) if V else None
def func(B,lists,level0):
    B=[[n,list(I)] for n,I in B]; V={}; df,where,reads,pics,ex=marks(B); C=[0]
    def back(n):
        a={}; p={}; x=reads[n][1]
        while x[0]=='%':
            t=df.get(x,''); m=re.match(r'^bitcast (?:float|i32) (\S+) to (?:i32|float)$',t) or re.match(r'^extractvalue %dx\.types\.ResRet\.f32 (%\S+), 0$',t)
            if not m:
                m=re.match(r'^fadd (?:fast )?float (\S+), (\S+)$',t)
                if not m: raise Cannot('the marks cannot be followed: '+t[:80])
                u=[re.match(r'^extractvalue %dx\.types\.ResRet\.f32 (%\S+), 0$',df.get(q,'')) for q in m.groups()]; k=[i for i in(0,1) if u[i] and u[i][1] in pics]
                if len(k)!=1: raise Cannot('the marks cannot be followed: '+t[:80])
                y,h,z=pics[u[k[0]][1]]; p[y]=(h,z); x=m[2-k[0]]; continue
            x=m[1]
            if x in reads: a[reads[x][0]]=x; x=reads[x][2]
        return a,p
    ends=[(n,0 if y==20999 else HOLE) for n,(y,_,_) in reads.items() if y in(20999,20999+HOLE)]
    for end,J in ends:
        rows=lists[J]; at,mine=back(end); hd={e for e,_ in ex.get(end,())}
        E=Sums(); res=carry(rows,E,J==HOLE); out=[]; got={}
        def put(t): C[0]+=1; n='%%ds%d'%C[0]; out.append(n+' = '+t); return n
        def val(i):
            st=[i]
            while st:
                j=st[-1]
                if j in got: st.pop(); continue
                n=E.n[j]; o=n[0]; q=[x for x in {'k':(),'in':(),'fmul':n[1:],'fadd':n[1:],'fsub':n[1:],'un':n[2:],'bin':n[2:],'cmp':n[2:],'rcp':n[1:],'sel':n[1:],'pic':n[2:4],'cube':n[1:5]}[o] if x not in got]
                if q: st+=q; continue
                g=lambda k: got[n[k]]
                if o=='k': r=lit(n[1])
                elif o=='in':
                    k=at.get(20000+J+n[1])
                    if k is None: raise Cannot('value %d is not at hand'%n[1])
                    x=reads[k][1]; m=re.match(r'^bitcast float (\S+) to i32$',df.get(x,''))
                    r=m[1] if m else lit(struct.unpack('<f',struct.pack('<I',int(x)&0xffffffff))[0]) if re.match(r'^-?\d+$',x) else put('bitcast i32 %s to float'%x)
                elif o in('fmul','fadd','fsub'): r=put('%s fast float %s, %s'%(o,g(1),g(2)))
                elif o=='un': r=put('call float @dx.op.unary.f32(i32 %d, float %s)'%(n[1],g(2)))
                elif o=='bin': r=put('call float @dx.op.binary.f32(i32 %d, float %s, float %s)'%(n[1],g(2),g(3)))
                elif o=='rcp': r=put('fdiv fast float 1.000000e+00, %s'%g(1))
                elif o=='cmp': r=put('fcmp fast %s float %s, %s'%(n[1],g(2),g(3)))
                elif o=='sel': r=put('select i1 %s, float %s, float %s'%(g(1),g(2),g(3)))
                elif o=='pic':
                    k=('p',)+n[1:5]
                    if k not in got:
                        if 22000+J+n[1] not in mine: raise Cannot('picture %d is not at hand'%n[1])
                        t,s=mine[22000+J+n[1]]; a='%%dx.types.Handle %s, %%dx.types.Handle %s, float %s, float %s, float undef, float undef, i32 0, i32 0, i32 undef'%(t,s,g(2),g(3))
                        got[k]=put('call %%dx.types.ResRet.f32 @dx.op.sampleLevel.f32(i32 62, %s, float 0.000000e+00)'%a if level0 or n[4] else 'call %%dx.types.ResRet.f32 @dx.op.sample.f32(i32 60, %s, float undef)'%a)
                    r=put('extractvalue %%dx.types.ResRet.f32 %s, %d'%(got[k],n[5]))
                elif o=='cube':
                    k=('c',)+n[1:5]
                    if k not in got:
                        if 22100+J not in mine: raise Cannot('the six-sided picture is not at hand')
                        got[k]=put('call %%dx.types.ResRet.f32 @dx.op.sampleLevel.f32(i32 62, %%dx.types.Handle %s, %%dx.types.Handle %s, float %s, float %s, float %s, float undef, i32 undef, i32 undef, i32 undef, float %s)'%(*mine[22100+J],g(1),g(2),g(3),g(4)))
                    r=put('extractvalue %%dx.types.ResRet.f32 %s, %d'%(got[k],n[5]))
                got[j]=r; st.pop()
            return got[i]
        for k,v in res.items():
            for n in [n for n,(y,x,_) in reads.items() if y==21000+J+k and re.sub(r'^bitcast float (\S+) to i32$',r'\1',df.get(x,'')) in hd]:
                for e,l in ex.get(n,()): V[e]=val(v[l])
        b,i=where[end]; B[b][1][i]='\n'.join([B[b][1][i]]+out)
    for x in B: x[1]=[q for l in x[1] for q in l.split('\n')]
    return settle(B,V)
def write(B,first,nargs):
    N={}; c=nargs
    for x in B:
        N[x[0]]='%%%d'%c; c+=1
        for l in x[1]:
            m=DEF.match(l)
            if m: N[m[1]]='%%%d'%c; c+=1
    return [l for i,x in enumerate(B) for l in (([''] if i else [])+['  '+VAL.sub(lambda m:N.get(m[0],m[0]),l) for l in x[1]])]
NEED={'unary.f32':('float','(i32, float)','readnone'),'binary.f32':('float','(i32, float, float)','readnone'),'sample.f32':('%dx.types.ResRet.f32','(i32, %dx.types.Handle, %dx.types.Handle, float, float, float, float, i32, i32, i32, float)','readonly'),
    'sampleLevel.f32':('%dx.types.ResRet.f32','(i32, %dx.types.Handle, %dx.types.Handle, float, float, float, float, i32, i32, i32, float)','readonly')}
def prepare(t):
    L=[l for l in t.replace('\r','').split('\n')]; P=[]; i=0; lib=re.search(r'!\{!"lib", i32',t) is not None; n=0
    while i<len(L):
        l=L[i]
        if l.startswith('define '):
            j=i+1
            while L[j]!='}': j+=1
            na=len(re.findall(r'%\d+(?=[,)])',l)); B=ready(L[i+1:j],'%%%d'%na)
            if B is None: P+=[q for q in L[i:j+1] if q[:2]!='; ' or q.startswith('; <label>')]
            else: P+=[l,(B,na),'}']; n+=1
            i=j+1; continue
        if not l.startswith(';'): P.append(l)
        i+=1
    if not n: raise Cannot('no marks in this program')
    return P,lib
def text(T,rows):
    out=[]; lists={0:rows,HOLE:rows}
    for l in T[0]: out+=[l] if isinstance(l,str) else write(func(l[0],lists,T[1]),'%%%d'%l[1],l[1])
    s='\n'.join(out); calls=set(re.findall(r'@(?:[\w.$]+|"[^"]*")(?=\()',''.join(l for l in out if not l.startswith('declare')))); K=[]; have=set()
    for l in out:
        if l.startswith('declare '):
            f=re.search(r'@(?:[\w.$]+|"[^"]*")(?=\()',l)[0]
            if f not in calls: continue
            have.add(f)
        K.append(l)
    G={m[2].strip():m[1] for m in re.finditer(r'^attributes (#\d+) = \{([^}]*)\}',s,re.M)}; add=[]; at=[]
    for f,(r,a,w) in NEED.items():
        if '@dx.op.'+f in calls and '@dx.op.'+f not in have:
            g=next((v for k,v in G.items() if set(k.split())=={'nounwind',w}),None)
            if g is None: g='#%d'%(max([int(v[1:]) for v in G.values()]+[-1])+1); G['nounwind '+w]=g; at.append('attributes %s = { nounwind %s }'%(g,w))
            add.append('declare %s @dx.op.%s%s %s'%(r,f,a,g))
    p=next((i for i,l in enumerate(K) if l.startswith('attributes ') or l.startswith('!')),len(K)); K[p:p]=add+at; s='\n'.join(K)
    m=re.search(r'^!dx\.valver = !\{(!\d+)\}',s,re.M)
    if m: s=re.sub(r'^%s = !\{i32 1, i32 \d+\}'%re.escape(m[1]),'%s = !{i32 1, i32 6}'%m[1],s,flags=re.M)
    return s
_T={}
def special(code,rows):
    try:
        if code not in _T: _T.clear(); _T[code]=prepare(D.text(code))
        return D.code(text(_T[code],rows))
    except Cannot as x: return None,str(x)
CODES='E:/DemonsSouls/source/nexus_ue/clean/rules/jit_codes.bin'; CLEAN='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Clean/'; KIND=('','_water','_glass','_light','_sky')
def codes():
    import json,lzma
    b=open(CODES,'rb').read(); assert b[:4]==b'DSJC'; n=struct.unpack_from('<I',b,4)[0]; h=json.loads(b[8:8+n]); a=lzma.decompress(b[8+n:]); C=[]; o=0
    for m,k in h['codes']: C.append((m,a[o:o+k])); o+=k
    return C,h['machines']
def lists(f):
    b=open(f,'rb').read(); assert b[:4]==b'DSO2',f; N=struct.unpack_from('<I',b,4)[0]; o=8; L={}
    for _ in range(N): n=struct.unpack_from('<H',b,o)[0]; m=b[o+2:o+2+n].decode(); o+=2+n; p,k,r=struct.unpack_from('<BBH',b,o); o+=4; L[m]=(p,k,[struct.unpack_from('<4f',b,o+16*i) for i in range(r)]); o+=16*r
    return L
def worn(f):
    h=open(f,'rb'); q=h.read(24); assert q[:4]==b'DSR4',f; nk,nt,nm,_,_=struct.unpack_from('<5I',q,4); W=set()
    def wd(): return h.read(struct.unpack('<H',h.read(2))[0]).decode('latin1')
    for _ in range(nk): wd()
    for _ in range(nt): wd(); h.seek(32,1)
    for _ in range(nm):
        wd(); a=wd(); m=h.read(1)[0]
        for size in(4,4,16):
            for _ in range(struct.unpack('<H',h.read(2))[0]): wd(); h.seek(size,1)
        if a[:4]=='ops_': W.add((a,m))
    return W
def machine(p,k,m):
    cube=k&1; return 'M_ops%s%s%s%s%d%s'%(KIND[min(k>>1&7,4)],'_move' if k&16 else '','_cut' if m&1 else '','_cube' if cube else '',max(16,p) if cube else p,'_2s' if m&2 else '')
_J=None
def _start(): 
    global _J
    _J=(codes()[0],{})
    for f in sorted(os.listdir(CLEAN)):
        if f.endswith('.ops'): _J[1].update(lists(CLEAN+f))
def one(q):
    import zlib
    n,i,_=q; c,e=special(_J[0][i][1],_J[1][n][2]); return n,i,len(c) if c else 0,zlib.compress(c,6) if c else b'',e
def main():
    import time,collections; from multiprocessing import Pool
    t0=time.time(); C,M=codes(); L={}; W=set(); F=[f for f in sorted(os.listdir(CLEAN)) if f.endswith('.ops')]
    for f in F: L.update(lists(CLEAN+f)); W|=worn(CLEAN+f[:-4]+'.dsr')
    J=set(); no=collections.Counter()
    for n,m in W:
        if n not in L: no['list is missing']+=1; continue
        a=machine(*L[n][:2],m); a=a if a in M else a[:-3] if a[-3:]=='_2s' else a
        if a not in M: no['no byte code of '+a]+=1; continue
        for i,p in M[a]: J.add((n,i,a))
    J=sorted({(n,i):(n,i,a) for n,i,a in J}.values(),key=lambda q:(q[1],q[0])); jobs=int(os.environ.get('NP','0') or 0) or min(8,os.cpu_count() or 4); out=[]; bad=collections.Counter(); ex={}
    with Pool(min(jobs,16),initializer=_start) as P:
        for n,i,size,z,e in P.imap(one,J,chunksize=24):
            if e: k=e.split('\n')[0][:200]; bad[k]+=1; ex.setdefault(k,n)
            else: out.append((n,i,size,z))
    U=collections.defaultdict(list); o=0
    for k,(n,i,size,z) in enumerate(out): U[n].append((i,o,len(z),size)); o+=len(z)
    head=lambda base: b''.join(bytes.fromhex(m) for m,_ in C)+struct.pack('<I',len(U))+b''.join(struct.pack('<H',len(n))+n.encode()+struct.pack('<I',len(v))+b''.join(struct.pack('<IqII',i,base+a,b,c) for i,a,b,c in v) for n,v in sorted(U.items()))
    h=head(12+len(head(0))); f=globals().get('OUTFILE') or CLEAN+'Surfaces.dsj'
    with open(f+'.part','wb') as w: w.write(b'DSJ1'+struct.pack('<II',len(h),len(C))+h); [w.write(z) for _,_,_,z in out]
    os.replace(f+'.part',f)
    for k,v in no.items(): print('LEFT OUT finished programs of surfaces |',k,v)
    for k,v in bad.items(): print('LEFT OUT finished program | %d times: %s | e.g. %s'%(v,k,ex[k]))
    print('surfaces that are lists %d, lists %d, finished programs %d of %d, %.1f MB, %.0f s'%(len(W),len(U),len(out),len(J),(12+len(h)+o)/1e6,time.time()-t0))
if __name__=='__main__':
    try: main()
    except Exception as x:
        print('LEFT OUT the finished surface programs (the game is slower without them) | %s: %s'%(type(x).__name__,str(x).replace('\n',' ')[:300]))
