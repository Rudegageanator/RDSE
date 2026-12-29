import re,glob,os,struct
S='E:/DemonsSouls/data/other/scripts/cp11/'
def read(p):
    b=open(p,'rb').read(); i=b.find(b'fxInfo_weaponNumEdges.xqm'); V={}
    for m in re.finditer(rb'fxInfo_weapon(\w+)\.xqm',b):
        q=b[m.end():m.end()+110]; t=q.find(bytes.fromhex('6af947d104')); v=q.find(bytes.fromhex('22ad50bc0c')); n=m[1].decode()
        if t>=0 and (v<0 or t<v): w=struct.unpack_from('<f',q,t+5)[0]
        elif v>=0: w=struct.unpack_from('<3f',q,v+5)
        else: continue
        V.setdefault(n,w)
    if not V.get('NumEdges'): return None
    n=int(V['NumEdges']+.5); g=lambda k:V.get(k,(0,0,0)); return n,V.get('SpawnMult',0),g('EdgeScale'),[(g('Edge%sStart'%k),g('Edge%sEnd'%k)) for k in('','2','3')[:n]]
def all_():
    return {os.path.basename(p)[:-5]:r for d in('weapons','characters') for p in sorted(glob.glob(S+d+'/_cmn/*.cgpr')) for r in[read(p)] if r}
if __name__=='__main__':
    R=all_(); print(len(R)); f=lambda v:tuple(round(x,3) for x in v)
    for k,r in R.items():
        if not k.startswith('wp') or any(q in k for q in('02','vang','axe')): print(k,r[0],round(r[1],3),f(r[2]),[(f(a),f(b)) for a,b in r[3]])
