import sys,struct,json,re,math
import lt_dump as L, cgpr, fx2_prefab as P
HM={0x2593f57b:'Variable',0x55d8118d:'Broadcast'}
for h,n in HM.items(): L.N.setdefault(h,n)
_v=L.value
def names(b):
    c,=struct.unpack_from('<H',b,0); o=2; R=[]
    for _ in range(c):
        n=b[o]; s=b[o+1:o+1+n]
        if not n or len(s)<n or not all(32<=x<127 for x in s): return None
        R.append(s.decode()); o+=1+n
    return R,b[o:]
def seq(b):
    c,=struct.unpack_from('<H',b,0); o=2; R=[]
    if not 0<c<400: return None
    for _ in range(c):
        n,=struct.unpack_from('<H',b,o); o+=2; d={}
        if n>60: return None
        for _ in range(n):
            h,=struct.unpack_from('<I',b,o); z,p=cgpr.varint(b,o+4)
            if p+z>len(b): return None
            d[L.nm(h)]=L.value(b,p,p+z,3); o=p+z
        R.append(d)
    return R if o==len(b) else None
def value(b,o,e,depth=0):
    v=_v(b,o,e,depth)
    if isinstance(v,str) and v.startswith('hex:'):
        x=b[o:e]
        for f in(seq,):
            try: r=f(x)
            except Exception: r=None
            if r: return r
        try:
            r=names(x)
            if r and r[0]: return r[0] if not r[1] else [r[0],'rest:'+r[1].hex()]
        except Exception: pass
        return 'hex:'+x.hex()
    return v
L.value=value
def curve(h):
    b=bytes.fromhex(h[4:]); n,=struct.unpack_from('>I',b,0) if 0 else struct.unpack_from('<I',b,3); 
    if len(b)<7+24*n: return None
    return [[round(q,5) for q in struct.unpack_from('<6f',b,7+24*i)] for i in range(n)]
def ev(d):
    if not isinstance(d,dict): return d
    t=d.get('_t')
    if t=='#1f865589' or t=='#6bb9d212' or t=='#62b65945': return d.get('Value',d.get('#b6d5ab11',0.))
    if t=='#6cf465d4': return dict(color=d.get('Value'))
    if t=='#92a21dc1':
        k=curve(d['#a6d90da4']) if str(d.get('#a6d90da4','')).startswith('hex:') else None; i=d.get('Input'); R={'keys_t_value':[x[:2] for x in k] if k else None,'tangents_in_out':[x[2:] for x in k] if k else None}
        if isinstance(i,dict):
            if i.get('_t')=='#def729f1': R['input']='seconds since start'+('' if i.get('Scale',1)==1 else ' * %s'%i['Scale'])+('' if not i.get('Offset') else ' + %s'%i['Offset'])
            else: R['input']=ev(i)
        return R
    if t in('#4b3181f7','#2e49d23c','#c66c5139','#7ff0d30e') and 'Name' in d: return dict(variable=d['Name'])
    return {k:ev(v) if isinstance(v,dict) else [ev(x) for x in v] if isinstance(v,list) else v for k,v in d.items()}
def clean(d):
    if isinstance(d,dict):
        if '_t' in d:
            r=ev(d)
            if not isinstance(r,dict) or '_t' not in r: return r
            d=r
        return {k:clean(v) for k,v in d.items() if v!={} and k not in('ThinkBucket','#267f9fdc') and not(isinstance(v,dict) and set(v)=={'_t'})}
    if isinstance(d,list): return [clean(x) for x in d]
    return d
def dump(p): return [(i,n,fl,par,[round(float(v),5) for v in (t.flatten() if hasattr(t,'flatten') else t)] if t is not None else None,[float(x) for x in s] if s is not None else None,[(c[0],c[1],clean(c[2])) for c in C if c[1]!='BaseGameProperties']) for i,n,fl,par,t,s,C in P.dump(P.path(p))]
if __name__=='__main__':
    rx=sys.argv[2] if len(sys.argv)>2 else '.'; N=int(sys.argv[3]) if len(sys.argv)>3 else 700; sub=set()
    for i,n,fl,par,t,s,C in dump(sys.argv[1]):
        js=json.dumps(C,ensure_ascii=False)
        if not(re.search(rx,n+js) or par in sub): continue
        sub.add(i); print('##',i,n,'par',par,t and t[9:],'' if not s or all(abs(x-1)<1e-3 for x in s) else s)
        for a,b,d in C: print('    ',b,json.dumps(d,ensure_ascii=False)[:N].replace('"',''))
