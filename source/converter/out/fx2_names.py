import re,json,zlib,struct,sys,collections
from fx2_pl import comps
import fx2_run as R
rooms=sorted({x['room'] for n in('tut','bol') for x in json.load(open('E:/DemonsSouls/source/nexus_ue/export_%s/others.json'%n))['fx']})
def props(q):
    o=[];P=[m for m in re.finditer(rb'\x25\x93\xf5\x7b(.)(.)',q,re.S)]
    P=[m for m in P if m[1][0]==m[2][0]+1 and re.fullmatch(rb'[ -~]+',q[m.end():m.end()+m[2][0]] or b'\0')]
    for i,m in enumerate(P):
        e=m.end()+m[2][0]; o.append((q[m.end():e].decode(),q[e:P[i+1].start() if i+1<len(P) else len(q)]))
    return o
if __name__=='__main__':
    N=collections.Counter(); T=collections.Counter(); ex={}
    for r in rooms:
        for n,fl,par,C in comps(r):
            for h,q in C:
                if h=='bc448068':
                    fx=re.search(rb'([\w]+)\.cprt',q); fx=fx and fx[1].decode()
                    if not fx or 'breakable' in fx: continue
                    for k,v in props(q): N[(fx,k)]+=1; t=re.sub(rb'',b'',v)[:14].hex(); T[(len(v))]+=1; ex.setdefault(len(v),(r,n,fx,k,v.hex(' ',4)))
    for k,c in sorted(N.items()): print(c,*k)
    print(T)
    for l in ex: print(l,ex[l])
