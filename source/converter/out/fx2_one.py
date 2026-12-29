from gl_run import *
from fx2_run import emitters,prog
import sys
def setup(e,age=0.5,life=2.0,seed=7,now=10.0,cbo=0x40,pre=None):
    m=Mem(); raw=e['raw']
    m.p(1,0,0); m.p(1,8,2); m.p(1,16,3); m.p(1,24,4)
    for k in range(0,(len(raw)-cbo)//4*4,4): m.d[(2<<40)+k]=struct.unpack_from('<I',raw,cbo+k)[0]
    for q in range(32,400,16): m.vs(3,q,20+q//16)
    for q,seg in ((32,5),(48,6),(64,7),(96,8)): m.vs(3,q,seg)
    m.u(5,0,10); m.u(3,24,1000); m.u(3,20,1000)
    for r in range(3): m.f(6,r*16+r*4,1.0)
    m.u(6,208,1|32)
    for r in range(4): m.f(4,48+r*20,1.0); m.f(4,112+r*20,1.0)
    m.u(4,0,int(now*1000)); m.f(4,4,1/30); m.f(7,8,1.0)
    if pre: pre(m)
    return m
if 0:
    E=emitters(sys.argv[1]); e=E[int(sys.argv[2])]
    for st in map(int,sys.argv[3].split(',')):
        m=setup(e); s=[0]*108; s[0]=0; s[1]=1<<8; v=[0]*64; p=prog(e['prog']+'_%d'%st)
        p['run'](s,v,m.LD,m.ST,lambda q:[.5]*4,{},m.AT); print('stage',st,'reads',[(k,v) for k,v in m.log.items()][:400]); print('writes',m.st)
