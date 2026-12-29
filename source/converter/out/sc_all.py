import sys,re,json,math,pickle,collections
from lt_dump import B,comp,files
W={'nex':['worlds/m01_00_00_00/**/*.cgpr'],'tut':['worlds/m08/**/*.cgpr','worlds/m08_00_00_00/**/*.cgpr','worlds/m08_01_00_00/**/*.cgpr'],'bol':['worlds/m02/**/*.cgpr','worlds/m02_00_00_00/**/*.cgpr']}
E={'nex':'export','tut':'export_tut','bol':'export_bol'}
def run():
    O=[]
    for m,g in W.items():
        F=json.load(open('../%s/others.json'%E[m],encoding='utf8'))['fx']; H=collections.defaultdict(list)
        for i,x in enumerate(F): H[(x['room'],x['n'],x['fx'],tuple(round(v,2) for v in x['t'][9:12]))].append(i)
        for p in files(*g):
            p=p.replace('\\','/'); room=p.split('/')[-1][:-5]
            if b'.cprt' not in open(p,'rb').read(): continue
            T=B.tree(p)
            for x in T:
                for c in x.c:
                    if c.cls!=B.H('ParticleInstance'): continue
                    a,s,q=comp(c); k=(q or {}).get('#4e6ecf39') or {}; fx=k.get('ParticleSystem') if isinstance(k,dict) else None; t,sc=B.xform(x); ch=[]; y=x
                    while y.p>=0: y=T[y.p]; ch.append((y.i,y.n,y.fl))
                    i=H.get((room,x.n,fx,tuple(round(v,2) for v in t[9:12]))) if t and fx else None
                    O.append(dict(map=m,file=p.split('scripts/')[1],room=room,ei=x.i,n=x.n,fl=x.fl,kind=s,fx=fx,t=t,s=sc,up=ch,inst=k,other=i.pop(0) if i else None,q=q))
    pickle.dump(O,open('sc_all.pkl','wb')); return O
if __name__=='__main__':
    O=run(); C=collections.Counter()
    for o in O: C[(o['map'],'in' if o['other'] is not None else 'NOT',o['room'] if o['other'] is None else '',str(o['fx']).split('/')[-1],o['fl'],o['kind'],o['up'][-1][1][:30] if o['up'] else '')]+=1
    for k,v in sorted(C.items(),key=str):
        if k[1]=='NOT': print(v,*k)
