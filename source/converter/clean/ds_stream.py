import sys,os,re,json,struct,math
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
MANY=320; STEP=.02; POINTS=9
def begin():
    import ds_wind as W
    W.begin(); import ds_fxskin as X
    return X.tools()[0]
def layers(eff):
    import fx2_place as FP,fx2_run as RU,fx2_map as MP,ds_fx as F
    for f in F.all_effects():
        if f.split('/')[-1]==eff and f not in MP.F: MP.F.append(f)
    if RU.F is not MP.F: RU.F=MP.F
    return FP.emitters(eff)
def fly(a):
    eff,name,nth,v,pic=a; import io,contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        try: return a,_fly(eff,name,nth,v)
        except Exception as x: return a,repr(x)[:160]
def _fly(eff,name,nth,v):
    begin(); import numpy as np,fx2_place as FP; from fx2_t1 import mats
    PB=sys.modules['probe']; c=0
    for e in layers(eff):
        if e['name']==name:
            if c==nth: break
            c+=1
    else: return 'no layer'
    FP.static(e); FP.env(e); W=[]; L=[]
    for k in range(MANY):
        z=k*STEP; now=20.+z/v; q=None
        for tick in range(12):
            dt=1/60; pos=lambda x,dt=dt:{0:(0.,0.,x),48:(0.,0.,-x),96:(0.,0.,x-v*dt),144:(0.,0.,v*dt-x)}
            T={**pos(z),'u':.5,'cam':6.,'par':PB.par(e),'burst_index':-1,'start':19500,'frac':((k+tick)*.618)%1}
            T['mats']=lambda t,z=z:mats({**pos(z+v*t),'dt':1/60,'cam':6.,'u':.5,'start':19500,'par':PB.par(e)})
            P,o=PB.track(e,now,T,seed=k+1+1000*tick,idx=(k*37+tick)%64,dt=1/60,maxs=0.)
            if P and 0<FP.fl(P.get(32,0))<3: q=1; l=FP.fl(P[32]); break
        if q is None: return 'no births'
        dt=max(1/240,min(1/60,l/POINTS)); P,o=PB.track(e,now,T,seed=k+1+1000*tick,idx=(k*37+tick)%64,dt=dt,maxs=l)
        S=[(t,[*q['p'],q['w'],q['h'],q['op'],*q['rgb']]) for t,p,q,_ in o if q and t<=l+1e-6]
        if len(S)<3: return 'too short'
        t=np.array([s[0] for s in S]); X=np.array([[float(x) for x in s[1]] for s in S]); X[:,2]-=z; a=np.linspace(0,min(l,t[-1]),POINTS); W.append(np.stack([np.interp(a,t,X[:,i]) for i in range(9)],1)); L.append(l)
    W=np.array(W); mid=W[:,POINTS//2,:3]; far=np.linalg.norm(mid.std(0)); near=np.linalg.norm(np.diff(mid,axis=0),axis=1).mean()/math.sqrt(2)
    if abs(W[:,-1,2]-W[:,0,2]).mean()>.5*v*np.mean(L): return 'goes along'
    if far<.004 or near>.5*far: return 'no stream: spread %.3f, neighbours %.3f'%(far,near)
    return dict(l=[round(float(x),4) for x in L],w=W.tolist(),far=float(far),near=float(near))
def jobs():
    kit={}; now=None; speed={}; row={}; st=None
    for f in ('fxg.txt','fxg_all.txt','fxg_magic.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt'):
        if not os.path.exists(D+f): continue
        for l in open(D+f,encoding='utf8'):
            w=l.split()
            if not w: continue
            if w[0]=='K': now=kit.setdefault(w[1],[]); st=None
            elif w[0]=='F' and now is not None and len(w)>1: now.append(w[1].split(':')[-1])
            elif w[0]=='B' and len(w)>7 and int(float(w[2]))>400 and float(w[6])>=4.5: speed[int(float(w[2]))]=float(w[6])
            elif w[0]=='C': st=w[1].split(':')[-1]; now=None; row.setdefault(st,[])
            elif w[0]=='E' and st: row[st].append(w[1])
    fly={}
    for k,S in kit.items():
        m=re.search(r'(\d{4,6})$',k)
        if m and int(m[1]) in speed:
            for s in S: fly.setdefault(s,speed[int(m[1])])
    return fly,row
def main():
    import ds_fx as F; begin(); fly_,row=jobs(); J=[]
    for s,v in sorted(fly_.items()):
        try: E=layers(s)
        except Exception: continue
        names=[e['name'] for e in E]; N=row.get(s,[]); used=[0]*len(E)
        for n,pic in enumerate(N):
            if pic[0] in '@&%': continue
            i=next((i for i,e in enumerate(E) if not used[i] and any(t.replace('.ctxr','')==pic for t in e['tex'])),None)
            if i is None: continue
            used[i]=1; J.append((s,names[i],names[:i].count(names[i]),v,(n,pic)))
    out=[]; n=0; left={}
    for a,r in F.pool(fly,J,'streams'):
        if isinstance(r,str): left[r.split(':')[0]]=left.get(r.split(':')[0],0)+1; continue
        s,name,_,v,(i,pic)=a; n+=1; out.append('P %s#%d %s %d %d %.6g'%(s,i,pic,MANY,POINTS,STEP/v)); print('%s#%d %s: %.0f cm wide, neighbours %.1f cm'%(s,i,pic,100*r['far'],100*r['near']))
        for l,w in zip(r['l'],r['w']): out.append('p %.4g '%l+' '.join('%.4g'%x for q in w for x in(-100*q[0],100*q[2],100*q[1],100*q[3],100*q[4],*q[5:])))
    print(len(J),'layers of flying things,',n,'stream; left',left)
    with open(D+'fxstream.txt','w',encoding='ascii',newline='\n') as h: h.write('\n'.join(out)+'\n')
if __name__=='__main__': import ds_stream; ds_stream.main()
