import sys,json,os,glob
sys.path.insert(0,'.')
import lt_dump as L
def path(r):
    if os.path.exists(r): return r
    q=r.replace('$/','').replace('****','_cmn')
    for b in('other/','other/scripts/',''):
        p='E:/DemonsSouls/data/'+b+q
        if os.path.exists(p): return p
    g=glob.glob('E:/DemonsSouls/data/other/**/'+q.split('/')[-1],recursive=True); return g[0] if g else None
def dump(p):
    T=L.B.tree(p); O=[]
    for i,x in enumerate(T):
        try: t,s=L.B.xform(x)
        except Exception: t=s=None
        O.append((i,x.n,x.fl,x.p,t,s,[L.comp(c) for c in x.c]))
    return O
if __name__=='__main__':
    import fx2_eff as E
    for a in sys.argv[1:]:
        r=E.E.get(int(a)) if a.isdigit() else a; p=path(r); print('#####',a,p, E.N.get(int(a)) if a.isdigit() else '')
        if not p or not p.endswith('.cgpr'): continue
        for i,n,fl,par,t,s,C in dump(p):
            print('##',i,n,'fl',fl,'parent',par,'t',t and [round(float(v),3) for v in (t if not hasattr(t,'flatten') else t.flatten())],s)
            for c in C: print('   ',c[0],c[1],json.dumps(c[2],ensure_ascii=False)[:1500])
