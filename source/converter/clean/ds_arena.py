import os,sys,re,struct,math
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
for q_ in(R+'clean',R+'out',R+'tools'):
    if q_ not in sys.path: sys.path.append(q_)
if 'fx2_names' not in sys.modules: import types; m_=types.ModuleType('fx2_names'); m_.rooms=[]; m_.props=lambda *a,**k: {}; sys.modules['fx2_names']=m_
AT={'tk':('m02_01','c5010',48.0),'fl':('m06_01','c4050',-83.45),'oh':('m03_02','c6020',5.43)}; SPOT={'sp':(-177.,.05,144.),'sr':(60.,-1.1,-480.)}
RING='creature_kings_shield_vertical_shock_wave_towerknight_015002'
JOBS=[
 ('towerknight_shield_shock_wave_015011','tk',(-.09,2.35,-4.66),(0,1,2),.12,400),
 (RING,'tk',(-1.17,.61,-.84),(0,1),.12,100),
 ('creature_kings_shield_failing_to_rise_towerknight_014993','tk',(-1.1,.72,1.57),(5,),.12,96),
 ('old_hero_shockwave_attack','oh',(-.16,-.47,1.71),(0,2,3,4,5),.35,128),
 ('flamelurker_large_explosion_attack','fl',(.24,.23,1.79),(8,9,10,11),.12,96),
 ('flamelurker_small_explosion_attack','fl',(-.09,.17,4.61),(2,3,4,5),.12,96),
 ('flamelurker_smash_impact_attack','fl',(.25,.32,10.25),(4,),.12,128),
 ('armor_spider_fireball_explosion','sp',(0.,0.,0.),(0,1,2,3,4),.12,96),
 ('storm_ruler_locus','sr',(0.,0.,0.),(2,3,5,6),.25,128),
]
FLOOR={'towerknight_shield_shock_wave_015011':(0,1,2),RING:(0,1),'creature_kings_shield_failing_to_rise_towerknight_014993':(5,),'old_hero_shockwave_attack':(0,2,3,4,5)}
UPOUT=re.compile('soulray_sw_palm_lick')
HEELS=('tower_knight_heel_spray_1','tower_knight_l_heel_spray_2','tower_knight_l_heel_spray_3','tower_knight_r_heel_spray_2','tower_knight_r_heel_spray_3')
FILES=('fxg.txt','fxg_tk.txt','fxg_all.txt')
stem=lambda t:re.sub(r'(_weaker)?_(flow)?pfx.*$','',t.lstrip('&%@~').rsplit('.',1)[0])
def places():
    import ds_fx as F
    P=dict(SPOT)
    for k,(part,who,y) in AT.items(): x=F.mapplace(part,who); P[k]=(x[0],y,x[2])
    return P
TURN=((0.,1.,0.),(1.,0.,0.),(0.,0.,-1.)); STAND=(-15.57,49.2,440.); SPAN=3.; ROWS=161; NOW=20.; OLD=5.
def _stand(m):
    R=TURN; at=STAND; inv=[-sum(R[c][a]*at[c] for c in range(3)) for a in range(3)]
    for b in(0,96):
        for a in range(3):
            for c in range(3): m.f(6,b+16*a+4*c,R[a][c])
            m.f(6,b+16*a+12,at[a])
    for b in(48,144):
        for a in range(3):
            for c in range(3): m.f(6,b+16*a+4*c,R[c][a])
            m.f(6,b+16*a+12,inv[a])
    m.f(4,7612,at[0]); m.f(4,7628,at[1]); m.f(4,7644,at[2]+6)
    for b in(7648,7744):
        for a in range(3): m.f(4,b+16*a+12,-at[a]-(6 if a==2 else 0))
def _way(a): import ds_fx as F; return F._fway(a)
def _heel(a):
    import contextlib,ds_fx as F,numpy as np
    s,K=a; O=[]; R=np.array(TURN); at=np.array(STAND); M=12
    with contextlib.redirect_stdout(F.quiet):
        g=F.mesher(); FP=sys.modules['fx2_place']; e=FP.emitters(s)[0]; P=FP.par(e); fl=FP.fl; look=g['lookup'](e)
        for k in K:
            T=dict(field=look,u=.5,start=int(1000*(NOW-OLD-SPAN*((k*.6180339)%1))),par=P,scale=(1.,1.,1.),burst_index=-1,cam=20.,frac=(k*.7548)%1,pre=_stand); q=dict(seed=1001+k*7,idx=(k*37)%64)
            try:
                if not FP.pstate(g['spawn2'](e,NOW,dict(T),**q)[1]): continue
                _,o=g['track2'](e,NOW,dict(T),dt=1/60,maxs=.25,**q)
            except Exception: continue
            S=[(t,100*(R.T@(np.array([fl(Q[c]) for c in(0,4,8)])-at)),(100*q_['w'],100*q_['h'],q_['op'],*q_['rgb'][:3]) if q_ else None) for t,Q,q_,_ in o if Q and 0 in Q]; d=[n for n,x in enumerate(S) if x[2]]
            if len(S)<4 or not d: continue
            X=np.array([[p[0],p[2],p[1],*(v or (lambda n:(*n[:2],0.,*n[3:]))(S[min(d,key=lambda j:abs(j-n_))][2]))] for n_,(t,p,v) in enumerate(S)]); t=np.array([x[0] for x in S]); u=g['SD'][q['seed'],q['idx']]
            O.append((float(u[2]-u[3]/1000.-OLD),float(t[-1]),np.stack([np.interp(np.linspace(0,t[-1],M),t,X[:,c]) for c in range(9)],1).astype(np.float32)))
    return O
SPEAR=(('creature_kings_shield_spear_shines_towerknight_015012','015012',0,2400,24,0.,0.,2.2,''),('creature_kings_shield_spear_shines_towerknight_015012','015012',1,350,8,0.,1.5,1.2,'steady'),('creature_kings_shield_spear_shines_towerknight_015012','015012',2,14400,11,0.,2.,.7,'woven'),
 ('creature_kings_shield_spear_again_in_hand_towerknight_015013','015013',0,4800,10,0.,.5,.5,'woven'),('creature_kings_shield_spear_again_in_hand_towerknight_015013','015013',1,2400,14,0.,0.,1.2,''))
def _spear(a):
    import contextlib,ds_fx as F,numpy as np
    s,i,K,M,a0,a1,mx=a; O=[]
    with contextlib.redirect_stdout(F.quiet):
        g=F.mesher(); FP=sys.modules['fx2_place']; e=FP.emitters(s)[i]; P=FP.par(e); fl=FP.fl
        for k in K:
            age=a0+(a1-a0)*((k*.6180339)%1); T=dict(u=.5,start=int(1000*(NOW-age)),par=P,scale=(1.,1.,1.),burst_index=-1,cam=20.,frac=(k*.7548)%1); q=dict(seed=1001+k*7,idx=(k*37)%64)
            try:
                if not FP.pstate(g['spawn2'](e,NOW,dict(T),**q)[1]): continue
                _,o=g['track2'](e,NOW,dict(T),dt=1/60 if mx<1 else 1/30,maxs=mx,**q)
            except Exception: continue
            S=[(t,[100*fl(Q[c]) for c in(0,8,4)],(100*z['w'],100*z['h'],z['op'],*z['rgb'][:3]) if z else None) for t,Q,z,_ in o if Q and 0 in Q]; d=[n for n,x in enumerate(S) if x[2]]
            if len(S)<3 or not d: continue
            X=np.array([[*p,*(v or (lambda n:(*n[:2],0.,*n[3:]))(S[min(d,key=lambda j:abs(j-n_))][2]))] for n_,(t,p,v) in enumerate(S)]); t=np.array([x[0] for x in S]); u=g['SD'][q['seed'],q['idx']]
            O.append((max(0.,float(u[2]-u[3]/1000.)) if a1>a0 else 0.,float(t[-1]),np.stack([np.interp(np.linspace(0,t[-1],M),t,X[:,c]) for c in range(9)],1).tolist()))
    return O
def weave(O,ring):
    import numpy as np
    A=np.array([o[0] for o in O]); L=np.array([o[1] for o in O]); V=np.stack([o[2] for o in O]); S=V[:,0,:3]; n=8; H=[]
    for h in(0,1):
        if ring: C=np.median(S,0); q=np.nonzero((S[:,0]>C[0])==bool(h))[0]; x=S[q,2]
        else: m=np.median(S[:,2]); q=np.nonzero((S[:,2]>m)==bool(h))[0]; x=S[q,2]
        X=np.quantile(x,np.linspace(.02,.98,n)); H.append((q,x,X,max(1.,float(X[-1]-X[0])/n)))
    Z=[]
    for r in range(ROWS):
        a=SPAN*r/(ROWS-1); R=[]
        for h,(q,x,X,w) in enumerate(H):
            t=(a+h*SPAN*.43)%(2*SPAN); t=t if t<=SPAN else 2*SPAN-t; da=(A[q]-t)/.008
            for c in X: d=da*da+((x-c)/w)**2; b=np.argpartition(d,40)[:40]; W=np.exp(-.5*(d[b]-d[b].min())); W/=W.sum(); R.append((float(W@L[q[b]]),np.tensordot(W,V[q[b]],1).tolist()))
        for k in range(n):
            for h in(0,1): l,v=R[h*n+k]; Z.append((a,l,v))
    return Z
def drawn(O,span):
    import numpy as np
    A=np.array([o[0] for o in O]); L=np.array([o[1] for o in O]); V=np.array([o[2] for o in O],np.float32); S=V[:,0,:3]; C=np.median(S,0); y=S[:,1]; g=np.arctan2(S[:,2]-C[2],S[:,0]-C[0]); na,ns=26,6; n=int(round(span/.034))+1
    Y=np.quantile(y,np.linspace(.004,.996,na)); GA=np.stack([np.quantile(g[np.argsort(np.abs(y-c))[:max(60,len(y)//20)]],(np.arange(ns)+.5)/ns) for c in Y]); wy=np.maximum(8.,np.gradient(Y)*.45); Z=[]
    for r in range(n):
        a=span*r/(n-1); q=np.nonzero(np.abs(A-a)<.07)[0]; da=((A[q]-a)/.016)**2; Aq,Vq,Lq=q,V[q],L[q]
        for i,c in enumerate(Y):
            dy=((y[q]-c)/wy[i])**2
            for k in range(ns): x=(g[q]-GA[i,k]+np.pi)%(2*np.pi)-np.pi; d=da+dy+(x/.45)**2; b=np.argpartition(d,min(24,len(d)-1))[:24]; W=np.exp(-.5*(d[b]-d[b].min())); W/=W.sum(); Z.append((a,float(W@Lq[b]),np.tensordot(W,Vq[b],1).tolist()))
    return Z
LAND=('015008','015008g')
def _any(a):
    k,tag,x=a; return tag,(_way(x) if k=='way' else _spear(x) if k=='spear' else _heel(x))
def measure(only=None):
    import ds_fx as F, contextlib; P=places(); quiet=F.quiet; Z=[]; part=lambda A,n:[A[q::n] for q in range(n) if A[q::n]]; want=lambda s:not only or re.search(only,s); L1=[]; I_={}
    for s,k,o,L,sec,keep in JOBS:
        if not want(s): continue
        F.arena(); import fx_ways as W; at=tuple(a+b for a,b in zip(P[k],o)); PL={s:at}; W.PLACE.update(PL)
        with contextlib.redirect_stdout(quiet): E=W.prepare(s)[3]
        pics=[stem(e['tex'][0]) if e['tex'] else '' for e in E]
        for i in L:
            with contextlib.redirect_stdout(quiet): B=W.births(s,i,sec,1.)
            if len(B)>3*keep: B=[B[int((q+.5)*len(B)/(3*keep))] for q in range(3*keep)]
            fx=i in FLOOR.get(s,()); I_[s,i]=(PL,pics,keep,k,fx,100*(at[1]-P[k][1]) if fx else 0.); L1+=[('way',(s,i),('birth',PL,(s,i,c))) for c in part(B,8)]
    A={}; got={}
    for t,r in F.pool(_any,L1,'which of them live') if L1 else (): A.setdefault(t,[]).extend(x for x in r[1] if 0<x[5]<60)
    L2=[]
    for t,X in A.items():
        X.sort(key=lambda x:x[0]); PL,pics,keep,*_=I_[t]
        if len(X)>keep: X=[X[int(q*len(X)/keep)] for q in range(keep)]
        L2+=[('way',t,('job',PL,(*t,c,24,-1e6))) for c in part(X,8)]
    for s,n,i,k,M,a0,a1,mx,how in SPEAR:
        if want(s): L2+=[('spear',(n,i),(s,i,list(range(q,k,32)),M,a0,a1,mx)) for q in range(32)]
    for s in HEELS:
        if want(s): L2+=[('heel',(s,'heel'),(s,list(range(q,3200,32)))) for q in range(32)]
    for t,r in F.pool(_any,L2,'ways'): got.setdefault(t,[]).extend(r)
    for (s,i),(PL,pics,keep,k,fx,up) in I_.items():
        O=sorted(got.get((s,i),[]),key=lambda x:x[0]); print(s,i,pics[i],'ways',len(O),flush=True)
        if O: Z.append((s,i,pics[i],pics[:i].count(pics[i]),up,7 if fx else 3,False,[(t,Lf,[[r[0],r[1],r[2]+(up if k!='sr' else -V[0][2]),*r[3:]] for r in V]) for t,Lf,V,_ in O]))
    for s,n,i,k,M,a0,a1,mx,how in SPEAR:
        O=sorted(got.get((n,i),[]),key=lambda x:x[0])
        if want(s): print(n,i,len(O),'ways',flush=True)
        if len(O)>k*.6: Z.append((n,i,'default',i,0.,-1,how,drawn(O,a1) if how=='woven' else O))
    for s in HEELS:
        O=got.get((s,'heel'),[])
        if want(s): print(s,len(O),'ways',flush=True)
        if len(O)>1600: Z.append((s,0,'speckle',0,0.,0,True,weave(O,s.endswith('_1'))))
    return Z
h=lambda t: __import__('functools').reduce(lambda a,c:((a^c)*0x100000001b3)&0xffffffffffffffff,t.encode('utf8'),0xcbf29ce484222325); key=lambda c,w:'%016x'%h('|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))
def put(d,Z):
    rd=lambda n:open(d+n,encoding='utf8').read().split('\n'); T={n:rd(n) for n in FILES if os.path.exists(d+n)}; at={}; new={}; H={}; G={}; FR=[]; TW={}; Y_=[]; n_=0
    for f,L in T.items():
        c=None
        for n,l in enumerate(L):
            if l[:2]=='C ': c=l.split()[1]
            elif l[:2] in('K ','F ') or l[:5] in('clip ','gen a','gen w'): c=None
            elif c and l[:2]=='E ': at.setdefault(c,[]).append((f,n))
    for s,i,pic,nth,up,fixed,steady,O in Z:
        for c in('g:'+s,'g:015002') if s==RING else ('g:'+s,):
            R_=at.get(c,[]); C=[r for r,(f,n) in enumerate(R_) if stem(T[f][n].split(' ')[1])==pic]
            if nth>=len(C): print('no row',c,i,pic); continue
            r=C[nth]; f,n=R_[r]; w=T[f][n].split(' '); a=key(c,w); m=re.search(r'_(\d+)x(\d+)$',pic)
            if m and w[2:4]==['1','1']: w[2],w[3]=m[1],m[2]; w[24]=w[25]='%.4g'%(int(m[1])*int(m[2])/float(w[9])*.9)
            for j in range(3): v=sorted(V[0][j] for _,_,V in O); w[10+2*j],w[11+2*j]='%.4g'%v[0],'%.4g'%v[-1]; w[16+2*j]=w[17+2*j]='0'
            T[f][n]=' '.join(w); b=key(c,w); H[a]=b; n_+=1
            if steady is True and T[f][n+1][:2]=='G ': g=T[f][n+1].split(' '); g[4]='0'; T[f][n+1]=' '.join(g)
            t=w[1].lstrip('&%'); nm=c[2:]; new['%s#%d'%(nm,r)]=['P %s#%d %s %d %d%s'%(nm,r,w[1] if w[1][0]!='%' else t,len(O),len(O[0][2]),' steady' if steady is True else ' aged' if steady=='woven' else ' '+steady if steady else '')]+(['a 6 0 0'] if steady=='woven' else ['a 2 1 0'] if steady is True else [])+['p %.4g %.4g '%(t_,Lf)+' '.join('%.4g'%x for v in V for x in v) for t_,Lf,V in O]
            if fixed==-1:
                j=n+1
                while j<len(T[f]) and T[f][j][:2] in('G ','X ','St','M ','Fo'): j+=1
                if T[f][j-1][:2]!='Y ' and T[f][j][:2]!='Y ': Y_.append((f,j))
            elif fixed: FR.append('W %s %d %s %d 0 0'%(nm,r,t,fixed))
            if UPOUT.match(pic):
                q=[]
                for _,_,V in O: x,y=V[0][0],V[0][1]; z=math.hypot(x,y) or 1.; q.append('0 0 0 %.3g %.3g %.3g'%(.42*x/z,.42*y/z,.907))
                TW[b]=' '.join(['T',b,'5','3','0','1','0','0 0 0',str(len(q))]+q)
    def save(n,L):
        while L and not L[-1].strip(): L.pop()
        open(d+n,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
    for f,j in sorted(set(Y_),reverse=True): T[f].insert(j,'Y 1 -1')
    long={'creature_kings_shield_spear_shines_towerknight_015012':'015012','creature_kings_shield_spear_again_in_hand_towerknight_015013':'015013'}; kits={l.split()[1] for L in T.values() for l in L if l[:2]=='K '}
    for f,L in T.items():
        k=None
        for j,l in enumerate(L):
            if l[:2]=='K ': k=l.split()[1]
            elif l[:2]=='C ' or l[:4]=='clip': k=None
            if l[:4]=='clip': w=l.split(' '); w[4]=long.get(w[4],w[4]) if long.get(w[4]) in kits else w[4]; L[j]=' '.join(w)
            elif k=='amore_'+RING and l.startswith('F g:'+RING): L[j]=None
        T[f]=[l for l in L if l is not None]; save(f,T[f])
    mine={tuple(x.split(' ')[1:3]) for x in FR}; save('fxframe.txt',[l for l in rd('fxframe.txt') if not(l[:2]=='W ' and tuple(l.split(' ')[1:3]) in mine)]+FR)
    A_=rd('fxframe.txt'); save('fxframe.txt',[' '.join([*w[:4],long[w[4]],*w[5:]]) if w[0]=='A' and len(w)>5 and long.get(w[4]) in kits else ' '.join(w) for w in (l.split(' ') for l in A_)])
    for n in('fxlit.txt','fxtwo.txt','fxturn.txt','fxwind.txt'):
        if not os.path.exists(d+n): continue
        L=[]
        for l in rd(n):
            w=l.split(' ')
            if len(w)>2 and w[1] in H: w[1]=H[w[1]]; l=' '.join(w)
            if n=='fxturn.txt' and len(w)>2 and w[1] in TW: continue
            L.append(l)
        save(n,L+(list(TW.values()) if n=='fxturn.txt' else []))
    p=d+'fxpath.txt'; skip=False
    with open(p,encoding='utf8') as a,open(p+'.t','w',encoding='utf8',newline='\n') as b:
        for l in a:
            w_=l.split() if l[:2]=='P ' else None
            if w_: skip=w_[1] in new
            if skip or not l.strip(): continue
            if l[:5]=='a -3 ': continue
            b.write(l)
            if w_ and w_[1].split('#')[0] in LAND and w_[1][-2:] in('#2','#3','#4','#5'): b.write('a -3 0 0\n')
        for x in new.values(): b.write('\n'.join(x)+'\n')
    os.replace(p+'.t',p); print('arena effects',len(Z),'rows',n_,'layers with ways',len(new))
def main():
    Z=measure(); assert len(Z)>=32,'effects of the arenas could not be measured: %d'%len(Z); put(D,Z)
if __name__=='__main__':
    import ds_arena as M_; measure,put,main=M_.measure,M_.put,M_.main
    a_=sys.argv[1:]
    if len(a_)>1 and a_[0]=='test':
        import time,pickle; t=time.time(); Z=measure(a_[2] if len(a_)>2 else None); pickle.dump(Z,open(a_[1],'wb')); print(round(time.time()-t),'s',len(Z))
    elif len(a_)>1 and a_[0]=='put': import pickle; put(a_[1],pickle.load(open(a_[2],'rb')))
    else: main()
