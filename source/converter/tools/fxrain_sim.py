import sys,os,json,re,struct
O='E:/DemonsSouls/source/nexus_ue/out'; sys.path[:0]=[O,'E:/DemonsSouls/source/nexus_ue/tools']; os.chdir(O)
import gl_emu as G, fx2_emu as FE
OPEN=[1.0]
def patch(mod):
    o_=mod.compile_
    def c(path):
        s=open(path).read()
        if 'SampleCmpLevelZero' in s:
            s=re.sub(r'SamplerComparisonState sm = SamplerDescriptorHeap\[S\]; float ref = ([^;]*);\s*float4 r = float4\(t\.SampleCmpLevelZero\(sm, float2\((.*?)\), ref\), 0, 0, 0\);',lambda m:'SamplerState sm = SamplerDescriptorHeap[S]; float4 r = t.SampleLevel(sm, float3(%s, 777.0f), 0);'%m[2],s,flags=re.S)
            path='fxmiss/cmp_%d_%s'%(os.getpid(),os.path.basename(path)); open(path,'w').write(s)
            try: return o_(path)
            finally: os.remove(path)
        return o_(path)
    mod.compile_=c
import fx2_map as MP
W='environment/water/_cmn/'
for f in('camera_rain_level1','camera_rain_level2','camera_rain_level3','camera_rain_valley','vfx_rain_sim'):
    if W+f not in MP.F: MP.F.append(W+f)
import gl_run, fx2_run
patch(G) if fx2_run.prog.__globals__.get('G') is G else None
patch(FE) 
from fx2_place import *
import fx2_place as FP, fx2_sim as S
def tex(q): return [OPEN[0]]*4 if len(q)==3 and q[2]==777.0 else TEXV[0]
TEXV=[[.5]*4]
def screen(m):
    for o,r in((320,(.001,0,0,0)),(336,(0,.001,0,0)),(352,(0,0,.001,0)),(368,(0,0,0,1.))):
        for i,x in enumerate(r): m.f(0,o+4*i,x)
    m.f(0,812,1e6)
_sp=S.spawn
def T0(): return {'u':.5,'start':5000,'scale':(1,1,1),'burst_index':-1,'tex':tex,'pre':screen}
def pct(v): v=sorted(x for x in v if x==x and abs(x)<1e6); return [round(v[min(len(v)-1,int(q*len(v)))],4) for q in(0,.05,.25,.5,.75,.95,.9999)] if v else None
def one(a):
    f,i,n=a; e=emitters(f)[i]; P=par(e); env(e); R=[]; J=dict(effect=f,name=e['name'],**{k:v for k,v in static(e).items() if v is not None}); T=dict(T0(),par=P)
    try: J['cont']=[cont(e,t,cam=1.,T=dict(T)) for t in(.001,1.,3.,7.)]
    except Exception as x: J['cont_error']=repr(x)[:200]
    b=0
    for k in range(n):
        T=dict(T0(),par=P,frac=(k*.618)%1); now=20+k*.173
        try: m,g=S.spawn(e,now,T,seed=k*7+1,idx=(k*37)%64); p=pstate(g)
        except Exception as x: J['error']=repr(x)[:300]; break
        if not p: continue
        b+=1; L=fl(p[32]); L=L if 0<L<1e4 else 1.; _,o=S.track(e,now,T,seed=k*7+1,idx=(k*37)%64,dt=max(L/12,1/120),maxs=L+.01); R.append((L,p,o))
    J['born']=[n,b]
    if not R: return J
    J['life']=pct([r[0] for r in R]); D=[(fl(p.get(0,0)),fl(p.get(4,0)),fl(p.get(8,0))-3.) for L,p,o in R]; J['x']=pct([d[0] for d in D]); J['y']=pct([d[1] for d in D]); J['depth']=pct([-d[2] for d in D]); J['x/depth']=pct([d[0]/-d[2] if d[2] else 9e9 for d in D]); J['y/depth']=pct([d[1]/-d[2] if d[2] else 9e9 for d in D]); J['v0']=[pct([fl(p.get(q,0)) for L,p,o in R]) for q in(16,20,24)]
    C=[]
    for t in(0,.1,.25,.5,.75,.9,1.):
        Z=[(min(o,key=lambda y:abs(y[0]-t*L)),p) for L,p,o in R if o]; Q=[y[2] for y,p in Z if y[2]]
        C.append(dict(t=t,seen=len(Q)/len(Z),w=pct([q['w'] for q in Q]),h=pct([q['h'] for q in Q]),op=pct([q['op'] for q in Q]),rgb=[pct([q['rgb'][j] for q in Q]) for j in range(3)],fall=pct([fl(y[1].get(4,0))-fl(p.get(4,0)) for y,p in Z]),add=pct([q['add'] for q in Q])))
    J['lit']=sorted({y[2]['lit'] for L,p,o in R for y in o if y[2]}); J['curves']=C; J['frames']=pct([y[2]['fi'] for L,p,o in R for y in o if y[2]]); return J
if __name__=='__main__':
    import multiprocessing as MU
    F=('camera_rain_level1','camera_rain_level2','camera_rain_level3','camera_rain_valley','vfx_rain_sim'); jobs=[(f,e['i'],160) for f in F for e in emitters(f)]
    with MU.Pool(8) as p: R=p.map(one,jobs,1)
    json.dump(R,open('fxmiss/rain.json','w'),indent=1)
    for r in R:
        print('##',r['effect'],'|',r['name'],'cont',r.get('cont'),r.get('cont_error',''),'max',r['max_alive'],'born',r.get('born'),r.get('error',''),'child',r.get('start_mesh'))
        for k in('life','x','y','depth','x/depth','y/depth','v0','lit','frames'): print('   ',k,r.get(k))
        for c in r.get('curves',[])[::2]: print('    t',c['t'],'seen',round(c['seen'],2),'w',c['w'],'h',c['h'],'op',c['op'],'r',c['rgb'][0],'fall',c['fall'],'add',c['add'])
