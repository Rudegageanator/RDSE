import sys,json
sys.path.insert(0,'.')
import lt_dump as L
W='E:/DemonsSouls/data/other/scripts/cp11/weapons/_cmn/'
def load(p):
    T=L.B.tree(p); G={x.g:x.i for x in T}
    for x in T:
        x.d=[]; x.l=[]
        for c in x.c:
            x.d.append(L.comp(c))
            try:
                for part,ev,g,m,pay in c.links(): x.l.append((part,L.nm(ev),G.get(g),L.nm(m),pay[:40].hex()))
            except Exception as e: x.l.append(('ERR',repr(e)[:50]))
    return T
import struct,cgpr,re
def graph(p):
    T=load(p); b=open(p,'rb').read(); c,o,_=cgpr.comps(b); n,=struct.unpack_from('<I',b,o); o+=4
    def ent(o):
        ln,q=cgpr.varint(b,o+16); o=q+ln; fl,k=struct.unpack_from('<II',b,o); o+=8+20*k; m,=struct.unpack_from('<I',b,o); o+=4
        for _ in range(m): o=ent(o)
        return o
    for _ in range(n): o=ent(o)
    S=[]; V=[]
    for _ in range(len(T)):
        n,=struct.unpack_from('<I',b,o); o+=4; S.append([struct.unpack_from('<3I',b,o+12*i)[2] for i in range(n)]); V.append([struct.unpack_from('<2i',b,o+12*i)[1] for i in range(n)]); o+=12*n
    return T,S,V
def assets(x):
    s=json.dumps([c[2] for c in x.d],ensure_ascii=False); return [a for a in re.findall(r'\$/[^"]+',s)]
def show(T,i,d=0,maxd=9,n=700):
    x=T[i]; print('  '*d,i,repr(x.n),'fl',x.fl)
    for c in x.d: print('  '*d,'   *',c[0],c[1],json.dumps(c[2],ensure_ascii=False)[:n])
    for l in x.l: print('  '*d,'   ->',l[:4],l[2:3]!=(None,) and len(l)>3 and l[2] is not None and repr(T[l[2]].n))
    if d<maxd:
        for c in x.ch: show(T,c,d+1,maxd,n)
if __name__=='__main__':
    T=load(sys.argv[1]); print(len(T),'roots',[ (x.i,x.n,len(x.ch)) for x in T if x.p<0][:40])
    for a in sys.argv[2:]: show(T,int(a))
