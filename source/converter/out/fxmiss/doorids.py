import os,sys; O='E:/DemonsSouls/source/nexus_ue/out'; sys.path.insert(0,O); os.chdir(O)
import fx2_msb as MB, fx2_eff as EF, fx2_leg as LG, struct, re, glob, math, json
F={i:p.split('/')[-1][:-5] for i,p in EF.E.items() if '/fd_m' in str(p) or 'fogdoor_8' in str(p)}
def ids(maps=('m01_00','m02_02','m02_03','m03_01','m03_02','m04_00','m04_01','m04_02','m05_00','m05_01','m05_02','m06_00','m06_01','m06_02')):
    R={}
    for m in maps:
        b,S,reg,out=MB.sfx(m)
        for o,h,n in out:
            if h[3]!=2: continue
            c=struct.unpack_from('<4I',b,o+h[6]); q=struct.unpack_from('<4I',b,o+h[8])
            i=next((x for x in q if x in F),None)
            if i is not None and c[1]<len(reg): R.setdefault(F[i],[]).append((i,m,reg[c[1]],c[2],n))
    return R
if __name__=='__main__':
    R=ids(); P=[]
    for f in sorted(glob.glob('tour*.log'),key=os.path.getmtime)[-250:]:
        s=open(f,encoding='utf8',errors='replace').read(); mp=re.search(r'LoadMap: /Game/[^ ?]*?/?(\w+)[?\s]',s)
        for x in re.findall(r'no original fog door near X=(\S+) Y=(\S+) Z=(\S+)',s): P.append((tuple(map(float,x)),mp and mp[1],f))
    P={p[0]:p for p in P}
    L={}
    for n,v in sorted(R.items()):
        for i,m,pt,ev,t in v:
            leg=L.setdefault(m,LG.legacy(m)) if m not in L else L[m]
            T=next((LG.D.tr(c['c1a69458']) for q,_,c in leg if q==pt and '629b7a04' in c),None) or next((LG.D.tr(c['c1a69458']) for q,_,c in leg if q==pt),None)
            u=T and (100*T[9],100*T[11],100*T[10]); near=min(((math.dist(u,p),p,q[1]) for p,q in P.items()),default=None) if u else None
            print(n,i,m,pt,ev,u and [round(x,1) for x in u],'nearest missing',near and (round(near[0]),near[2]))
    print(len(P)); [print(p,q[1:]) for p,q in P.items()]
