import sys,re,struct
from lt_dump import B,comp,nm
import brk_props as BP
from collections import Counter
def raw(c):
    b=c.b; z,o=BP.cgpr.varint(b,c.e); end=o+z; L=[]
    if z<=8: return L
    for part in(0,1):
        n,=struct.unpack_from('<I',b,o); o+=4
        for _ in range(n):
            ev,=struct.unpack_from('<I',b,o); g=b[o+4:o+20]; a=b[o+20:o+29]; m,=struct.unpack_from('<I',b,o+29); d=b[o+33:o+37]; z,p=BP.cgpr.varint(b,o+37); L.append((part,ev,g,a,m,d,b[p:p+z])); o=p+z
    return L
if __name__=='__main__':
    p,rx=sys.argv[1:3]; T=B.tree(p); G={x.g:'%s#%d'%(x.n,x.i) for x in T}
    for x in T:
        for c in x.c: G[c.g]='%s#%d/%s'%(x.n,x.i,nm(c.sub))
    for x in T:
        if not re.search(rx,x.n): continue
        for c in x.c:
            for part,ev,g,a,m,d,pl in raw(c):
                print(x.n,x.i,comp(c)[1],'|','msg' if part==0 else 'ref',nm(ev),'->',G.get(g,g.hex()[:8]),nm(m),'| a',a.hex(),'d',d.hex(),struct.unpack('<f',d)[0],'| pl',pl.hex()[:80])
