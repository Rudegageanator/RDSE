import sys,io,contextlib,struct,random,math,os,pickle
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out/next/fxa/py']; A=sys.argv[1:]; sys.argv=['x']; MAX=40000
import numpy as np
FILES=('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt')
def load():
    with contextlib.redirect_stdout(io.StringIO()): import fxmiss_sim as F
    return F
def sim(rate,cap,l0,l1,t=None,T=None,tail=0.,sec=12.,dt=1/60):
    q=random.Random(1); n=int(sec/dt); want=np.full(n,rate*dt) if T is None else np.diff(np.interp(np.arange(n+1)*dt,t,T))+np.where(np.arange(n)*dt>=t[-1],tail*dt,0.); dead=np.zeros(n+int(l1/dt)+3); al=c=tot=0.; X=[(0.,0.)]
    for k in range(n):
        al-=dead[k]; c+=want[k]; w=int(c); c-=w; w=int(max(0,min(w,cap-al))); al+=w; tot+=w; X.append(((k+1)*dt,tot)); m=min(w,400)
        if m:
            h=np.bincount([k+1+int(q.uniform(l0,l1)/dt) for _ in range(m)],minlength=len(dead))[:len(dead)]*(w/m); dead+=h
    X=np.array(X); lo=max(.5,.03*min(cap,tot),tot/400)
    def cut(a,b):
        S=[(a,b)]; O=[]
        while S:
            a,b=S.pop()
            if b<=a+1: continue
            z=np.interp(X[a+1:b,0],X[[a,b],0],X[[a,b],1]); d=np.abs(z-X[a+1:b,1]); m=int(d.argmax())
            if d[m]>=lo: O.append(a+1+m); S+=[(a,a+1+m),(a+1+m,b)]
        return sorted(O)
    w=int(l1/dt)+1; need=max(X[min(n,k+w),1]-X[k,1] for k in range(n+1)); go=rate if T is None else tail; last=n if go>0 else int(np.flatnonzero(X[:,1]>=X[-1,1]-1e-9)[0]); L=[(float(X[k,0]),float(X[k,1])) for k in [0]+cut(0,last)+[last]]
    if go>0: go=min(go,cap/((l0+l1)/2)); need=max(need,go*l1); L.append((L[-1][0]+2,L[-1][1]+2*go))
    elif L[-1][0]>9.8: L.append((L[-1][0]+.2,L[-1][1]))
    return L,1 if cap==1 else int(need)+2
def rows(D,only):
    F=load(); L=pickle.load(open(R+'out/next/swirl/rowlayer.pkl','rb')); by={}; SN={}
    for r in L: by.setdefault((r['file'],r['set']),[]).append(r)
    for o in pickle.load(open(R+'out/skin_normal.pkl','rb')).values():
        for q in o['rows']: SN[q]=sum(1 for x in o['birth'].get('id',[]) if x)
    E={}
    def emit(s):
        if s not in E:
            try:
                with contextlib.redirect_stdout(io.StringIO()): E[s]={e['name']:e for e in reversed(F.emitters(s))}
            except Exception: E[s]={}
        return E[s]
    for f in FILES:
        p=D+f if os.path.exists(D+f) else R+'NexusUE/Content/Ds/Data/'+f; X=open(p,encoding='utf8',newline='').read().split('\n'); st=None; j=-1; pn=0
        for i,l in enumerate(X):
            if l.startswith('C '): st=l.split()[1]; j=-1; pn=0
            elif l.startswith('E ') and st:
                j+=1; s1=st.split(':')[-1]; w=l.split(); g=X[i+1].split() if i+1<len(X) else []; one=pn==1
                if g and g[0]=='G' and len(g)>10+2*int(float(g[9])) and float(g[10+2*int(float(g[9]))])>0: pn=float(w[7])
                if only and not any(a[1:]==s1 if a[0]=='=' else a in s1 for a in only): continue
                if not g or g[0]!='G' or (i+2<len(X) and X[i+2].startswith('In ')): continue
                N,l0,l1,rate=float(w[7]),float(w[8]),float(w[9]),float(g[1]); m=int(float(g[9])) if len(g)>9 else 0; t=T=None
                if m: t=np.array([float(x) for x in g[10:10+2*m:2]]); T=np.array([float(x) for x in g[11:11+2*m:2]]); a=np.linspace(t[0]-l1,t[-1],600); need=float((np.interp(a+l1,t,T)-np.interp(a,t,T)).max())
                else: need=rate*l1
                if need<=N*1.05+1: continue
                rs=by.get((f,st),[]); r=rs[j] if j<len(rs) and rs[j]['row'][1]==w[1] else None; s0=s1.replace('__full',''); s0=s0[6:] if s0.startswith('wmore_') else s0; lay=r and r.get('layer') and r['layer'][1]; e=lay and (emit(s0).get(lay) or emit(r['layer'][0]).get(lay))
                why='child' if g[5]=='1' and not (one and rate<=0 and m>1) else 'grows by stages' if s1.startswith('flamelurker_') and s1.endswith('_fire') else 'the page between the worlds' if s1.startswith('loading_fog') else 'by the metre' if float(g[2])>0 else 'no end' if l1>=9.9 else 'layer not known' if not e else 'no birth measured' if g[4]=='1' and SN.get(tuple(r['layer']),1)==0 else None
                yield f,st,j,X,i,w,g,N,l0,l1,rate,t,T,need,(struct.unpack_from('<I',e['raw'],0x18)[0] if e else 0),why
def fixed(rw):
    f,st,j,X,i,w,g,N,l0,l1,rate,t,T,need,cap,why=rw; full=rate*(l0+l1)/2>cap if T is None else need>cap; rate0=rate; thin=1.
    if not full and need<=MAX: return dict(N=int(math.ceil(need*1.01))+2,list=None,full=False,thin=1.)
    if not full: thin=MAX/need; return dict(N=MAX,list=None,full=False,thin=thin)
    tail=0. if T is None or t[-1]<=9.9 or T[-1]<=T[-2] else (T[-1]-T[-2])/(t[-1]-t[-2]); P,nd=sim(rate,cap,l0,l1,t,T,tail,sec=max(12.,min(60.,8*l1)) if T is None or tail else max(12.,min(30.,t[-1]+l1)))
    if nd>MAX: thin=MAX/nd
    return dict(N=min(MAX,nd),list=[(x,y*thin) for x,y in P],full=True,thin=thin,steady=T is None)
def kids(X,i):
    O=[]; k=i+1
    while k<len(X) and not X[k].startswith('C '):
        if X[k].startswith('E ') and k+1<len(X) and X[k+1].startswith('G '):
            g=X[k+1].split(); par=len(g)>10+2*int(float(g[9])) and float(g[10+2*int(float(g[9]))])>0
            if g[5]=='1': O.append(k)
            elif par: break
        k+=1
    return O
def main(mode,who,only):
    D=R+('out/next/%s/src/Content/Ds/Data/'%who if who else 'NexusUE/Content/Ds/Data/'); import collections; C=collections.Counter(); W={}
    for rw in rows(D,only):
        f,st,j,X,i,w,g,N,l0,l1,rate,t,T,need,cap,why=rw
        if why: C['left: '+why]+=1; print('   left (%s)'%why,f,st,j,w[1],'N %g needs %.0f'%(N,need)) if mode=='check' and only else None; continue
        n=fixed(rw); ch=kids(X,i) if len(g)>10+2*int(float(g[9])) and float(g[10+2*int(float(g[9]))])>0 else []; mu=n['N']/N
        if any(float(X[k].split()[7])*mu>MAX for k in ch): C['left: too many children']+=1; print('   left (too many children)',f,st,j,w[1]); continue
        C['pool full in the original' if n['full'] else 'places cut by the port']+=1; print(f,st,j,w[1],'life %.2f..%.2f'%(l0,l1),'N %g (pool %d) needs %.0f -> N %d'%(N,cap,need,n['N']),('births %g/s -> %.0f/s'%(rate,n['list'][-1][1]/n['list'][-1][0]) if n.get('steady') else 'births %.0f -> %.0f'%(T[-1],n['list'][-1][1])) if n['list'] else '','THINNED %.2f'%n['thin'] if n['thin']<1 else '','children %s x %.2f'%(len(ch),mu) if ch else '')
        if mode=='write':
            w=list(w); g=list(g); w[7]=str(n['N'])
            if n['list']: rest=g[10+2*int(float(g[9])):]; g=['G','0','0']+g[3:9]+[str(len(n['list']))]+['%.4g %.7g'%q for q in n['list']]+rest
            elif n['thin']<1:
                if T is None: g[1]='%.5g'%(rate*n['thin'])
                else: g[11:11+2*len(T):2]=['%.6g'%(x*n['thin']) for x in T]
            X[i]=' '.join(w); X[i+1]=' '.join(g); W[f]=X
            for k in ch: q=X[k].split(); q[7]=str(int(math.ceil(float(q[7])*mu))); X[k]=' '.join(q)
    for f,X in W.items(): open(D+f,'w',encoding='utf8',newline='').write('\n'.join(X)); print(f,'written')
    print(dict(C))
if __name__=='__main__': main('check',None,A[1:]) if A[0]=='check' else main('write',A[1],A[2:])
