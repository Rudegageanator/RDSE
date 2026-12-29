import sys,os,io,contextlib,pickle,time,random,struct,math,hashlib
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out/next/fxa/py',R+'out',R+'tools']; os.environ.setdefault('PYTHONIOENCODING','utf-8')
OUT=R+'out/skin_normal.pkl'; C0=(0.,1.,0.); TRI=((0,.001,.001),(.001,-.001,-.001),(-.001,-.001,-.001))
def qmul(a,b): ax,ay,az,aw=a; bx,by,bz,bw=b; return (aw*bx+ax*bw+ay*bz-az*by,aw*by-ax*bz+ay*bw+az*bx,aw*bz+ax*by-ay*bx+az*bw,aw*bw-ax*bx-ay*by-az*bz)
def enc(q):
    if q[3]<0: q=tuple(-x for x in q)
    return tuple((x/math.sqrt(1+q[3])+1)/2 for x in q[:3])
h=math.sqrt(.5); FR={'id':(0,0,0,1.),'x':(1.,0,0,0),'y':(0,1.,0,0),'z':(0,0,1.,0),'side':(0,h,0,h)}
def cam(yaw,pitch):
    import numpy as np
    y,p=math.radians(yaw),math.radians(pitch); b=np.array([math.sin(y)*math.cos(p),math.sin(p),math.cos(y)*math.cos(p)]); r=np.cross([0,1,0],b); r/=np.linalg.norm(r); return [r.tolist(),np.cross(b,r).tolist(),b.tolist()]
CUR={'C':C0,'q':enc(FR['id'])}
def mb(m):
    for o,v in ((0,40),(8,2),(16,43),(24,2),(32,3),(40,4)): m.p(1,o,v)
    def d(seg,o,t,stride,n): m.u(seg,o,0); m.u(seg,o+4,(t<<8)|(stride<<16)); m.u(seg,o+8,n); m.u(seg,o+12,3<<28)
    for q in range(2,20): d(40,16*q,64+q,12,3)
    d(40,0,45,4,3); d(40,16,42,12,3); C=CUR['C']
    V={2:(1,1,1),3:(0,0,0),4:(.5,.5,.5),5:(.5,.5,.5),6:(.5,.5,.5),7:(1,1,1),8:CUR['q'],10:(.5,.5,.5)}
    for i,p in enumerate(TRI):
        m.u(45,4*i,i)
        for j in range(3):
            m.f(42,12*i+4*j,p[j]+C[j])
            for q in range(2,20): m.f(64+q,12*i+4*j,p[j]+C[j] if q==9 else V.get(q,(.5,.5,.5))[j])
    for o in range(0,128,16): d(43,o,44,0,256)
    for r in range(3):
        for c in range(4): m.f(44,16*r+4*c,1.0 if r==c else 0.0)
    m.u(3,28,0)
def layer(k):
    from em import EM
    s,n=k; seen={}
    for x in EM(s):
        seen[x['name']]=seen.get(x['name'],0)+1
        if n==(x['name'] if seen[x['name']]==1 else '%s (%d)'%(x['name'],seen[x['name']])): return x
def key(e): c=struct.unpack_from('<I',e['raw'],0)[0]; return e['prog'],hashlib.md5(e['raw'][0x40:0x40+c]+repr(e['tex']).encode()).hexdigest()[:10]
def job(a):
    k,nb=a; t0=time.time()
    with contextlib.redirect_stdout(io.StringIO()):
        import probe as PB, fx2_sim as S, numpy as np
        e=layer(k); S.meshbind=mb; fl=PB.fl; cbs=struct.unpack_from('<I',e['raw'],0)[0]; par=PB.par(e)
        AGE=[.6]
        def env(sd,fr,eye=(0,0)):
            rnd=random.Random(sd); fs=rnd.random(); CUR.update(C=C0,q=enc(FR[fr]) if isinstance(fr,str) else enc(fr))
            def pre(m):
                for q in range(cbs,cbs+4096,4): m.u(2,q,0)
                m.f(3,0,fs)
            now=20.+sd*.0137; return now,{'u':.5,'cam':8.,'CR':cam(*eye),'par':par,'burst_index':-1,'start':int(1000*(now-AGE[0])),'frac':rnd.random(),'pre':pre},rnd.randrange(64)
        def state(g):
            P=None
            for q,x in g.items():
                if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and q=='?2300'): P=x
            for q in('?2400','?2700'):
                if q in g and 28 in g[q] and 32 in g[q]: P=g[q]
            return P
        def born(sd,fr,eye=(0,0)):
            now,T,ix=env(sd,fr,eye); m,g=S.spawn(e,now,T,sd,ix); P=state(g)
            if not P or not fl(P.get(32,0))>0: return None
            return [fl(P.get(c,0)) for c in range(0,40,4)]
        O={'layer':k,'prog':e['prog'],'tex':e['tex'],'birth':{},'way':[],'follow':None,'eye':{}}
        try:
            best=(0,.6)
            for ag in (.6,.03,.1,.2,.3,.4,.5,.75,.9,1.05,1.2,1.4,1.6,1.8,2.,2.3,2.6,3.,3.5,4.,5.,6.,8.,10.):
                AGE[0]=ag; n_=sum(1 for sd in range(1,9) if born(sd,'id')); best=max(best,(n_,ag),key=lambda q:q[0])
                if best[0]>=4: break
            AGE[0]=best[1]; O['age']=best; SD=[]; sd=0; tried=0
            while best[0] and len(SD)<nb and tried<400:
                sd+=1; tried+=1
                if born(sd,'id') and born(sd,'x'): SD.append(sd)
            O['share']=len(SD)/max(1,tried)
            for fr in FR: O['birth'][fr]=[born(sd,fr) for sd in SD]
            live=list(SD); at={sd:k+1 for k,sd in enumerate(SD)}
            for sd in live[:8]:
                L=O['birth']['id'][at[sd]-1][8]; L=L if 0<L<30 else 3.; W=[]; dt=max(1/30,min(L,4.)/40)
                for fr in('id','x'):
                    now,T,ix=env(sd,fr); P,o=PB.track(e,now,T,seed=sd,idx=ix,dt=dt,maxs=min(L,4.)); W.append([(t,[fl(p.get(c,0)) for c in(0,4,8)],q and [float(x) for x in q.get('p',())],q and float(q.get('a',q.get('op',0))),q and (float(q.get('w',0)),float(q.get('h',0)))) for t,p,q,_ in o])
                O['way'].append((sd,L,W))
            if live:
                sd=live[0]; now,T,ix=env(sd,'id'); tr=T['pre']; n=[0]
                P,o=PB.track(e,now,T,seed=sd,idx=ix,dt=1/30,maxs=.2); a=[fl(o[-1][1].get(c,0)) for c in(0,4,8)],o[-1][2] and o[-1][2].get('p')
                def mv(m,_=None):
                    n[0]+=1; CUR.update(C=C0 if n[0]==1 else (C0[0]+.5,C0[1],C0[2])); mb(m)
                S.meshbind=mv
                try: P,o=PB.track(e,now,T,seed=sd,idx=ix,dt=1/30,maxs=.2)
                finally: S.meshbind=mb; CUR.update(C=C0)
                b=[fl(o[-1][1].get(c,0)) for c in(0,4,8)],o[-1][2] and o[-1][2].get('p'); O['follow']=(b[0][0]-a[0][0],b[1][0]-a[1][0] if a[1] is not None and b[1] is not None else None,n[0])
                from fx2_t1 import mats
                def mt(t):
                    U=dict(T); U.pop('mats',None); U[0]=(.5,0.,0.); U[48]=(-.5,0.,0.); U[96]=(.5,0.,0.); U[144]=(-.5,0.,0.); return mats(U)
                P,o=PB.track(e,now,{**T,'mats':mt},seed=sd,idx=ix,dt=1/30,maxs=.2); b=[fl(o[-1][1].get(c,0)) for c in(0,4,8)],o[-1][2] and o[-1][2].get('p'); O['carried']=(b[0][0]-a[0][0],b[1][0]-a[1][0] if a[1] is not None and b[1] is not None else None)
                for eye in((0,0),(90,0),(180,0),(0,80)):
                    for fr in('id','x','side'):
                        r=[]
                        for sd in live[:3]: now,T,ix=env(sd,fr,eye); L=O['birth']['id'][at[sd]-1][8]; P,o=PB.track(e,now,T,seed=sd,idx=ix,dt=max(1/30,min(L,2.)*.2),maxs=min(L,2.)*.6); r.append(max([float(q.get('a',q.get('op',0))) for t,p,q,_ in o if q] or [0.]))
                        O['eye'][eye,fr]=r
        except Exception as x: O['err']=repr(x)[:200]
    O['s']=round(time.time()-t0,1); return key(e),O
def axes(a):
    k,age=a
    with contextlib.redirect_stdout(io.StringIO()):
        import probe as PB, fx2_sim as S, numpy as np
        e=layer(k); S.meshbind=mb; fl=PB.fl; cbs=struct.unpack_from('<I',e['raw'],0)[0]; par=PB.par(e); O={}
        try:
            for eye in((0,0),(90,0)):
                for fr in('id','side'):
                    r=[]
                    for sd in range(1,80):
                        rnd=random.Random(sd); fs=rnd.random(); CUR.update(C=C0,q=enc(FR[fr]))
                        def pre(m,fs=fs):
                            for q in range(cbs,cbs+4096,4): m.u(2,q,0)
                            m.f(3,0,fs)
                        now=20.+sd*.0137; T={'u':.5,'cam':8.,'CR':cam(*eye),'par':par,'burst_index':-1,'start':int(1000*(now-age)),'frac':rnd.random(),'pre':pre}; ix=rnd.randrange(64)
                        P,g=PB.track(e,now,T,seed=sd,idx=ix,dt=.03,maxs=.03); L=fl(P.get(32,0)) if P else 0
                        if not L>0 or not g: continue
                        P,t=PB.track(e,now,T,seed=sd,idx=ix,dt=max(.03,min(L,3.)/9),maxs=min(L,3.)/3); q=t[-1][2]
                        if q and 'ax' in q: r.append((sd,[float(x) for x in q['ax']],[float(x) for x in q['ay']],float(q['w']),float(q['h']),[float(x) for x in q['p']],[fl(t[-1][1].get(c,0)) for c in(0,4,8)],float(q.get('a',q.get('op',0)))))
                        if len(r)>=4: break
                    O[eye,fr]=r
        except Exception as x: O['err']=repr(x)[:120]
    return k,O
def rows():
    L=pickle.load(open(R+'out/next/swirl/rowlayer.pkl','rb')); return [r for r in L if r.get('layer') and r.get('G') and len(r['G'])>3 and r['G'][3]==1]
def spread(k,age,n=240):
    import numpy as np
    with contextlib.redirect_stdout(io.StringIO()):
        import probe as PB, fx2_sim as S
        e=layer(k); S.meshbind=mb; fl=PB.fl; cbs=struct.unpack_from('<I',e['raw'],0)[0]; par=PB.par(e); O=[]
        for sd in range(1,n+1):
            rnd=random.Random(sd); fs=rnd.random(); z=[]
            for fr in('id','x'):
                CUR.update(C=C0,q=enc(FR[fr]))
                def pre(m,fs=fs):
                    for q in range(cbs,cbs+4096,4): m.u(2,q,0)
                    m.f(3,0,fs)
                if fr=='id': fc,ix=rnd.random(),rnd.randrange(64)
                now=20.+sd*.0137; m,g=S.spawn(e,now,{'u':.5,'cam':8.,'par':par,'burst_index':-1,'start':int(1000*(now-age)),'frac':fc,'pre':pre},sd,ix)
                P=next((g[q] for q in('?2700','?2400') if q in g and 28 in g[q] and 32 in g[q]),None) or next((x for q,x in g.items() if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and q=='?2300')),None)
                if P and fl(P.get(32,0))>0: z.append(fl(P.get(8,0)))
            if len(z)==2: O.append(50*(z[0]-z[1]))
    O=np.array(O); a,b,m=O.min(),O.max(),np.median(O); return float(a),float(b),float(np.clip(math.log(max(1e-3,(m-a)/(b-a)))/math.log(.5),.2,5)),len(O)
KT=[0,.05,.1,.2,.3,.4,.5,.6,.7,.8,.9,.95,1]
def rule(o,ax=None):
    import numpy as np
    B=o['birth']; I=[i for i in range(len(B.get('id',[]))) if all(B.get(f) and B[f][i] for f in FR)]
    if len(I)<3 or not o['way']: return None
    D={f:np.array([B[f][i] for i in I]) for f in FR}; s={f:100*(D[f][:,:3]-np.array(C0)) for f in FR}; v={f:100*D[f][:,4:7] for f in FR}
    if not all(np.isfinite(x).all() for x in list(s.values())+list(v.values())): return None
    dec=lambda q:((q['id']+q['z']-q['x']-q['y'])[:,2]/4,(q['id']+q['x']+q['y']+q['z'])/4)
    a,W=dec(s); vn,vw=dec(v); f=2*o['follow'][0] if o['follow'] else 0; c=2*o['carried'][0] if o.get('carried') else 0
    if f!=f or c!=c: return None
    M=[]; Wd=[]; end=[]; P=[]
    for sd,L,(p,q) in o['way']:
        n=min(len(p),len(q)); t=np.array([x[0] for x in p[:n]])/max(L,1e-3); A=np.array([x[1] for x in p[:n]],float); Bb=np.array([x[1] for x in q[:n]],float); d=100*(A-Bb)/2; m=100*((A+Bb)/2-np.array(C0)); M.append(np.interp(KT,t,d[:,2]-d[0,2])); Wd.append(np.stack([np.interp(KT,t,m[:,k]-m[0,k]) for k in range(3)],1)); end.append(max(np.abs(A[-1]-C0).max(),np.abs(Bb[-1]-C0).max())*100)
        for z in (p,q): P+= [100*np.subtract(x[2],x[1]) for x in z if x[2] is not None and len(x[2])==3]
    M=np.array(M); P=np.array(P) if P else np.zeros((1,3)); pull=float(np.linalg.norm(P.mean(0))) if P.mean(0)[2]>.7*np.linalg.norm(P.mean(0)) else 0.
    home=max(end)<1.5 and a.max()>5; md=0
    if home: x=M/np.maximum(-M[:,-1:],1e-3); left=1+x.mean(0); left[0]=1; left[-1]=0; K=left; r0=r1=1; md=2
    else:
        K=M.mean(0); e=M[:,-1]; big=abs(K[-1])>.5
        r0,r1=(float((e/K[-1]).min()),float((e/K[-1]).max())) if big else (1.,1.); K=K if big else None
        if f<.25: md=1
    if ax and not ax.get('err'):
        ok=[]
        for (eye,fr),L in ax.items():
            nz=np.array((0,0,1.) if fr=='id' else (1.,0,0))
            for q in L: x=np.cross(q[1],q[2]); l=np.linalg.norm(x); ok.append(l>0 and abs(x@nz)/l>.97)
        if len(ok)>=4 and all(ok): md|=8
    return dict(a=(float(a.min()),float(a.max())),r=(r0,r1),mode=md,pull=pull if pull>2 else 0.,K=None if K is None else [float(x) for x in K],start=(W.min(0),W.max(0)),speed=(vw.min(0),vw.max(0)),vn=(float(vn.min()),float(vn.max())),follow=f,carried=c,births=len(I),way=np.array(Wd).mean(0))
def write(who):
    import numpy as np
    A=pickle.load(open(OUT,'rb')); X=pickle.load(open(R+'out/skin_axes.pkl','rb')) if os.path.exists(R+'out/skin_axes.pkl') else {}; D=R+'out/next/%s/src/Content/Ds/Data/'%who; T={}; own=set(); no=[]; n=0; C={}
    for l in open(D+'fxpath.txt',encoding='utf8'):
        if l.startswith('P '): w=l.split(); own.add((w[1],'steady' in w[5:6]))
    L=pickle.load(open(R+'out/next/swirl/rowlayer.pkl','rb')); by={}
    for r in L: by.setdefault((r['file'],r['set']),[]).append(r)
    look={}; SP={}; FL={q for q,r in pickle.load(open(R+'out/front_law.pkl','rb')).items() if r.get('kind') in('inside','skin')} if os.path.exists(R+'out/front_law.pkl') else set()
    for k,o in A.items():
        for q in o['rows']: look[q]=o
    files=sorted({f for f,_ in by}); 
    for f in files:
        if not os.path.exists(D+f): continue
        t=open(D+f,encoding='utf8',newline='').read().split('\n'); st=None; m=0; seen={}; out=[]; i=0; ch=0; nth={}
        while i<len(t):
            l=t[i]; w=l.split()
            if w and w[0]=='C': st=w[1] if len(w)>1 else None
            if w and w[0]=='On' and not(st and FL and i and t[i-1].startswith('In ')): i+=1; ch+=1; continue
            if w and w[0]=='E' and st:
                j=seen.get(st,0); seen[st]=j+1; rs=by.get((f,st),[]); r=rs[j] if j<len(rs) else None; g=t[i+1].split() if i+1<len(t) else []
                if r and r['row'][1]!=w[1]: no.append((f,st,j,'other row')); r=None
                if r and r.get('layer') and g and g[0]=='G' and len(g)>4 and g[4]=='1':
                    k=tuple(r['layer']); o=look.get(k); u=rule(o,X.get(o['layer'])) if o else None; s_=st.split(':')[-1]; ow={q for q in own if q[0]=='%s#%d'%(s_,j)}
                    why=None
                    if len(g)>8 and float(g[8])!=0 and (k in FL or (k[0],'peel') in FL and k[1] in('sparks','clouds')): why='a dissolving body (tools/front_law.py)'
                    elif f=='fxg_tk.txt': why='on a weapon (its own tables)'
                    elif ow and not any(q[1] for q in ow): why='own ways by place on the body'
                    elif u is None: why='no births measured'
                    elif abs(u['start'][0][1]+100)<5 and abs(u['start'][1][1]+100)<5: why='born at the emitter, not on the corner (rings, children of a trail)'
                    elif abs(u['carried'])>.25: why='goes with its emitter %.2f'%u['carried']
                    if why: no.append((f,st,j,why))
                    else:
                        if u['K'] is not None and (u['r'][0]<0 or u['r'][1]>4*max(u['r'][0],1e-3)): u=dict(u,K=None,r=(1.,1.))
                        nk=int(float(w[39])); mode=u['mode']; K=u['K']; y=np.zeros(13) if K is None or mode&2 else np.array(K)
                        if ow: mode|=4; K=None
                        if len(g)>8 and float(g[8])!=0 and K is None and not mode&8 and max(abs(x) for x in u['a'])<1: no.append((f,st,j,'a dissolving body, nothing to change')); out.append(l); i+=1; continue
                        ab=(*u['a'],1.)
                        if u['a'][1]>5:
                            if o['layer'] not in SP: SP[o['layer']]=spread(o['layer'],o.get('age',(0,.6))[1]); print('   off the body:',o['layer'],[round(x,3) for x in SP[o['layer']]])
                            ab=SP[o['layer']][:3]
                        ln='On %.4g %.4g %.3g %.4g %.4g %d %.4g'%(*ab,*u['r'],mode,u['pull'])+(' %d '%len(KT)+' '.join('%g %.4g'%(a,b) for a,b in zip(KT,K)) if K is not None else ' 0')
                        if not ow:
                            t0=[float(w[40+10*q]) for q in range(nk)]; mv=np.array([[float(w[40+10*q+c]) for c in(7,8,9)] for q in range(nk)])
                            if mode&2: mv[:]=0; a_,b_=u['start']; w[10:16]=['%.4g'%x for c in(0,2,1) for x in(a_[c],b_[c])]
                            else:
                                if u['pull']: mv-=mv[0]
                                mv[:,1]-=np.interp(t0,KT,y)
                                if K is None and u['way'] is not None and np.abs(u['way']).max()<.5: mv[:]=0
                            for q in range(nk): w[47+10*q:50+10*q]=['%.4g'%x for x in mv[q]]
                            a_,b_=u['speed']; w[18:20]=['%.4g'%a_[2],'%.4g'%b_[2]]
                            if mode&2: w[16:22]=['0']*6
                            l=' '.join(w)
                        out.append(l); out.append(t[i+1]); out.append(ln); i+=2; n+=1; C[mode]=C.get(mode,0)+1; continue
            out.append(l); i+=1
        T[f]=out
        if '\n'.join(out)!='\n'.join(t): open(D+f,'w',encoding='utf8',newline='').write('\n'.join(out)); print(f,'written')
    print(n,'rows with a line of their own; modes',C); import collections; print('left as they are:',collections.Counter(x[3].split(' 0.')[0].split(' 1.')[0].split(' -')[0] for x in no)); return no
if __name__=='__main__':
    os.chdir(R+'out'); w=sys.argv[1]; only=sys.argv[2:]
    if w=='write':
        for x in write(only[0]): print('   ',*x) if '-v' in only else None
        sys.exit()
    if w=='axes':
        from multiprocessing import Pool
        A=pickle.load(open(OUT,'rb')); J=[(o['layer'],o.get('age',(0,.6))[1]) for o in A.values()]; Q={}; t=time.time()
        with Pool(int(os.environ.get('NP','1')),maxtasksperchild=30) as p:
            for k,o in p.imap_unordered(axes,J): Q[k]=o
        pickle.dump(Q,open(R+'out/skin_axes.pkl','wb')); print(len(Q),'layers',round(time.time()-t),'s')
    elif w=='run':
        from multiprocessing import Pool
        with contextlib.redirect_stdout(io.StringIO()):
            K={}
            for r in rows():
                if only==['rest']: break
                if only and r['set'].split(':')[-1].replace('__full','') not in only: continue
                try: e=layer(tuple(r['layer'])); K.setdefault(key(e),[]).append(tuple(r['layer']))
                except Exception as x: K.setdefault(('?',repr(x)[:60]),[]).append(tuple(r['layer']))
        if only==['rest']:
            A=pickle.load(open(OUT,'rb')); ok=lambda o:sum(1 for x in o['birth'].get('id',[]) if x)>=12
            for r in rows():
                e=layer(tuple(r['layer'])); q=key(e)
                if not(q in A and ok(A[q])): K.setdefault(q,[]).append(tuple(r['layer']))
        J=[(v[0],24) for k,v in K.items() if k[0]!='?']; print(len(J),'different layers of',sum(map(len,K.values())),'rows; not found:',[v for k,v in K.items() if k[0]=='?'][:5],flush=True); t=time.time()
        A=pickle.load(open(OUT,'rb')) if only and os.path.exists(OUT) else {}
        with Pool(int(os.environ.get('NP','1')),maxtasksperchild=6) as p:
            for k,o in p.imap_unordered(job,J): o['rows']=sorted(set(K[k])); A[k]=o; print(o['layer'],o['s'],'s',o.get('err',''),flush=True)
        pickle.dump(A,open(OUT,'wb')); print(round(time.time()-t),'s')
    else:
        import numpy as np
        A=pickle.load(open(OUT,'rb'))
        for k,o in A.items():
            if only and not any(q[0] in only for q in o['rows']): continue
            B=o['birth']; I=[i for i in range(len(B['id'])) if all(B[f][i] for f in FR)]; nm='%s | %s'%o['rows'][0]+(' +%d'%(len(o['rows'])-1) if len(o['rows'])>1 else '')
            if not I: print(nm,o['prog'],'no birth',o.get('err','')); continue
            D={f:np.array([B[f][i] for i in I]) for f in FR}; s={f:D[f][:,:3]-np.array(C0) for f in FR}; v={f:D[f][:,4:7] for f in FR}
            def dec(q): return (q['id']+q['z']-q['x']-q['y'])/4,(q['id']+q['y']-q['x']-q['z'])/4,(q['id']+q['x']-q['y']-q['z'])/4,(q['id']+q['x']+q['y']+q['z'])/4
            f3=lambda a:'[%s]'%' '.join('%.3f..%.3f'%(x,y) if y-x>5e-4 else '%.3f'%x if abs(x)>5e-4 else '0' for x,y in zip(a.min(0),a.max(0)))
            for nn,q in(('start',s),('speed',v)):
                N,B_,T,W=dec(q); print(nm if nn=='start' else '     ',o['prog'] if nn=='start' else '',nn,'n',f3(N),'b',f3(B_),'t',f3(T),'world',f3(W),'side-check',f3(q['side']-W))
            print('      births',len(I),'of',len(B['id']),'life %.2f..%.2f'%(D['id'][:,8].min(),D['id'][:,8].max()),'goes with the body',o['follow'],'with the emitter',o.get('carried'),o.get('err',''))
            for sd,L,(a,b) in o['way'][:2]: print('      way %.2fs'%L,' '.join('(%.2f %.2f %.2f|%.2f %.2f %.2f)'%(*np.subtract(a[j][1],a[0][1]),*np.subtract(b[j][1],b[0][1])) for j in range(0,min(len(a),len(b)),max(1,len(a)//5))))
            print('      peak opacity eye/normal',{'%s %s'%k:[round(x,3) for x in r] for k,r in o['eye'].items()})
