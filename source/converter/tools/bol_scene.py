import re,struct,os,collections,json
D='E:/DemonsSouls/data/'; W=D+'other/scripts/worlds/m02_00_00_00/'
ROOMS=[
    'm02_00_sec01_pit','m02_00_sec01_start',
    'm02_00_sec02_barracks',
    'm02_00_sec03_castlewall','m02_00_sec03_castlewallfront',
    'm02_00_sec04_chapel','m02_00_sec04_chapel_int',
    'm02_00_sec05_towerl','m02_00_sec05_towerl_int','m02_00_sec05_towerl_top',
    'm02_00_sec06_courtyard','m02_00_sec06_insidel','m02_00_sec06_insidel_village',
    'm02_00_sec07_alley','m02_00_sec07_arcade','m02_00_sec07_balls',
    'm02_00_sec08_resting',
    'm02_00_sec09_firebridge','m02_00_sec09_firetowers',
    'm02_00_sec10_towerr','m02_00_sec10_towerr_int','m02_00_sec10_towerr_top',
    'm02_00_sec11_phalanx',
    'm02_00_sec12_castlewallr','m02_00_sec12_city_vista','m02_00_sec12_city_vista_west',
    'm02_00_sec12_cliffvista','m02_00_sec12_restingtowers',
    'm02_00_sec13_vista',
]
T=bytes.fromhex('bbab82ad30'); S=bytes.fromhex('118e52280c'); MESH=bytes.fromhex('fae88582'); BARE=bytes.fromhex('c1a69458')
I12=(1,0,0,0,1,0,0,0,1,0,0,0)
def res(p,typ):
    q=p[2:].replace('/****/','/_cmn/'); return D+typ+'/'+q
def room(name):
    p=W+name+'/_cmn/'+name+'.cgpr'
    if not os.path.exists(p): p=W+'_cmn/'+name+'.cgpr'
    if not os.path.exists(p):
        print('  SKIP room (no cgpr)',name); return []
    b=open(p,'rb').read(); pos=[m.start() for m in re.finditer(re.escape(T),b)]+[len(b)]; out=[]; cur=None
    for h in re.finditer(re.escape(MESH),b[:pos[0]]):
        m=re.search(rb'\$/[ -~]*?\.cmdl',b[h.start():min(pos[0],h.start()+260)])
        if m and b[h.start()-9:h.start()]==b'\x08'+b'\0'*8: out.append((m.group(0).decode(),I12,(1,1,1),name,2))
    for a,e in zip(pos,pos[1:]):
        f=struct.unpack_from('<12f',b,a+5); sc=struct.unpack_from('<3f',b,a-12) if b[a-17:a-12]==S else (1,1,1)
        s=b[a+53:e]; k=s[9:13]
        if s[:6].hex()=='7de40d990100': k=s[15:19]
        if k==MESH:
            m=re.search(rb'\$/[ -~]*?\.cmdl',s); cur=m.group(0).decode() if m else None
            if cur: out.append((cur,f,sc,name,0))
        elif e-a<=100 and not re.search(rb'\$/',s):
            if cur: out.append((cur,f,sc,name,1))
        else: cur=None
        for h in re.finditer(re.escape(MESH),s):
            if s[h.start()-9:h.start()]!=b'\x08'+b'\0'*8: continue
            if h.start()<=15 and k==MESH: continue
            m=re.search(rb'\$/[ -~]*?\.cmdl',s[h.start():h.start()+260])
            if m: cur=m.group(0).decode(); out.append((cur,f,sc,name,2))
    return out
def model(path):
    b=open(path,'rb').read(); mats={}
    for m in re.finditer(rb'\$/[ -~]*?\.cmat',b):
        h=b.rfind(b'\x3b\x12\x9f\x82',0,m.start()+1)
        if h<0 or m.start()-h>8: continue
        for ln in range(1,100):
            if b[h-ln-1]==ln and all(32<=c<127 for c in b[h-ln:h]): mats[b[h-ln:h].decode()]=m.group(0).decode(); break
    meshes=[m.group(0).decode() for m in re.finditer(rb'\$/[ -~]*?\.cmsh',b)]
    g=[x for x in meshes if not re.search('shadow|collision|occluder|proxy',x.split('/')[-1])]
    return (g[0] if g else None),mats,meshes
if __name__=='__main__':
    inst=[]
    for r in ROOMS+['m02_00_00_00_everywhere']:
        o=room(r); inst+=o; print(r,len(o),'pieces,',len({x[0] for x in o}),'models')
    c=collections.Counter(x[0] for x in inst); miss=[]; mats=collections.Counter(); nomesh=[]
    for p,n in c.items():
        f=res(p,'models')
        if not os.path.exists(f): miss.append((p,n)); continue
        m,mt,_=model(f)
        if not m or not os.path.exists(res(m,'models')): nomesh.append((p,n,m)); continue
        for v in mt.values(): mats[v]+=1
    print('models',len(c),'pieces',len(inst),'missing',miss[:8],'no mesh',len(nomesh),nomesh[:8]); print('materials',len(mats))
