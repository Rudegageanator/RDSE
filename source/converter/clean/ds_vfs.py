import sys,os,re,builtins,runpy,io,shutil,types
from subprocess import Popen as Popen0
HERE=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'; ROOT=os.path.dirname(HERE.rstrip('/')).replace('\\','/')+'/'
NX='e:/demonssouls/source/nexus_ue/'; NXR=ROOT.lower(); DATA='e:/demonssouls/data/'; WS='e:/demonssouls/'
TYPES={'animations','collision','effects','lighting','maps','materials','models','other','scripts','shaders','sound','text','textures','videos'}
TOOLS=os.environ.get('DS_TOOLS','')
seen={}; CWD='E:/DemonsSouls/source/nexus_ue/'; G=W=''; TRACE=False
_open,_exists,_isfile,_isdir,_stat,_scan,_no,_rep,_ren,_rem,_abs=builtins.open,os.path.exists,os.path.isfile,os.path.isdir,os.stat,os.scandir,None,os.replace,os.rename,os.remove,os.path.abspath
_md=os.mkdir
def _mk(p,mode=0o777,exist_ok=False):
    p=_abs(p); up=os.path.dirname(p)
    if _isdir(p):
        if exist_ok: return
        raise FileExistsError(17,'File exists',p)
    if up!=p and not _isdir(up): _mk(up,mode,True)
    try: _md(p)
    except FileExistsError:
        if not exist_ok: raise
def norm(p):
    p=os.fspath(p)
    if not os.path.isabs(p): p=CWD+p
    return _abs(p).replace('\\','/')
def note(k,p):
    if (k,p) not in seen: seen[k,p]=1
VOICE=re.compile(r'(sound/streams/(?:02_dialogue|06_cutscene_vo)/)en(?=/|$)',re.I); TONGUES=('la','es','fr','de','it','br','jp'); WORDS=(('.en-gb.',('.en.',)),('.en.',('.en-gb.',)),('/msg/uk_english',('/msg/na_english','/msg/asia_english'))); spoken={}
def there(r): return _exists(G+r) and not(NOT and NOT.search(r))
def voice(d):
    if d not in spoken:
        full=lambda t: _isdir(G+d+t) and not(NOT and NOT.search(d+t+'/')) and any(True for _ in _scan(G+d+t))
        spoken[d]=next((t for t in('en',)+TONGUES if full(t)),'en')
    return spoken[d]
def edition(r):
    m=VOICE.match(r)
    if m: return m[1]+voice(m[1])+r[m.end():]
    l=r.lower()
    for a,B in WORDS:
        i=l.find(a)
        if i>=0 and not there(r):
            for b in B:
                x=r[:i]+b+r[i+len(a):]
                if there(x): return x
    return r
def places(p):
    if isinstance(p,(int,bytes)): return None
    q=norm(p); l=q.lower(); l2=l+'/'
    if l2.startswith(DATA):
        r=q[len(DATA):]; t,_,rest=r.partition('/')
        if t.lower()=='textures_dds': return [('W',W+'textures_dds/'+rest)]+([('R',q)] if TRACE else [('T',G+(rest[:-4]+'.ctxr' if l.endswith('.dds') else rest))])
        return [('G',G+edition(rest if t.lower() in TYPES else r))]
    nxp=NX if l2.startswith(NX) else (NXR if l2.startswith(NXR) else '')
    if nxp:
        r=q[len(nxp):]
        m=re.match(r'out/next/(live|links)/src/',r)
        if m: r='NexusUE/'+r[m.end():]
        if r.lower().startswith('clean/rules/'): return [('S',(TOOLS+'rules/' if TOOLS else HERE+'rules/')+r[12:])]
        if re.fullmatch(r'clean/[a-z0-9_]+\.json',r.lower()): return [('S',HERE+r[6:])]
        if r.lower().startswith('tools/'): return [('S',(TOOLS or HERE+'../tools/')+r[6:])]
        if l.endswith('.py') and r.lower().startswith('out/') and r.count('/')==1: return [('S',(TOOLS or HERE+'../out/')+r[4:])]
        o=os.environ.get('DS_PATCH')
        if o and r.lower().startswith('nexusue/content/'):
            t=r[16:]; x=o+t[3:] if t.lower().startswith('ds/') else os.path.dirname(o.rstrip('/'))+'/'+t
            return [('W',W+r),('W',x),('R',q)]
        if BASE: return [('W',W+r),('W',BASE+r),('R',q)]
        if l.endswith('.py') and r.lower().startswith('out/'): return [('W',W+r),('S',HERE+'../out/'+r[4:]),('R',q)]
        return [('W',W+r),('R',q)]
    if l2.startswith(WS): return [('W',W+'_ws/'+q[len(WS):]),('R',q)]
    return None
def find(p,what=None,quiet=False):
    L=places(p)
    if L is None: return p
    for k,x in L:
        if k=='R' and not TRACE:
            if what!='probe' and _exists(x): note('D',x)
            continue
        if NOT and k in 'GT' and NOT.search(x[len(G):]): continue
        if _exists(x):
            if not quiet and what!='probe': note('G' if k=='T' else k,x)
            if k in 'GT' and what!='probe':
                last.append(x)
                if CUT and CUT.search(x[len(G):]) and _isfile(x): x=half(x)
            if k=='T' and what!='probe' and _isfile(x): return picture(x,L[0][1])
            return x
    return None
last=[]
BASE=os.environ.get('DS_BASE','')
NOT=re.compile(os.environ['DS_HIDE'],re.I) if os.environ.get('DS_HIDE') else None
CUT=re.compile(os.environ['DS_HURT'],re.I) if os.environ.get('DS_HURT') else None
def half(x):
    t=W+'_hurt/'+x[len(G):]
    if not _exists(t):
        _mk(os.path.dirname(t),exist_ok=True); n=_stat(x).st_size//2
        with _open(x,'rb') as a,_open(t+'.%d'%os.getpid(),'wb') as b: b.write(a.read(n))
        _rep(t+'.%d'%os.getpid(),t)
    last[-1]=t; return t
def patient(f,*a,**k):
    import time
    for i in range(90):
        try: return f(*a,**k)
        except PermissionError:
            if i==89: raise
            time.sleep(min(.05*(i+1),.4))
def rep(s,t): return patient(_rep,s,t)
def blind(*mine):
    import importlib._bootstrap_external as be
    low=lambda p: _abs(os.fspath(p)).replace('\\','/').rstrip('/').lower()+'/'; bad=[WS]+[low(x) for x in os.environ.get('DS_BLIND','').split(';') if x]; ok=[low(x) for x in (ROOT,*mine) if x]
    if any(ok[0].startswith(b) for b in bad[:1]): return
    def shut(p):
        try: q=low(p if not isinstance(p,bytes) else p.decode('mbcs','replace'))
        except (TypeError,ValueError): return False
        return any(q.startswith(b) for b in bad) and not any(q.startswith(o) for o in ok)
    def leak(p):
        note('X',str(p).replace('\\','/'))
        if W and not getattr(leak,'busy',0):
            leak.busy=1
            try:
                with _open(W+'_log/_leaks.txt','a',encoding='utf8') as f: f.write('%s | %s\n'%(' '.join(sys.argv[:2]),str(p).replace('\\','/')))
            except OSError: pass
            leak.busy=0
    def hook(ev,a):
        if ev in('open','os.listdir','os.scandir','ctypes.dlopen') and a and isinstance(a[0],(str,bytes,os.PathLike)) and shut(a[0]): leak(a[0]); raise FileNotFoundError(2,'No such file or directory (outside the converter)',str(a[0]))
    old=be._path_stat
    def st(p):
        if p and shut(p): raise FileNotFoundError(2,'No such file or directory',str(p))
        return old(p)
    be._path_stat=st; sys.addaudithook(hook); sys.path[:]=[x for x in sys.path if not(x and shut(x))]; sys.path_importer_cache.clear()
def pictures(jobs):
    exe=next((x for x in (os.path.dirname(sys.executable)+'/ds_dds.exe',HERE+'ds_dds.exe',HERE+'native/ds_dds.exe') if _exists(x)),None)
    if not exe: raise FileNotFoundError('ds_dds.exe is missing')
    t='%s_%d'%(W+'_pic',os.getpid())
    for _,o in jobs: _mk(os.path.dirname(o),exist_ok=True)
    with _open(t,'w',encoding='utf8') as f: f.write(''.join('%s|%s.%d\n'%(c[len(G):],o,os.getpid()) for c,o in jobs))
    r=Popen0([exe,G,t],stdout=-1,text=True,encoding='utf8',errors='replace').communicate()[0]; _rem(t)
    for c,o in jobs:
        q=o+'.%d'%os.getpid()
        if not _exists(q): continue
        if _exists(o): _rem(q)
        else: rep(q,o)
    return r
def picture(c,o):
    if not _exists(o): r=pictures([(c,o)])
    if not _exists(o): raise OSError('picture not read: '+c+' '+r[:200])
    return o
def lost(p): raise FileNotFoundError(2,'No such file or directory',str(p))
def wpath(p):
    L=places(p)
    if L is None: return p
    k,x=L[0]
    if k in 'GS': raise PermissionError(13,'the game folder is only read',str(p))
    _mk(os.path.dirname(x),exist_ok=True); note('O',x); return x
def open_(f,mode='r',*a,**k):
    if isinstance(f,int): return _open(f,mode,*a,**k)
    if any(c in mode for c in 'wax+'):
        if places(f) and ('a' in mode or '+' in mode):
            t=wpath(f); s=find(f,quiet=True)
            if s and s!=t and 'w' not in mode: shutil_copy(s,t)
            return patient(_open,t,mode,*a,**k)
        return patient(_open,wpath(f),mode,*a,**k)
    x=find(f)
    if x is None: lost(f)
    return _open(x,mode,*a,**k)
def shutil_copy(s,t):
    with _open(s,'rb') as a,_open(t,'wb') as b:
        while True:
            q=a.read(1<<22)
            if not q: break
            b.write(q)
class Entry:
    def __init__(e,n,path,d): e.name,e.path,e._d=n,path,d
    def is_dir(e,**k): return e._d.is_dir()
    def is_file(e,**k): return e._d.is_file()
    def is_symlink(e): return False
    def is_junction(e): return False
    def stat(e,**k): return e._d.stat()
    def __fspath__(e): return e.path
class Scan(list):
    def __enter__(s): return s
    def __exit__(s,*a): return False
    def close(s): pass
    def __next__(s): return s.pop(0) if s else (_ for _ in ()).throw(StopIteration)
class Other:
    def is_dir(e): return True
    def is_file(e): return False
    def stat(e): return _stat(G)
HIDE=re.compile(r'm0(2_0[123]|3|4|5|6|7)' if os.environ.get('DS_ALLWORLDS')!='1' else r'(?!)')
def scandir(p='.'):
    L=places(p)
    if L is None: return _scan(p)
    o={}; hit=False
    if not TRACE and norm(p).lower()+'/'==DATA: return Scan([Entry('other',os.path.join(os.fspath(p),'other'),Other())])
    rooms=not TRACE and norm(p).lower().endswith('/worlds')
    for k,x in L:
        if k=='R' and not TRACE:
            if _isdir(x): note('D',x+'/')
            continue
        if not _isdir(x): continue
        hit=True; note(k,x+'/')
        with _scan(x) as it:
            for e in it:
                n=e.name
                if n=='!cookedshaders' or rooms and HIDE.match(n): continue
                if NOT and k in 'GT' and NOT.search((x.rstrip('/')+'/'+n)[len(G):]): continue
                if k=='G' and x[len(G):].rstrip('/').lower() in('sound/streams/02_dialogue','sound/streams/06_cutscene_vo') and (v:=voice(x[len(G):].rstrip('/')+'/'))!='en':
                    if n=='en': continue
                    if n==v: n='en'
                if k=='T' and not e.is_dir():
                    if not n.endswith('.ctxr'): continue
                    n=n[:-5]+'.dds'
                o.setdefault(n.lower(),Entry(n,os.path.join(os.fspath(p),n),e))
    if not hit: lost(p)
    return Scan(o[k] for k in sorted(o))
def listdir(p='.'):
    if places(p) is None: return _listdir(p)
    return [e.name for e in scandir(p)]
_listdir=os.listdir
def pr(fn,no):
    def f(p,*a,**k):
        try: x=find(p,'probe')
        except (TypeError,ValueError): return no
        return no if x is None else fn(x,*a,**k)
    return f
def stat(p,*a,**k):
    if isinstance(p,int): return _stat(p,*a,**k)
    x=find(p,'probe')
    if x is None: lost(p)
    return _stat(x,*a,**k)
def install():
    builtins.open=io.open=open_; os.path.exists=os.path.lexists=pr(_exists,False); os.path.isfile=pr(_isfile,False); os.path.isdir=pr(_isdir,False); os.stat=os.lstat=stat; os.scandir=scandir; os.listdir=listdir
    def cd(p):
        global CWD
        if places(p): CWD=norm(p).rstrip('/')+'/'
        else: _cd(p)
    _cd=os.chdir; os.chdir=cd; os.getcwd=lambda: CWD.rstrip('/'); os.path.abspath=lambda p: os.path.normpath(os.path.join(CWD,os.fspath(p)))
    import importlib.util as iu; sf=iu.spec_from_file_location
    def where(name,location=None,*a,**k):
        if isinstance(location,(str,os.PathLike)): location=find(location,quiet=True) or location
        return sf(name,location,*a,**k)
    iu.spec_from_file_location=where
    io.open_code=lambda p: open_(p,'rb')
    import glob
    def escaped(g,type_=list):
        def f(p,*a,**k):
            q=os.fspath(p) if not isinstance(p,bytes) else p
            if isinstance(q,str):
                n=q.replace('\\','/')
                for b in(G,W):
                    e=glob.escape(b) if b else ''
                    if e!=b and n.lower().startswith(e.lower()): n=b+n[len(e):]
                    if b and n.lower().startswith(b.lower()) and glob.has_magic(b) and not k.get('root_dir'): return type_([b+x for x in g(n[len(b):],*a,**{**k,'root_dir':b})])
            return g(p,*a,**k)
        return f
    glob.glob,glob.iglob=escaped(glob.glob),escaped(glob.iglob,iter)
    os.path.getsize=lambda p: stat(p).st_size; os.path.getmtime=lambda p: stat(p).st_mtime
    def mk(p,mode=0o777,exist_ok=False):
        L=places(p); return _mk(p if L is None else L[0][1],mode,exist_ok or L is not None)
    os.makedirs=mk; os.mkdir=lambda p,mode=0o777,**k: mk(p)
    def mv(a,b,**k):
        s=find(a); t=wpath(b)
        if s is None: lost(a)
        if places(a) and s!=places(a)[0][1]: shutil_copy(s,t)
        else: rep(s,t)
    os.replace=os.rename=mv; shutil.move=lambda a,b,**k: mv(a,b)
    def rm(p,**k):
        L=places(p); x=p if L is None else L[0][1]
        if L is None or _exists(x): patient(_rem,x)
    os.remove=os.unlink=rm
    _rmdir=os.rmdir
    def rmdir(p,*x,**k):
        L=places(p)
        if L is None: return _rmdir(p,*x,**k)
        for kind,d in L:
            if kind=='W': return _rmdir(d)
        lost(p)
    os.rmdir=rmdir
    def cp(a,b,**k):
        s=find(a)
        if s is None: lost(a)
        if os.path.isdir(b): b=os.path.join(b,os.path.basename(a))
        t=wpath(b); shutil_copy(s,t); return b
    shutil.copy=shutil.copy2=shutil.copyfile=cp
    def ln(a,b,**k):
        if not os.path.exists(b): cp(a,b)
    os.link=os.symlink=ln
    try:
        import numpy as np; ff,mm,ld=np.fromfile,np.memmap,np.load
        def rd(fn):
            def f(p,*a,**k):
                if isinstance(p,(str,os.PathLike)):
                    x=find(p)
                    if x is None: lost(p)
                    p=x
                return fn(p,*a,**k)
            return f
        np.fromfile=rd(ff); np.load=rd(ld)
        def mem(p,dt=np.uint8,mode='r+',*a,**k): return mm(wpath(p) if 'w' in mode else find(p) if isinstance(p,(str,os.PathLike)) else p,dt,mode,*a,**k)
        np.memmap=mem
    except ImportError: pass
    import ctypes; cd=ctypes.CDLL
    class CDLL(cd):
        def __init__(s,name=None,*a,**k):
            if name and str(name).replace('\\','/').endswith('at9/at9.dll'): name=next((x for x in (os.path.dirname(sys.executable)+'/at9.dll',HERE+'native/at9.dll',HERE+'../at9/at9.dll') if _exists(x)),name)
            super().__init__(name,*a,**k)
    ctypes.CDLL=CDLL
    if os.environ.get('DS_NOPIC'):
        try:
            from PIL import Image
            small=Image.Image.save
            def save(s,f,*a,**k):
                if isinstance(f,(str,os.PathLike)):
                    with open_(f,'wb') as q: small(Image.new('L',s.size),q,format='PNG',compress_level=1)
            Image.Image.save=save
        except ImportError: pass
def child(d):
    global G,W,TRACE,CWD
    fast(); G,W,TRACE,CWD=d['G'],d['W'],d['TRACE'],d['CWD']; sys.path[:0]=[p for p in d['path'] if p not in sys.path]
    try: import numpy
    except ImportError: pass
    blind(G,W,os.path.dirname(sys.executable)); install(); sys.argv=list(d['argv'])
def many(tool,argv):
    import json,multiprocessing.spawn as sp
    os.environ['DS_CHILD']=json.dumps(dict(G=G,W=W,TRACE=TRACE,CWD=CWD,tool=tool,argv=[tool+'.py']+argv,path=[HERE,HERE+'../tools',HERE+'../out',HERE+'../out/gi'])); old=sp.get_preparation_data
    def prep(n):
        d=old(n); d.pop('init_main_from_path',None); d['init_main_from_name']='ds_vfs_child'; d.pop('dir',None); d['sys_path']=[HERE,HERE+'../tools',HERE+'../out',HERE+'../out/gi']+d.get('sys_path',[]); return d
    sp.get_preparation_data=prep
def fast():
    try:
        import ctypes
        k=ctypes.windll.kernel32; k.SetProcessInformation.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_void_p,ctypes.c_ulong]; k.GetCurrentProcess.restype=ctypes.c_void_p; return bool(k.SetProcessInformation(k.GetCurrentProcess(),4,(ctypes.c_ulong*3)(1,1,0),12))
    except Exception: return False
class NoProcess(OSError): pass
def closed_door():
    import subprocess,multiprocessing,concurrent.futures as cf
    def no(*a,**k): note('P',str(a[0] if a else k)[:200]); raise NoProcess('a tool wanted to start a program: %s'%str(a[0] if a else k)[:120])
    subprocess.run=subprocess.call=subprocess.check_call=subprocess.check_output=os.system=no
    class Popen(subprocess.Popen):
        def __init__(s,*a,**k): no(*a,**k)
    subprocess.Popen=Popen
    class Now:
        def __init__(s,n=None,initializer=None,initargs=(),*a,**k):
            if initializer: initializer(*initargs)
        def __enter__(s): return s
        def __exit__(s,*a): return False
        def map(s,f,x,*a,**k): return [f(q) for q in x]
        def starmap(s,f,x,*a,**k): return [f(*q) for q in x]
        def imap(s,f,x,*a,**k): return (f(q) for q in x)
        imap_unordered=imap
        def close(s): pass
        join=terminate=close
    multiprocessing.Pool=Now
def run(game,work,mode,log,tool,argv):
    global G,W,TRACE,CWD
    fast(); CWD=os.environ.get('DS_CWD',CWD)
    G=_abs(game).replace('\\','/').rstrip('/')+'/'; W=_abs(work).replace('\\','/').rstrip('/')+'/'; TRACE=mode=='trace'; _mk(W,exist_ok=True)
    try: import numpy
    except ImportError: pass
    blind(G,W,os.path.dirname(sys.executable)); install(); many(tool,argv) if os.environ.get('DS_MANY') else closed_door(); sys.argv=[tool+'.py']+argv
    try: runpy.run_module(tool,run_name='__main__',alter_sys=True)
    finally:
        for x in list(sys.modules.values()):
            f=getattr(x,'__file__',None)
            if f and 'nexus_ue' in f.replace('\\','/').lower(): note('M',_abs(f).replace('\\','/'))
        with _open(log,'w',encoding='utf8') as f: f.write('\n'.join('%s %s'%k for k in seen))
if __name__=='__main__':
    sys.stdout.reconfigure(encoding='utf8',errors='replace'); sys.stderr.reconfigure(encoding='utf8',errors='replace')
    p=sys.argv
    if not _isfile(HERE.rstrip('/')): sys.path[:0]=[HERE,HERE+'../tools',HERE+'../out',HERE+'../out/next/links',HERE+'../out/gi']
    m=types.ModuleType('ds_vfs'); m.__dict__.update(globals()); sys.modules['ds_vfs']=m; run(p[1],p[2],p[3],p[4],p[5],p[6:])
