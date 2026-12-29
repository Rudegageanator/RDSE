import os,sys,struct,errno
DATA='e:/demonssouls/data/'
class _V:
    def __init__(s,g): s.__dict__['g']=g
    def __getattr__(s,k): return s.g[k]
def _vfs():
    v=sys.modules.get('ds_vfs'); g=v.places.__globals__ if v is not None else None; return _V(g) if g and g.get('G') else None
def _own(f):
    v=_vfs(); f=f.replace('\\','/'); i=f.find('/_hurt/'); return v.G+f[i+7:] if v and i>=0 else f
def _raw(f,n=None,end=0):
    v=_vfs(); o=v._open if v else open
    with o(f,'rb') as h:
        if end: h.seek(max(0,os.fstat(h.fileno()).st_size-end))
        return h.read() if n is None else h.read(n)
def _size(f): v=_vfs(); return (v._stat if v else os.stat)(f).st_size
def of_game(p):
    if not isinstance(p,(str,os.PathLike)): return None
    v=_vfs(); q=_own(os.fspath(p))
    if v:
        if q.lower().startswith(v.G.lower()): return q[len(v.G):]
        try: L=v.places(q)
        except (TypeError,ValueError): L=None
        for k,x in L or ():
            if k in('G','T'): return x[len(v.G):]
        return None
    a=os.path.abspath(q).replace('\\','/'); return a[len(DATA):] if a.lower().startswith(DATA) else None
_kin={}
def _neighbours(f):
    f=_own(f); e='.'+f.rsplit('.',1)[-1].lower(); d=os.path.dirname(f); k=(d,e)
    if k in _kin: return [x for x in _kin[k] if x!=f]
    v=_vfs(); scan=v._scan if v else os.scandir; o=[]; seen=set(); top=(v.G if v else DATA).rstrip('/').lower(); left=[400]
    def look(a,deep):
        if a in seen or len(o)>13 or left[0]<0: return
        seen.add(a); left[0]-=1; sub=[]
        try:
            with scan(a) as it:
                for x in it:
                    if x.name.lower().endswith(e) and x.is_file(): o.append(a+'/'+x.name)
                    elif deep and x.is_dir(): sub.append(a+'/'+x.name)
                    if len(o)>13: return
        except OSError: return
        for s in sub: look(s,deep-1)
    look(d,0); a=d
    while len(o)<13 and len(a)>len(top): a=os.path.dirname(a); look(a,3)
    _kin[k]=o; return [x for x in o if x!=f]
def _zeros(b): return len(b)-len(b.rstrip(b'\0'))
def hurt(f):
    try: n=_size(f); a=_raw(f,64); z=_raw(f,None,1<<16)
    except OSError as x: return 'cannot be read (%s)'%(x.strerror or x)
    if not n: return 'is empty'
    if not z.strip(b'\0'): return 'ends in zeros only' if a.strip(b'\0') else 'holds zeros only'
    K=[]
    for x in _neighbours(f)[:12]:
        try: K.append((_size(x),_raw(x,64),_zeros(_raw(x,None,1<<16))))
        except OSError: pass
    K=[k for k in K if k[0]]
    if len(K)<5: return ''
    m={k[1][:4] for k in K}
    if len(m)==1 and a[:4] not in m: return 'begins like no other of its kind'
    if len({k[0] for k in K})>3:
        for at in range(0,64,4):
            q={k[0]-struct.unpack_from('<I',k[1],at)[0] if len(k[1])>=at+4 else None for k in K}
            if len(q)==1 and None not in q and (len(a)<at+4 or n-struct.unpack_from('<I',a,at)[0]!=min(q)): return 'is not as long as it says'
    if _zeros(z)>4096 and _zeros(z)>4*max(k[2] for k in K): return 'ends in zeros'
    return ''
def short(e):
    return isinstance(e,(struct.error,EOFError)) or isinstance(e,ValueError) and any(q in str(e) for q in('buffer is smaller','buffer size must be','cannot reshape array','offset must be non-negative'))
def why(e,files=()):
    seen=set()
    while e is not None and id(e) not in seen:
        seen.add(id(e))
        if isinstance(e,OSError):
            g=of_game(e.filename) if e.filename else None
            if g is None and str(e).startswith('picture not read: '): g=of_game(str(e)[18:].split('.ctxr')[0]+'.ctxr')
            if g: return g,'is not there' if isinstance(e,FileNotFoundError) else 'cannot be read (%s)'%(e.strerror or str(e)[:60])
            if e.errno in(errno.EIO,) or getattr(e,'winerror',0) in(23,1117,1392,1006):
                if files: return of_game(files[-1]) or files[-1],'cannot be read (%s)'%e.strerror
        elif not isinstance(e,(MemoryError,KeyboardInterrupt,SystemExit)):
            for f in dict.fromkeys(reversed(files)):
                w=hurt(f)
                if w: return of_game(f) or f,w
            if short(e) and files: return of_game(files[-1]) or files[-1],'seems to end too early (%s)'%str(e)[:60]
        e=e.__cause__ or e.__context__
    return None
LEFT=[]; _said=set()
def _say(w,name):
    if w[0] not in _said: _said.add(w[0]); print('LEFT OUT %s %s | %s'%(w[0],w[1],str(name)[:120]),flush=True)
class thing:
    def __init__(s,name='',undo=None): s.name=name; s.undo=undo; s.left=False; s.reason=''
    def __enter__(s):
        v=_vfs(); s.n=len(v.last) if v else 0; return s
    def __exit__(s,t,e,tb):
        if e is None or not isinstance(e,Exception): return False
        v=_vfs(); w=why(e,v.last[s.n:] if v else ())
        if not w: return False
        s.left=True; s.reason='%s %s'%w; LEFT.append((w[0],w[1],str(s.name))); _say(w,s.name)
        if s.undo: s.undo()
        return True
def there(L,what,folder=''):
    L=list(L)
    if L: return L[0]
    raise FileNotFoundError(2,'No such file or directory',what if of_game(what) else 'E:/DemonsSouls/data/'+(folder+what))
def note(e,name=''):
    v=_vfs(); w=why(e,v.last[-40:] if v else ())
    if w: LEFT.append((w[0],w[1],str(name))); _say(w,name)
    return bool(w)
def bad(f,what):
    return OSError(errno.EIO,what,f)
def parser(fn):
    import functools
    @functools.wraps(fn)
    def f(p,*a,**k):
        try: return fn(p,*a,**k)
        except (struct.error,IndexError,ValueError,KeyError,OverflowError) as e:
            if of_game(p) is None: raise
            raise bad(p,'not understood: %s'%repr(e)[:70]) from e
    return f
