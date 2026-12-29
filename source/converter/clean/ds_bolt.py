import sys,os,re,math,struct
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; KN=11
for q_ in(R+'clean',R+'out',R+'tools'):
    if q_ not in sys.path: sys.path.append(q_)
def begin():
    import ds_strip as S; S.begin(); import fx2_place as FP; return S,FP,sys.modules['fx2_sim']
def layers(n):
    S,FP,Z=begin(); o=[]
    try: E=FP.emitters(n)
    except Exception: return o
    for e in E:
        w=S.block(e); k=struct.unpack_from('<i',e['raw'],0x1c)[0]
        if w and w[14]&1 and w[14]&0x200 and 0<=k<len(E): o.append((k,e['i'],e['name'],e['tex'][0].rsplit('.',1)[0],round(w[2]),round(w[3]),struct.unpack_from('<I',E[k]['raw'],0x18)[0],struct.unpack_from('<I',e['raw'],0x18)[0]))
    return o
def child(Z,FP,c,p,now,T,fr,A=None):
    from fx2_t1 import mats
    def pre(m):
        mats(dict(T,par=FP.par(c)))(m); m.u(3,0,5); m.u(7,0,0); m.u(7,4,1); m.f(7,8,1.); m.u(25,0,0); m.u(5,0,100000); m.f(25,8,fr)
        for o,x in p.items(): m.u(27,o,x)
    m,g=Z.go(c,1,now,part=p,pre=pre); z=next((x for x in g.values() if 100 in x and 32 in x),None); f=FP.fl
    return None if z is None else [100*f(z.get(0,0)),100*f(z.get(8,0)),100*f(z.get(4,0)),100*f(z.get(32,0)),f(z.get(72,0)),f(z.get(76,0)),f(z.get(16,0)),f(z.get(20,0)),f(z.get(24,0)),f(z.get(36,0)),f(z.get(64,0)),f(z.get(68,0)),f(z.get(80,0))]
WANT=('mindflayer_paralysis','mindflayer_paralysis_impact','stormbeast_shockwave_swing_stormking_015037','fools_idol_trap_rune_beams_01','anti_magic_electricity_beam_02','anti_magic_electricity_radial_01')
FAST=9.
def quiet():
    import contextlib,io; return contextlib.redirect_stdout(io.StringIO())
def shape(a):
    n,k,i,seeds=a; O=[]
    with quiet():
        S,FP,Z=begin(); E=FP.emitters(n); e,c=E[k],E[i]; [(FP.static(q),FP.env(q)) for q in(e,c)]
        for s in seeds:
            T={'u':.5,'start':19990,'scale':(1.,1.,1.),'burst_index':-1,'cam':6.,'frac':(s*.618034)%1,'par':FP.par(e)}
            try: P,o=Z.track(e,20.,T,seed=s,idx=(s*37)%64,dt=1/60,maxs=1.2)
            except Exception: continue
            if not P or len(o)<4: continue
            L=FP.fl(P[32]); q=o[min(len(o)-1,3)]; C=[child(Z,FP,c,q[1],20.+q[0],T,f/(KN-1)) for f in range(KN)]
            if any(x is None for x in C): continue
            t=[(o[min(len(o)-1,int(L*60*g/8))]) for g in range(9)]; A=[(min(1.,x[0]/L),child(Z,FP,c,x[1],20.+x[0],T,.5)) for x in t]; O.append((L,[x[:3] for x in C],[(a,x[3],x[6:9],x[4],x[5]) for a,x in A if x]))
    return (n,k,i),O
def flight(a):
    n,ks=a; O=[]
    with quiet():
        S,FP,Z=begin(); from fx2_t1 import mats; fl=FP.fl; E=FP.emitters(n); dt=1/60; t0=20.
        def T(e,t): x=FAST*(t-t0); y=x-FAST*dt; return {'u':.5,'start':int(1000*t0),'scale':(1.,1.,1.),'burst_index':0,'cam':6.,'frac':.3,'dt':dt,'par':FP.par(e),0:(0.,0.,x),48:(0.,0.,-x),96:(0.,0.,y),144:(0.,0.,-y)}
        for a_,b_,c_ in ks:
            A,B,C=E[a_],E[b_],E[c_]; [(FP.static(q),FP.env(q)) for q in(A,B,C)]; g=Z.spawn(A,t0+.001,T(A,t0+.001),seed=3,idx=0)[1]; P=next(dict(x) for x in g.values() if 28 in x and 32 in x); off=math.sqrt(sum(fl(P.get(o,0))**2 for o in(36,40,44))); at=[]; bow=[]; W=Lf=0; col=None
            for m_ in range(1,64):
                t=t0+m_*dt; h=Z.go(A,2,t,part=P,pre=mats(T(A,t)))[1]; P={**P,**(h.get('?2700') or h.get('?2400') or {})}
                def pre(m,P=P,t=t):
                    mats(T(B,t))(m); m.u(3,0,3+m_); m.u(7,0,0); m.u(7,4,1); m.f(7,8,1.); m.u(25,0,0); m.u(5,0,100000); [m.u(27,o,x) for o,x in P.items()]
                k=Z.go(B,1,t,part=P,pre=pre)[1]; Q=next((dict(x) for x in k.values() if 28 in x and 32 in x),None)
                if not Q: continue
                x0,x1,x2=(child(Z,FP,C,Q,t,T(C,t),f) for f in(0.,.5,1.))
                if None in(x0,x1,x2): continue
                at.append(round(x0[1])); bow.append(math.dist([(p+q)/2 for p,q in zip(x0[:3],x2[:3])],x1[:3])); W=x1[3]; Lf=fl(Q[32]); col=x1[6:9]; run=math.dist(x0[:3],x2[:3])
            O.append(((a_,b_,c_),dict(step=round(run),off=100*off,bow=max(bow),life=Lf,w=W,rgb=col,n=len(set(at)))))
    return n,O
def measure(m=48):
    import ds_fx as F
    with quiet(): L={n:layers(n) for n in WANT}; S,FP,Z=begin(); U={n:[struct.unpack_from('<i',e['raw'],0x1c)[0] for e in FP.emitters(n)] for n in WANT}
    J=[]; H=[]
    for n,l in L.items():
        far=[(U[n][k],k,i) for k,i,*_ in l if U[n][k]>=0]; J+=[(n,k,i,list(range(1+q,m+1,4))) for k,i,*_ in l if U[n][k]<0 for q in range(4)]
        if far: H.append((n,far))
    R={}
    for a,o in F.pool(_job,[(0,x) for x in J]+[(1,x) for x in H],'bolts'):
        if a[0]=='far': R[a]=o
        else: R.setdefault(a,[]).extend(o)
    return L,R
def _job(a): return shape(a[1]) if a[0]==0 else (lambda r:(('far',r[0]),r[1]))(flight(a[1]))
G=lambda v:'%.4g'%v
def curve(O):
    K=[]
    for g in range(9):
        X=[o[2][g] for o in O if len(o[2])>g]; K.append((g/8,sum(x[1] for x in X)/len(X),[sum(x[2][c] for x in X)/len(X) for c in range(3)]))
    top=max(max(k[2]) for k in K) or 1.; best=max(K,key=lambda k:max(k[2]))[2]; V=[(o[2][q][3]*3+0*q,round(o[2][q][4]*12-.5)) for o in O for q in range(len(o[2]))]
    return [(t,w,max(c)/top,best) for t,w,c in K],len(set(V))
def rate(O):
    n=c=0
    for o in O:
        f=[(round(x[4]*12-.5)%12)*3+round(x[3]*3)%3 for x in o[2]]; n+=len(f)-1; c+=sum(p!=q for p,q in zip(f,f[1:]))
    return c/max(1,n)
def row(w,keys,n=None,life=None,fps=0.):
    h=w[:39]; h[4]='0'; h[10:22]=['0']*12; h[22]=h[23]='1'; h[24]=h[25]=G(fps); h[26]=h[27]='0'
    if n: h[7]=str(n)
    if life: h[8]=h[9]=G(life)
    return ' '.join(h+[str(len(keys))]+[' '.join([G(t),G(b),G(b),G(o),*map(G,c),'0','0','0']) for t,b,o,c in keys]+['0','1','0'])
def put(d,L,R):
    F_=[f for f in('fxg.txt','fxg_all.txt','fxg_tk.txt','fxg_magic.txt','fxmore.txt') if os.path.exists(d+f)]; done={}
    for f in F_:
        T=open(d+f,encoding='utf8').read().split('\n'); out=[]; j=0; c=''; seen=0; hit=False
        while j<len(T):
            l=T[j]; w=l.split(' ')
            if w[0]=='C': c=re.sub('_(live|blaze)$','',w[1].strip().split(':')[-1]); seen=0
            elif w[0]=='K': c=''
            if w[0]!='E' or c not in L or not any(w[1]==x[3] for x in L[c]): out.append(l); j+=1; continue
            q=j+1
            while q<len(T) and T[q][:2] not in('E ','C ','K ') and T[q].strip(): q+=1
            more=[z for z in T[j+1:q] if z[:3] not in('Bo ','St ','X 4')]; near=[x for x in L[c] if (c,x[0],x[1]) in R]; far=R.get(('far',c),[]); x=seen; seen+=1; j=q
            if x<len(near) and (O:=R[c,near[x][0],near[x][1]]):
                K,_=curve(O); fps=36. if rate(O)>.5 else 0.; more=['G '+' '.join([*z.split(' ')[1:6],'0',*z.split(' ')[7:]]) if z[:2]=='G ' else z for z in more]
                out+=[row(w,K,fps=fps)]+more+['Bo %d '%KN+' '.join('%.4g'%v for o in O for p in o[1] for v in p)]; done[c,x]=len(O); hit=True
            elif len(near)<=x<len(near)+len(far):
                a,o=far[x-len(near)]; out+=[row(w,[(0.,o['w'],1.,o['rgb']),(1.,o['w'],0.,o['rgb'])],n=int(o['life']*FAST*100/max(50,o['step']))+2,life=o['life']),'G 0 0 0 0 0 0 -1 0 0','Bo 0 %s %s %s'%(G(o['step']),G(o['off']),G(o['bow']))]; done[c,x]=o; hit=True
            else: out+=[l]+T[out and q-len(more):q] if False else [l]+more
        if hit: open(d+f,'w',encoding='utf8',newline='\n').write('\n'.join(out))
    bell(d); return done
def bell(d):
    n=0
    for f in('fxg_all.txt','fxg.txt','fxmore.txt'):
        if not os.path.exists(d+f): continue
        T=open(d+f,encoding='utf8').read().split('\n'); k=''
        for j,l in enumerate(T):
            w=l.split(' ')
            if w[0]=='K': k=w[1].strip()
            elif w[0]=='L' and k=='wmore_mindflayer_knockdown' and w[5:8]==['1','1','1']:
                import lt_dump as X, ds_late as DL; X.CUT=6000; A=X.B.tree('E:/DemonsSouls/data/other/particles/character/c4030_mindflayer/_cmn/mindflayer_knockdown.cgpr'); z=next(X.comp(c)[2] for x in A for c in x.c if X.comp(c)[1]=='Point'); e=z['#fda8fc66']['ColorEvaluator']; V=[DL.curve(e[q]['#a6d90da4']) for q in 'RGB']; w[5:8]=[G(v[0][1]) for v in V]; T[j]=' '.join(w)+'\nLc %d '%len(V[0])+' '.join('%s %s %s %s'%(G(V[0][h][0]),*[G(v[min(h,len(v)-1)][1]) for v in V]) for h in range(len(V[0]))); n+=1
        if n: open(d+f,'w',encoding='utf8',newline='\n').write('\n'.join(T)); break
    print('lamp of the bell',n)
def main():
    L,R=measure(); done=put(D,L,R); print('lightning',len(done),'layers',{k:(v if isinstance(v,int) else 'path') for k,v in done.items()}); assert len(done)>=14,'the lightning could not be read'
if __name__=='__main__':
    import ds_bolt as M_
    a_=sys.argv[1:]
    if len(a_)>1 and a_[0]=='test':
        import time,pickle; t=time.time(); Z=M_.measure(); pickle.dump(Z,open(a_[1],'wb')); print(round(time.time()-t),'s'); [print(k,len(v),v if k[0]=='far' else [G(x[0]) for x in v[:4]],'' if k[0]=='far' else 'changes %.2f'%M_.rate(v)) for k,v in Z[1].items()]
    elif len(a_)>1 and a_[0]=='put': import pickle; print(M_.put(a_[1],*pickle.load(open(a_[2],'rb'))))
    else: M_.main()
