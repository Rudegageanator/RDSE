from fx2_trace import *
def run(e,age,y,seed=1):
    LOG.clear(); SS.MESHY=y; m,g=spawn(e,20.,{'u':.5,'start':int(round(20000-1000*age)),'par':par(e),'burst_index':-1},seed=seed,idx=7); SS.MESHY=0.0; return {ln:(a,b) for ln,a,b,_ in LOG if isinstance(a,float) and isinstance(b,float)},pstate(g) is not None
def front(e,age):
    P,_=run(e,age,60.); Q_,_=run(e,age,61.); N,_=run(e,age,-60.); best=None
    for ln in P:
        if ln in Q_ and ln in N:
            for j in (0,1):
                x,y,z=P[ln][j],Q_[ln][j],N[ln][j]
                if abs(abs(x-y)-1)<.01 and abs(x)>1:
                    s=1 if y<x else -1; X,Z=s*x,s*z
                    c=(X-Z)/2; R=(X+Z)/2+60; best=best or []; best.append((ln,round(R,3),round(c,3),round(P[ln][1-j],3)))
    return best
if __name__=='__main__':
    for f,n in (('phalanx_death','sparks'),('phalanx_death','glow'),('vanguard_tutorial_death','clouds'),('blackphantom_dregling_death','sparks')):
        e=next(x for x in emitters(f) if x['name']==n); arm(e['prog']+'_1'); print(f,n)
        for a in (.1,1,3): print('  ',a,(front(e,a) or [])[:8])
