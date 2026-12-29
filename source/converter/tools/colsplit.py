import sys,os,json,glob,re,collections,numpy as np
B='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,B+'tools'); import cmsh
D='E:/DemonsSouls/data/'; MK=json.load(open(B+'out/ccmt_masks.json')); WRITE=os.environ.get('LIVE')=='1'
IDX=collections.defaultdict(list)
for root in ('models/levels','models/props','models/coredata','models/collision','models/other','models/cp11demonssouls','models/test','models/scripts'):
    for f in glob.glob(D+root+'/**/*.cmsh',recursive=True): IDX[os.path.basename(f)[:-5].lower()].append(f)
def mask(mat):
    m=re.sub(r'_mat\d*$','',mat)
    if m in MK: return MK[m][0]
    q=re.search(r'auto2?_[0-9a-f]{5,8}',mat)
    if q and q[0] in MK: return MK[q[0]][0]
    if 'enemy_only' in mat: return MK['auto2_f6b03091'][0]
    if re.search('world_?fence',mat): return MK['auto2_b133ecf5'][0]
    return None
def key(mat,shape):
    if re.search('trigger|mapaction',shape): return 'n'
    if 'water_glowy' in mat: return 'n'
    v=mask(mat)
    if not v: return 'wca'
    return (('w' if v&0x15 else 'e' if v&0x2a else '')+('c' if v>>21&1 else '')+('a' if v>>18&1 else '')) or 'n'
def split(shape,tris):
    base=shape.lower(); c=IDX.get(base) or IDX.get(re.sub(r'_\d+$','',base)) or []
    for f in c:
        try: a=cmsh.read(f)
        except Exception: continue
        if len(a['idx'])//3!=tris: continue
        G=collections.defaultdict(list); un=set()
        for s in a['subs']:
            G[key(s[0],base)].append(a['idx'][s[1]:s[1]+s[2]]); 
            if mask(s[0]) is None: un.add(s[0])
        return a,{k:np.concatenate(v) for k,v in G.items()},un
    return None
if __name__=='__main__':
    from lv_collision import glb
    for e in sys.argv[1:]:
        E=B+e+'/'; J=json.load(open(E+'collision.json')); use=collections.Counter(i['m'] for i in J['inst']); out={}; T=collections.Counter(); no=[]; U=collections.Counter(); P=collections.Counter()
        for k,n in J['shapes'].items():
            r=split(k,n)
            if not r: no.append(k); continue
            a,G,un=r; U.update(un)
            for q,i in G.items(): T[q]+=len(i)//3; P[q]+=use[k]
            if set(G)=={'wca'}: continue
            out[k]={q:len(i)//3 for q,i in G.items()}
            if WRITE:
                os.makedirs(E+'colsplit',exist_ok=True)
                for q,i in G.items():
                    if q=='n': continue
                    u,inv=np.unique(i,return_inverse=True); glb(a['pos'][u],inv.astype(np.uint32),E+'colsplit/'+k+'__'+q+'.glb',k+'__'+q)
        print(e,'shapes',len(J['shapes']),'mixed',len(out),'not found',len(no),no[:4],'| triangles',dict(T),'| placed',dict(P),'| unknown materials',U.most_common(4),flush=True)
        if WRITE: json.dump(out,open(E+'colsplit.json','w'))
