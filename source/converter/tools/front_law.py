import sys,os,io,contextlib,struct,random,math,pickle,time
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools']; A=sys.argv[1:]; sys.argv=['x']; OUT=R+'out/front_law.pkl'
import numpy as np
def own(K,r):
    k=tuple(r['layer']); s0=r['set'].split(':')[-1].replace('__full',''); s0=s0[6:] if s0.startswith('wmore_') else s0
    for n in (k[1],*({'wisps':('soul_wisps','Your Emitter Name'),'Your Emitter Name':('wisps','soul_wisps')}.get(k[1],()))):
        try:
            with contextlib.redirect_stdout(io.StringIO()): e=K.layer((s0,n))
            if e: return s0,n
        except Exception: pass
    return k
def rows():
    O=[]
    with contextlib.redirect_stdout(io.StringIO()): import skin_normal as K
    for r in pickle.load(open(R+'out/next/swirl/rowlayer.pkl','rb')):
        g=r.get('G')
        if not g or len(g)<8 or g[3]<=0 or not r.get('layer') or g[7]==0: continue
        O.append((r['file'],r['set'],r['no'],own(K,r),g[6]/100,g[7]/100,g[0],int(float(r['row'][7])),float(r['row'][9])))
    return O
def one(a):
    k,R0,Rv,L1=a; t0=time.time()
    with contextlib.redirect_stdout(io.StringIO()):
        import skin_normal as K, probe as PB, fx2_sim as S
        e=K.layer(k); S.meshbind=K.mb; fl=PB.fl; cbs=struct.unpack_from('<I',e['raw'],0)[0]; par=PB.par(e)
    def T(rnd,C,now,age):
        fs=rnd.random(); K.CUR.update(C=C,q=K.enc(K.FR['id']))
        def pre(m):
            for q in range(cbs,cbs+4096,4): m.u(2,q,0)
            m.f(3,0,fs)
        return {'u':.5,'cam':8.,'par':par,'burst_index':-1,'start':int(1000*(now-age)),'frac':rnd.random(),'pre':pre}
    def born(sd,D,F):
        rnd=random.Random(sd); v=np.array([rnd.gauss(0,1) for _ in range(3)]); v/=np.linalg.norm(v); C=tuple(v*D); age=(F-R0)/Rv; now=20.+sd*.0137
        with contextlib.redirect_stdout(io.StringIO()): m,g=S.spawn(e,now,T(rnd,C,now,age),sd,rnd.randrange(64))
        P=next((g[q] for q in('?2700','?2400') if q in g and 28 in g[q] and 32 in g[q]),None) or next((x for q,x in g.items() if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and q=='?2300')),None)
        if not P or not fl(P.get(32,0))>0: return None
        p=np.array([fl(P.get(c,0)) for c in(0,4,8)]); return float(p@v),float(np.linalg.norm(p-(p@v)*v)),age,fl(P[32])
    O=[]; n=0; q=random.Random(5); lo,hi=(max(.15,R0+.02*Rv),max(.15,R0)+min(8.,Rv*5)) if Rv>0 else (.3,max(.6,min(R0-.05,8.)))
    def pick(near):
        F=q.uniform(lo,hi); return F*math.exp(q.uniform(-.12,.5) if not near else q.uniform(0,.12)),F
    for sd in range(1,2401):
        D,F=pick(sd%2 if sd>300 else 0); n+=1; b=born(sd,D,F); O.append((D,F,b)); m=sum(1 for x in O if x[2]) if n%60==0 else 0
        if n%60==0 and (m>=(150 if k[1]!='glow' else 260) or (n>=1200 and m<4) or (n>=1800 and m>=14)): break
    ok=[(D,F,*b) for D,F,b in O if b]
    if len(ok)<6: return k,dict(kind='?',births=len(ok),tries=n,sec=time.time()-t0)
    X=np.array(ok); s=X[:,2]/X[:,0]; r=dict(tries=n,births=len(ok),side=float(X[:,3].max()),life=(float(X[:,5].min()),float(X[:,5].max())),prog=e['prog'],pool=struct.unpack_from('<I',e['raw'],0x18)[0],X=X,O=[(D,F,bool(b)) for D,F,b in O])
    if np.abs(s-1).max()<.03:
        r['kind']='skin'; Z=[]
        for sd in range(1,260):
            F=q.uniform(lo,hi); D=max(.1,F+q.uniform(0,1.2)*Rv); tf=(D-R0)/Rv; tb=max(.02,(F-R0)/Rv); rnd=random.Random(sd+999); C=(0,D,0); now=20.+sd*.0137
            with contextlib.redirect_stdout(io.StringIO()): P,t=PB.track(e,now,T(rnd,C,now,tb),seed=sd,idx=rnd.randrange(64),dt=1/60,maxs=min(L1,4.)+.05)
            if not P or not fl(P.get(32,0))>0 or not t: continue
            L=fl(P[32]); Z.append((D,tb,tf,L,[(float(x[0]),float(x[2]['op']) if x[2] else 0.,float(x[2]['w']) if x[2] else 0.) for x in t]))
            if len(Z)>=14: break
        r['Z']=Z
    else:
        d=X[:,2]-X[:,1]; r['kind']='inside'; m=(d.max()-d.min())/(len(d)-1); r['e']=(float(d.min()-m),float(d.max()+m)); r['pct']=[float(x) for x in np.percentile(d,[2,10,25,50,75,90,98])]; E=0.
        for D,F,b in O: l_,h_=max(0,F+r['e'][0]),min(D,F+r['e'][1]); E+=max(0,h_-l_)/D
        r['share']=len(ok)/max(E,1e-6)
    r['sec']=time.time()-t0; return k,r
def tool(k):
    with contextlib.redirect_stdout(io.StringIO()):
        import skin_normal as K, probe as PB, fx2_sim as S
        e=K.layer(k); S.meshbind=K.mb; fl=PB.fl; cbs=struct.unpack_from('<I',e['raw'],0)[0]; par=PB.par(e)
    def born(sd,D,age):
        if age<=0: return None
        rnd=random.Random(sd); v=np.array([rnd.gauss(0,1) for _ in range(3)]); v/=np.linalg.norm(v); C=tuple(v*D); now=20.+sd*.0137; fs=rnd.random(); K.CUR.update(C=C,q=K.enc(K.FR['id']))
        def pre(m):
            for q in range(cbs,cbs+4096,4): m.u(2,q,0)
            m.f(3,0,fs)
        t={'u':.5,'cam':8.,'par':par,'burst_index':-1,'start':int(1000*(now-age)),'frac':rnd.random(),'pre':pre}
        with contextlib.redirect_stdout(io.StringIO()): m,g=S.spawn(e,now,t,sd,rnd.randrange(64))
        P=next((g[q] for q in('?2700','?2400') if q in g and 28 in g[q] and 32 in g[q]),None) or next((x for q,x in g.items() if 28 in x and 32 in x and not(max(x)>=112 and 64 in x and q=='?2300')),None)
        if not P or not fl(P.get(32,0))>0: return None
        return fl(P[32]),float(np.array([fl(P.get(c,0)) for c in(0,4,8)])@v)
    return born
def edges(k,R0,Rv,want=8,tries=900):
    born=tool(k); O=[]; q=random.Random(3); t0=time.time(); n=0
    for sd in range(1,tries):
        t=max(0.,-R0/Rv)+q.uniform(.25,2.5) if Rv>0 else q.uniform(.25,max(.5,(R0-.6)/-Rv)); F=R0+Rv*t; D=max(.12,F+q.uniform(0,.35)*abs(Rv)) if Rv>0 else F*q.uniform(.95,1.4); n+=1; b=born(sd,D,t)
        if not b: continue
        def ed(D,t,up):
            a=t; st=.05
            for _ in range(12):
                c=a+up*st
                if c>0 and born(sd,D,c): a=c; st*=2
                else: break
            else: return None
            lo,hi=a,a+up*st
            for _ in range(11):
                m=(lo+hi)/2
                if m>0 and born(sd,D,m): lo=m
                else: hi=m
            return lo
        e0,e1=ed(D,t,-1),ed(D,t,1)
        if e0 is None or e1 is None or e0<.004: continue
        D2=D*1.06; tm=(e0+e1)/2; s=None
        for g in np.linspace(.2,1.,17):
            t2=tm+g*(D2-D)/Rv
            if t2>0 and born(sd,D2,t2):
                f0,f1=ed(D2,t2,-1),ed(D2,t2,1)
                if f0 is not None and f1 is not None: s=((f0+f1)/2-tm)*Rv/(D2-D)
                break
        O.append((D,e0,e1,s,b[0],b[1]/D))
        if len(O)>=want: break
    return O,n,time.time()-t0
OUT2=R+'out/front_exact.pkl'
def exact(a):
    k,R0,Rv,old=a; t0=time.time()
    try: O,n,sec=edges(k,R0,Rv,6,2600 if R0>1.5 and Rv>0 else 900)
    except Exception as x: return k,dict(err=repr(x)[:200])
    if len(O)<2: return k,dict(err='%d births in %d tries'%(len(O),n))
    kind='skin' if all(abs(o[5]-1)<.03 for o in O) and k[1].startswith('glow') else 'inside'; W=float((np.max if Rv<0 else np.median)([o[2]-o[1] for o in O])); sh=[o[3] if kind=='skin' else o[5] for o in O]
    mid=[s*o[0]-(R0+Rv*(o[1]+o[2])/2) for o,s in zip(O,sh) if s]; m=float(np.median(mid)); r=dict(kind=kind,sec=W,mid=m,win=(m-abs(Rv)*W/2,m+abs(Rv)*W/2),spread=float(np.ptp(mid)))
    if old is not None and len(old)>=60: life=old
    else:
        born=tool(k); q=random.Random(11); life=list(old) if old is not None else []; life+=[o[4] for o in O]
        for sd in range(5000,7200):
            if Rv>0: z=max(0.,-R0/Rv); t=z+q.uniform(.02,1.); F=R0+Rv*t; D=max(F,.02)*q.uniform(1.,1.25)+(.1*Rv if R0<.5 else 0)
            else: t=q.uniform(.2,max(.4,(R0-.8)/-Rv)); D=(R0+Rv*t)*q.uniform(1.,1.2)
            b=born(sd,D,t)
            if b: life.append(b[0])
            if len(life)>=90 or time.time()-t0>75: break
    r['life']=[float(x) for x in np.percentile(life,np.arange(0,101,10))]; r['n']=len(life); r['s']=round(time.time()-t0,1); return k,r
def write(who,v=False):
    import collections
    with contextlib.redirect_stdout(io.StringIO()): import skin_normal as K, fxmiss_sim as MV
    Z=pickle.load(open(OUT2,'rb')); Q=pickle.load(open(OUT,'rb')); D=R+'out/next/%s/src/Content/Ds/Data/'%who; X=pickle.load(open(R+'out/skin_axes.pkl','rb')); SN={}; by={}; no=collections.Counter(); n=0; done=[]
    for o in pickle.load(open(K.OUT,'rb')).values():
        for q in o['rows']: SN[q]=o
    for r in pickle.load(open(R+'out/next/swirl/rowlayer.pkl','rb')): by.setdefault((r['file'],r['set']),[]).append(r)
    for f in sorted({f for f,_ in by}):
        if not os.path.exists(D+f): continue
        t=open(D+f,encoding='utf8',newline='').read().split('\n'); st=None; seen={}; out=[]; i=0
        while i<len(t):
            l=t[i]; w=l.split()
            if w and w[0]=='C': st=w[1] if len(w)>1 else None
            if w and w[0]=='In': i+=2 if i+1<len(t) and t[i+1].startswith('On ') else 1; continue
            if w and w[0]=='E' and st:
                j=seen.get(st,0); seen[st]=j+1; rs=by.get((f,st),[]); r=rs[j] if j<len(rs) and rs[j]['row'][1]==w[1] else None; g=t[i+1].split() if i+1<len(t) else []
                if r and r.get('layer') and g and g[0]=='G' and len(g)>8 and g[4]=='1' and float(g[8])!=0:
                    k=own(K,r); z=Z.get(k); why=None
                    if not z or 'err' in z: why='not measured'
                    else:
                        with contextlib.redirect_stdout(io.StringIO()):
                            e=K.layer(k); q=[MV.rate2(e,a) for a in(.1,.5,1.,2.)]
                        if min(q)<=0 or max(q)>min(q)*1.01: why='its rate changes %s'%[round(x) for x in q]
                    if why: no[why.split(' [')[0]]+=1; done.append((f,st,j,k,why))
                    else:
                        R0,Rv=float(g[7])/100,float(g[8])/100; glow=k[1].startswith('glow'); F0=100*(R0-(z['sec']/2*Rv if glow else 0))
                        W=z['sec']*abs(Rv)*100; e0,e1=(0,W) if Rv>0 else (-W,0)
                        pool=struct.unpack_from('<I',e['raw'],0x18)[0]; w[7]=str(pool); w[8]='%.4g'%z['life'][0]; w[9]='%.4g'%z['life'][-1]; g[1]='%.6g'%q[1]; g[9:]=['0']+(g[10+2*int(g[9]):] if len(g)>9 else []); g[2]='0'; ln=['In %d %.5g %.5g %.4g %.4g %d '%(2 if glow else 1,F0,Rv*100,e0,e1,len(z['life']))+' '.join('%.4g'%x for x in z['life'])]
                        if glow:
                            nk=int(float(w[39])); op=float(np.median([max(x[1] for x in q_[4]) for q_ in Q[k]['Z']])) if Q.get(k,{}).get('Z') else max(float(w[43+10*a]) for a in range(nk)); c=max(([float(w[44+10*a+b]) for b in range(3)] for a in range(nk)),key=sum)
                            for a in range(nk): w[43+10*a]='%.4g'%op; w[44+10*a:47+10*a]=['%.4g'%x for x in c]; w[47+10*a:50+10*a]=['0']*3
                            o=SN.get(k); u=K.rule(o,X.get(o['layer'])) if o else None; ln.append('On 0 0 1 1 1 %d %.4g 0'%(8 if u is None else u['mode']&8,u['pull'] if u else 7.5))
                        out+=[' '.join(w),' '.join(g)]+ln; i+=2; n+=1; done.append((f,st,j,k,ln[0][:60]+(' | '+ln[1] if glow else ''))); continue
            out.append(l); i+=1
        if '\n'.join(out)!='\n'.join(t): open(D+f,'w',encoding='utf8',newline='').write('\n'.join(out)); print(f,'written')
    print(n,'rows by the law of the front; left as they are:',dict(no))
    if v:
        for x in done: print('  ',*x)
if __name__=='__main__':
    os.chdir(R+'out'); w=A[0]; only=A[1:]
    if w=='write': write(only[0],'-v' in only); sys.exit()
    if w=='exact':
        from multiprocessing import Pool
        Q=pickle.load(open(OUT,'rb')); Z=pickle.load(open(OUT2,'rb')) if os.path.exists(OUT2) else {}; J={}
        for r in rows():
            if r[3] not in J and ('err' in Z.get(r[3],{'err':1}) or Z[r[3]]['n']<60 if not only else any(o in r[1] for o in only)): J[r[3]]=(r[3],r[4],r[5],[float(x) for x in Q[r[3]]['X'][:,5]] if 'X' in Q.get(r[3],{}) else None)
        F=('non_c0000','false_allant_death','vanguard','phalanx','tower_knight','penetrator','false_allant_head','blackphantom_dregling','blackphantom_boletaria','blackphantom_fat','red_dragon','blue_dragon'); W=sorted(J.values(),key=lambda v:(next((i for i,f in enumerate(F) if v[0][0].startswith(f)),99),v[3] is None)); print(len(W),'layers',flush=True)
        with Pool(int(os.environ.get('NP','1')),maxtasksperchild=10) as p:
            for k,r in p.imap_unordered(exact,W):
                Z[k]=r; pickle.dump(Z,open(OUT2,'wb')); print('%s:%s'%k,r.get('err') or '%s seen %.3f s, middle %.3f, window %.3f..%.3f (scatter %.3f), lives %s of %d, %.0f s'%(r['kind'],r['sec'],r['mid'],*r['win'],r['spread'],[round(x,2) for x in r['life']],r['n'],r['s']),flush=True)
        sys.exit()
    if w=='run':
        from multiprocessing import Pool
        old=pickle.load(open(OUT,'rb')) if os.path.exists(OUT) else {}; J={}; TODO=[r for r in rows() if not only or any(o in r[1] for o in only)]
        if not only: old={}
        for r in TODO:
            if r[3] not in old or only: J.setdefault(r[3],(r[3],r[4],r[5],r[8]))
        FIRST=('non_c0000','false_allant','vanguard','phalanx','tower_knight','penetrator','blackphantom_dregling','blackphantom_boletaria','red_dragon','blue_dragon'); W=sorted([v for v in J.values() if not(v[0][1] in('sparks','clouds') and (v[0][0],'peel') in J and not only)],key=lambda v:next((i for i,f in enumerate(FIRST) if v[0][0].startswith(f)),99))
        print(len(W),'of',len(J),'layers of',len(TODO),'rows',flush=True)
        with Pool(int(os.environ.get('NP','1')),maxtasksperchild=12) as p:
            for k,r in p.imap_unordered(one,W):
                old[k]=r; print('%s:%s'%k,{q:v for q,v in r.items() if q not in('X','O','Z')},flush=True); pickle.dump(old,open(OUT,'wb'))
    else:
        for k,r in sorted(pickle.load(open(OUT,'rb')).items()):
            if not only or any(o in k[0] for o in only): print('%s:%s'%k,{q:(v if not isinstance(v,float) else round(v,3)) for q,v in r.items() if q not in('X','O','Z')})
