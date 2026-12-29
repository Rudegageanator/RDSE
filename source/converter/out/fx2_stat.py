from fx2_sim import *
import fx2_sim as SS, math, fx2_g, fx2_all as _A
from fx2_par import par
POV={}
def env(e,T=None):
    r=fx2_g.rb(e); c=r['grid'][0]; rw=1/r['grid'][2]
    if e['tex']: _A.GRID[e['tex'][0][:-5]]=(int(round(c)),int(round(rw)))
    P=par(e); P.update({k:u(v) if isinstance(v,float) else v for k,v in POV.get(e['name'],{}).items()}); return {'u':.5,'start':5000,'par':P,**(T or {})}
def fidx(q):
    r=q['raw']; f=lambda o:fl(r.get(o,0)); sx,sy=f(64)*2,f(68)*-2; sx=abs(sx) or 1; sy=abs(sy) or 1
    return round((f(76)-sy/2)/sy)*round(1/sx)+round((f(72)-sx/2)/sx)+f(112)
def q2(g):
    q=next((x for k,x in g.items() if k=='?2300'),None)
    if not q: return None
    f=lambda o:fl(q.get(o,0)); L=lambda o:math.sqrt(sum(f(o+4*i)**2 for i in range(3)))
    return dict(p=[f(0),f(4),f(8)],rgb=[f(16),f(20),f(24)],op=f(28),w=L(32),h=L(48),ax=[f(32+4*i) for i in range(3)],ay=[f(48+4*i) for i in range(3)],add=f(60),lit=q.get(108),frame=f(112),f116=f(116),f120=q.get(120),f124=q.get(124),uv=[f(64+4*i) for i in range(10)],raw=q,fi=0)
SS.quad=q2
TEXN=[0]
def tex(q): TEXN[0]+=1; return [.5]*4
def run(e,n=16,T=None,dt=1/30,t0=3.0,steps=10,step=0.37,maxs=12,iv=(0,0,1.0)):
    T=env(e,T); R=[]
    for k in range(n):
        try: P,o=track(e,5.0+t0+k*step,dict(T),idx=(k*37)%64,seed=k+1,dt=dt,maxs=maxs,iv0=iv) if 0 else track(e,5.0+t0+k*step,dict(T),idx=(k*37)%64,seed=k+1,dt=dt,maxs=maxs)
        except RecursionError: raise
        if o: R.append(o)
    return R
def A(v,d=4): v=[x for x in v if x==x]; return [float('%.*g'%(d,x)) for x in(sum(v)/len(v),min(v),max(v))] if v else None
def summ(R,steps=10):
    out=[]
    for i in range(steps+1):
        S=[o[min(len(o)-1,round(i/steps*(len(o)-1)))] for o in R]; Q=[s[2] for s in S if s[2]]
        if not Q: out.append((i/steps,'no quad',[A([fl(s[1].get(k,0)) for s in S]) for k in(0,4,8)])); continue
        out.append((i/steps,dict(x=A([q['p'][0] for q in Q]),y=A([q['p'][1] for q in Q]),z=A([q['p'][2] for q in Q]),w=A([q['w'] for q in Q]),h=A([q['h'] for q in Q]),rgb=[A([q['rgb'][j] for q in Q],3) for j in range(3)],op=A([q['op'] for q in Q]),add=A([q['add'] for q in Q]),lit={q['lit'] for q in Q},frame=A([fidx(q) for q in Q],3),n=len(Q))))
    return out
if __name__=='__main__':
    f=sys.argv[1]; sel=[int(x) for x in sys.argv[2].split(',')] if len(sys.argv)>2 and sys.argv[2]!='all' else None; n=int(sys.argv[3]) if len(sys.argv)>3 else 10
    for e in emitters(f):
        if sel and e['i'] not in sel: continue
        print('=====',f,e['i'],e['name'],e['tex'])
        try: R=run(e,n)
        except Exception as x: import traceback; print('ERR',type(x).__name__,x); continue
        print('  life',A([o[-1][0] for o in R]),'declared',A([fl(o[0][1].get(32,0)) for o in R]),'n',len(R))
        for t,d in [x[:2] if len(x)==2 else (x[0],x[1:]) for x in summ(R,6)]: print('  %.2f'%t,d)
