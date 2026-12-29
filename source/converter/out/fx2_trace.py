import sys,re; from fx2_place import *; import fx2_run as Rn, fx2_sim as SS
LOG=[]
def tr(ln,a,b,m): LOG.append((ln,a,b,m)); return m
def arm(p):
    t=Rn.LV(Rn.G.compile_('fx2_hlsl/'+p+'.hlsl')).split('\n'); o=[]
    for i,x in enumerate(t):
        o.append(x); m=re.match(r'( *)m=\(1 if',x)
        if m: o.append(m[1]+'TR(%d,A,B,m)'%i)
    ns=dict(vars(Rn.G)); ns['TR']=tr; exec(compile('\n'.join(o),p,'exec'),ns); Rn.GR.PRG[p]=ns; return t
if __name__=='__main__':
    e=next(x for x in emitters(sys.argv[1]) if x['name']==sys.argv[2]); age=float(sys.argv[3]); N=int(sys.argv[4]); t=arm(e['prog']+'_1')
    for k in range(2):
        LOG.clear(); T={'u':.5,'start':int(20000-1000*age),'par':par(e),'burst_index':-1}; m,g=spawn(e,20.,T,seed=k+1,idx=3*k+1); print('seed',k,{q:len(v) for q,v in g.items()})
        for ln,a,b,mm_ in LOG[-N:]: print('  ',ln,t[ln].strip()[:70],'A',a if isinstance(a,float) else (a,round(fl(a&0xffffffff),4)),'B',b if isinstance(b,float) else (b,round(fl(b&0xffffffff),4)) if isinstance(b,int) else b,'->',mm_)
