import sys,glob,struct,os,json
import linkraw as R
from lt_dump import nm
from collections import Counter
O=open(sys.argv[1],'w',encoding='utf8'); N=Counter(); nf=0
for g in sys.argv[2:]:
    for p in sorted(glob.glob(g,recursive=True)):
        try: T=R.B.tree(p)
        except Exception as e: N['bad']+=1; continue
        nf+=1; G={x.g:x for x in T}; S={}
        for x in T:
            for c in x.c: S[c.g]=(x,c)
        for x in T:
            for c in x.c:
                try: L=R.raw(c)
                except Exception: N['badlinks']+=1; continue
                for part,ev,gd,a,m,d,pl in L:
                    t,k=struct.unpack('<fi',a[:8]); N['links']+=1
                    if t==0: continue
                    N['delayed']+=1; y=S.get(gd); z=y[0] if y else G.get(gd)
                    O.write('%s\t%s#%d\t%s\t%s\t%s\t%s\t%s\t%.4g\t%d\n'%(os.path.basename(p)[:-5],x.n,x.i,nm(c.sub),nm(ev),'%s#%d'%(z.n,z.i) if z else gd.hex()[:8],nm(y[1].sub) if y else '-',nm(m),t,k))
print(nf,'files',dict(N))
