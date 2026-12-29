import gl_emu as G, gl_run as GR, re
_c=G.compile_
def compile_(path):
    s=open(path).read(); i=s.index('void main('); h,b=s[:i],s[i:]
    b=re.sub(r'LDS_SYNC\(\);','',b)
    b=re.sub(r'lds\[\(\((.*?)\) >> 2\) & LDS_MASK\] = (.*?);',r'mb.Store(o + 0, LDSW((\1),\2));',b)
    b=re.sub(r'lds\[\(\((.*?)\) >> 2\) & LDS_MASK\]',r'LDSR(\1)',b)
    b=re.sub(r'if \(L == \((\d+)u & 63\)\) v\[(\d+)\] = (.*?);',lambda m:'mb.Store(o + 0, LDSW((%du),%s));'%(900000000+1000*int(m[2])+int(m[1]),m[3]),b)
    b=re.sub(r'read_lane\(v\[(\d+)\], (\d+)u & 63\)',lambda m:'LDSR(%du)'%(900000000+1000*int(m[1])+int(m[2])),b)
    import os; t=path+'.%d.tmp'%os.getpid(); open(t,'w').write(h+b); o=_c(t); os.remove(t)
    return re.sub(r'ST\(mb\+0,(LDSW_\(.*\))\)$',r'\1',o,flags=re.M)
_c0=compile_
def compile_(path):
    import os; k=path+'.py.txt'
    if os.path.exists(k): return open(k).read()
    o=_c0(path); t=k+'.%d.tmp'%os.getpid(); open(t,'w').write(o)
    try: os.replace(t,k)
    except OSError: pass
    return o
LDS={}; G.L=0
G.LDS_=LDS
def w(a,v): LDS[a]=v
G.LDSW_=w; G.LDSR_=lambda a:LDS.get(a,0)
G.compile_=compile_
def go_regs(): return [0]*256

G.__dict__.setdefault('round_',lambda a:float(round(a)) if __import__("math").isfinite(a) else a)
