import re,struct,os,collections,json
D='E:/DemonsSouls/data/'; W0=D+'other/scripts/worlds/m08_00_00_00/'; W1=D+'other/scripts/worlds/m08_01_00_00/'
ROOMS=[
    'm08_00_bridge','m08_00_courtyard','m08_00_interior',
    'm08_00_interior_shared','m08_00_sewers','m08_00_void',
    'm08_00_vista_building_01','m08_00_vista_building_02',
    'm08_00_vista_building_03','m08_00_vista_building_05',
    'm08_00_vista_ruin_03',
    'm08_00_vista_trees_01','m08_00_vista_trees_02','m08_00_vista_trees_03',
    'm08_01_sec01_knights','m08_01_sec02_kitchen',
    'm08_01_sec03_grandehall','m08_01_sec04_vanguard',
]
WDIRS={
    'm08_00_bridge':W0,'m08_00_courtyard':W0,'m08_00_interior':W0,
    'm08_00_interior_shared':W0,'m08_00_sewers':W0,'m08_00_void':W0,
    'm08_00_vista_building_01':W0,'m08_00_vista_building_02':W0,
    'm08_00_vista_building_03':W0,'m08_00_vista_building_05':W0,
    'm08_00_vista_ruin_03':W0,
    'm08_00_vista_trees_01':W0,'m08_00_vista_trees_02':W0,'m08_00_vista_trees_03':W0,
    'm08_01_sec01_knights':W1,'m08_01_sec02_kitchen':W1,
    'm08_01_sec03_grandehall':W1,'m08_01_sec04_vanguard':W1,
}
W=W0
T=bytes.fromhex('bbab82ad30'); S=bytes.fromhex('118e52280c'); MESH=bytes.fromhex('fae88582'); BARE=bytes.fromhex('c1a69458')
I12=(1,0,0,0,1,0,0,0,1,0,0,0)
def res(p,typ):
    q=p[2:].replace('/****/','/_cmn/'); return D+typ+'/'+q
def model(path):
    b=open(path,'rb').read(); mats={}
    for m in re.finditer(rb'\$/[ -~]*?\.cmat',b):
        h=b.rfind(b'\x3b\x12\x9f\x82',0,m.start()+1)
        if h<0 or m.start()-h>8: continue
        for ln in range(1,100):
            if b[h-ln-1]==ln and all(32<=c<127 for c in b[h-ln:h]): mats[b[h-ln:h].decode()]=m.group(0).decode(); break
    TAG=b'\x02\x00\x80O\xd5\xcb'
    for m in re.finditer(re.escape(TAG),b):
        n=b[m.end()+1]; k=b[m.end()+2:m.end()+2+n]; c=re.match(rb'[^$]{0,12}(\$/[ -~]*?\.cmat)',b[m.end()+2+n:m.end()+300+n],re.S)
        if c and all(32<=x<127 for x in k): mats[k.decode()]=c.group(1).decode()
    meshes=[]
    for m in re.finditer(rb'\$/[ -~]*?\.cmsh',b):
        p2=m.group(0).decode()
        if 'lod' not in p2 or 'lod0' in p2: meshes.append(p2)
    best=meshes[0] if meshes else None
    for m in meshes:
        if 'mesh_lod0' in m: best=m; break
    colls=[m for m in re.findall(rb'\$/[ -~]*?\.cmsh',b) if b'collision' in m]
    return best,mats,colls

if __name__=='__main__':
    print(f'Tutorial rooms: {len(ROOMS)}')
    for r in ROOMS:
        wdir=WDIRS[r]
        p=wdir+r+'/_cmn/'+r+'.cgpr'
        exists='YES' if os.path.exists(p) else 'NO'
        print(f'  {r}: {exists}')
