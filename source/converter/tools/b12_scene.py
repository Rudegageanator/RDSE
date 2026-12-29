import sys,os,re,json,struct,hashlib,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bol_scene as S, bol_convert as C, cmsh, brk_props as P
from leave import thing
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; BOL=R+'export_bol/'; OUT=R+'export_b12/'
W2=D+'other/scripts/worlds/m02_00_00_00/'; W1=D+'other/scripts/worlds/m02_01_00_00/'
ROOMS=['m02_01_sec01_greet','m02_01_sec01_greet_shared',
 'm02_01_sec02_bridge01','m02_01_sec02_bridge01_int','m02_01_sec02_bridge01_shared','m02_01_sec02_bridge01_int_shared',
 'm02_01_sec03_bridge02','m02_01_sec03_bridge02_int','m02_01_sec03_bridge02_shared','m02_01_sec03_bridge02_int_shared',
 'm02_01_sec04_bridge03','m02_01_sec04_bridge03_int','m02_01_sec04_bridge03_shared','m02_01_sec04_bridge03_int_shared',
 'm02_01_sec05_battlements','m02_01_sec05_dungeon','m02_01_sec05_gatehouse','m02_01_sec05_gatehousehall',
 'm02_01_sec06_towerknight','m02_01_sec07_vista','m02_01_city3_vista','m02_01_splitmountain_vista','m02_01_00_00_everywhere']
LOW=['m02_01_sec01_greet_low','m02_01_sec02_bridge01_low','m02_01_sec02_bridge01_int_low','m02_01_sec03_bridge02_low','m02_01_sec03_bridge02_int_low','m02_01_sec04_bridge03_low','m02_01_sec04_bridge03_int_low','m02_01_sec05_gatehouse_low']
COL='m02_01_part01_collision'
def low():
    import ctypes
    k=ctypes.windll.kernel32; k.GetCurrentProcess.restype=ctypes.c_void_p; k.SetPriorityClass.argtypes=[ctypes.c_void_p,ctypes.c_uint32]; return bool(k.SetPriorityClass(k.GetCurrentProcess(),0x40))
os.environ.setdefault('OPENBLAS_NUM_THREADS','2'); low()
def world(w): S.W=w
TAG=b'\x02\x00\x80O\xd5\xcb'
def vint(b,o):
    n=sh=0
    while True:
        c=b[o]; n|=(c&127)<<sh; sh+=7; o+=1
        if c<128: return o,n
def model(f):
    g,m,al=S.model(f); b=open(f,'rb').read()
    for x in re.finditer(re.escape(TAG),b):
        o,_=vint(b,x.end()); o,n=vint(b,o); k=b[o:o+n]; c=re.match(rb'[^$]{0,12}(\$/[ -~]*?\.cmat)',b[o+n:o+n+300],re.S)
        if c and all(32<=y<127 for y in k): m[k.decode()]=c.group(1).decode()
    return g,m,al
def mesh(gf):
    try: return cmsh.read(gf),gf
    except (ValueError,OSError,struct.error) as e:
        alt=re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',gf)
        if alt!=gf and os.path.exists(alt): return cmsh.read(alt),alt
        raise
def suf(p): return re.sub(r'_[0-9a-f]{8}$','',p.split('/')[-1][:-5]).split('_')[-1]
def names11():
    s=json.load(open(BOL+'scene.json')); ma={d['cmat']:q for q,d in s['mats'].items()}; tx={v:k for k,v in s['tex'].items()}; have={i['m'] for i in s['inst']}
    world(W2); L=[]; gn={}; me={}
    for r in S.ROOMS+['m02_00_00_00_everywhere']:
        with thing(r): L+=C.objlist_room(r)
    for p in dict.fromkeys(x[0] for x in L if x[0]):
        f=S.res(p,'models')
        if not os.path.exists(f): continue
        g,_,al=S.model(f); g=g or (al[0] if al and 'collision' in p else None)
        if not g or not os.path.exists(S.res(g,'models')): continue
        me[p]=C.uniq(p,gn)
    me={p:k for p,k in me.items() if k in have or os.path.exists(BOL+'mesh/'+k+'.glb')}; miss=have-set(me.values()); assert not miss,('1-1 names not rebuilt',sorted(miss)[:9]); return me,ma,tx,s
def rooms(L):
    I=[];LI=[];DE=[];FX=[]
    for r in L:
        with thing(r): I+=C.objlist_room(r); a,b,c=C.others(r); LI+=a; DE+=b; FX+=c
    return I,LI,DE,FX
