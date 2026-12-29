import sys,os,re,io,math,collections,contextlib,struct
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
FILES=('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt')
AT=[.001,.03,.07,.1,.15,.2,.3,.4,.5,.75,1.,1.5,2.,3.,4.,5.,7.,10.]
BAD=[]
def course(rate,top=6):
    V={}
    def v(t):
        t=round(t,4)
        if t not in V: x=rate(t); V[t]=0. if abs(x)<1e-3 else float(x)
        return V[t]
    P=[(t,v(t)) for t in AT]; mx=max(x for _,x in P)
    if mx<=0 or min(x for _,x in P)<0: return None
    def between(a,b,k):
        if k==0 or b-a<.012 or abs(v(a)-v(b))<.04*mx: return []
        m=(a+b)/2
        if abs(v(m)-(v(a)+v(b))/2)<.03*mx and abs(v((a+m)/2)-(3*v(a)+v(b))/4)<.03*mx: return []
        return between(a,m,k-1)+[(round(m,4),v(m))]+between(m,b,k-1)
    O=[]
    for (a,x),(b,y) in zip(P,P[1:]): O+=[(a,x)]+between(a,b,9)
    O.append(P[-1]); ups=[y-x for (_,x),(_,y) in zip(O,O[1:]) if abs(y-x)>.05*mx]; turns=sum(1 for a,b in zip(ups,ups[1:]) if a*b<0)
    if turns>1: return None
    K=[O[0]]
    for i in range(1,len(O)-1):
        (a,x),(b,y),(c,z)=K[-1],O[i],O[i+1]
        if abs(x+(z-x)*(b-a)/(c-a)-y)>.012*mx: K.append(O[i])
    return K+[O[-1]]
LK=[.05,.1,.2,.35,.5,.75,1.,1.5,2.,2.5,3.,4.,8.]
def looks(e,S,FP):
    fl=FP.fl; A={}; L=[]
    for age in LK:
        q=[]
        for s in range(1,13):
            T={'u':.5,'start':int(1000*(20-age)),'par':FP.par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':6.,'frac':(s*.618)%1}
            try: P,z=S.track(e,20.,T,s,(s*37)%64,1/30,.1,1)
            except Exception: q.append(None); continue
            z=[x[2] for x in z if x[2]] if P and fl(P.get(32,0))>0 else []; q.append((z[-1]['op'],(z[-1]['w']+z[-1]['h'])/2) if z else None)
            if z: L.append(fl(P[32]))
        A[age]=q
    if not L: return None
    o=[]
    for k in(0,1):
        G=[i for i in range(12) if all(A[a][i] and A[a][i][k]>1e-5 for a in LK)]; v=[sum(A[a][i][k] for i in G)/len(G) for a in LK] if len(G)>5 else None
        if not v or abs(v[-1]-v[-2])>.03*v[-1]: o.append(None); continue
        v=[x/v[-1] for x in v]; up=all(b>=a-.02 for a,b in zip(v,v[1:])); dn=all(b<=a+.02 for a,b in zip(v,v[1:])); o.append([(round(a+.1,3),round(x,4)) for a,x in zip(LK,v)] if (up or dn) and not .7<v[0]<1.4 else None)
    return (min(L),max(L),o[0],o[1]) if any(o) else None
def layers(f):
    import ds_fx as F
    with contextlib.redirect_stdout(io.StringIO()): F.machine()
    import fx2_place as FP, fx2_move as MV, fx2_rates as RT; o=[]
    with contextlib.redirect_stdout(io.StringIO()):
        try: E=FP.emitters(f.split('/')[-1])
        except Exception as x: BAD.append((f,repr(x)[:200])); return f,[]
        for e in E:
            try: FP.env(e); q=[MV.rate(e,t) for t in(.001,.03,.1,.3,.5,.75,.99,1.01,1.5,3.,5.,7.,10.)]
            except Exception as x: BAD.append((f,e['name'],repr(x)[:200])); continue
            mx=max(q)
            if mx<=1e-3 or min(q)<0: continue
            z=None
            if q[-1]>1e-3 and not any(p.endswith('.cmsh') for p in e.get('paths') or []):
                try: z=looks(e,sys.modules['fx2_sim'],FP)
                except Exception: z=None
            try: c=course(lambda t:MV.rate(e,t)) if mx-min(q)>=.06*mx else None
            except Exception: c=None
            if c or z: o.append((sum(RT.cont(e,t*.37,cam=1.)[0][1] for t in range(40))/40,e['name'].strip(),(e['tex'] or ['-'])[0].rsplit('.',1)[0],struct.unpack_from('<I',e['raw'],0x18)[0],c,z))
    return f,o
def total(c,k=1.):
    T=sorted({t for t,_ in c}|set(AT)); P=[0.]
    for a,b in zip(T,T[1:]): P+=[a+(b-a)*q/4 for q in(1,2,3)]+[b] if a else [b]
    at=lambda t:next((x+(y-x)*(t-a)/(b-a) if b>a else y for (a,x),(b,y) in zip(c,c[1:]) if a<=t<=b),c[0][1] if t<c[0][0] else c[-1][1]); O=[(0.,0.)]; s=0.; P=sorted(set(P)|{T[0]})
    for a,b in zip(P,P[1:]): s+=(b-a)*(at(a)+at(b))/2; O.append((b,s))
    K=[O[0]]
    for i in range(1,len(O)-1):
        (a,x),(b,y),(e,z)=K[-1],O[i],O[i+1]
        if abs(x+(z-x)*(b-a)/(e-a)-y)>1e-4*max(O[-1][1],1e-9): K.append(O[i])
    return [(t,y*k) for t,y in K+[O[-1]]]
def rough(c):
    at=lambda t:next((x+(y-x)*(t-a)/(b-a) if b>a else y for (a,x),(b,y) in zip(c,c[1:]) if a<=t<=b),c[0][1] if t<c[0][0] else c[-1][1]); O=[]; t=0.; p=(0,at(.001))
    for a in AT: n=at(a); t+=(a-p[0])*(n+p[1])/2; O.append((a,t)); p=(a,n)
    return O
def main():
    import ds_fx as F; T={}; W=collections.defaultdict(list)
    for f in FILES:
        if not os.path.exists(D+f): continue
        L=T[f]=open(D+f,encoding='utf8').read().split('\n'); st=None
        for i,l in enumerate(L):
            if l[:2]=='C ': st=re.sub(r'^scene_|_blaze$','',l.split()[1].split(':')[-1])
            elif l[:2]=='E ' and st and not st.endswith('_live'):
                q=next((q for q in range(i+1,min(i+6,len(L))) if L[q][:2] in('G ','E ','C ')),None)
                if q and L[q][:2]=='G ' and not any(L[z][:3]=='Ag ' for z in range(i+1,min(q+3,len(L))) if not any(L[y][:2] in('E ','C ') for y in range(i+1,z+1))): W[st].append((f,i,q))
    if sum(l[:3]=='Ag ' for L in T.values() for l in L)>60: print('the ages are in the tables already'); return
    import ds_ages as me; P={f.split('/')[-1]:f for f in F.all_effects()}; C={f.split('/')[-1]:o for f,o in F.pool(layers,[P[s] for s in sorted(W) if s in P],'courses of births',4) if o}
    print('not read',len(me.BAD),me.BAD[:3]); n=m=u=0; seen=collections.Counter()
    for st,o in sorted(C.items()):
        for f,i,q in W[st]:
            w,g=T[f][i].split(' '),T[f][q].split(' '); tex=w[1].lstrip('&'); r=float(g[1]); k=int(float(g[9]))
            if r>0 and k==0:
                for x,name,t,full,c,z in o:
                    if t!=tex or x<=0 or not c or abs(x-r)>.02*x: continue
                    top=max(y for _,y in c); w[7]='%d'%max(1,min(math.ceil(float(w[7])*top/x),max(full,int(float(w[7]))))); g[1]='%.4g'%(r*top/x); T[f][i]=' '.join(w); T[f][q]=' '.join(g)+'\nAg %d %s'%(len(c),' '.join('%.4g %.4g'%(a,y/top) for a,y in c)); n+=1; seen[st]+=1; break
            for x,name,t,full,c,z in o:
                if not z or t!=tex or abs(z[0]-float(w[8]))>.03*z[0]+.02*(float(w[9])-float(w[8]))+.35*(float(w[9])-float(w[8])) or abs(z[1]-float(w[9]))>.03*z[1]+.35*(float(w[9])-float(w[8])) or r>0 and x>0 and not c and abs(x-r)>.03*x: continue
                T[f][q]+=''.join('\n%s %d %s'%(h,len(v),' '.join('%.4g %.4g'%y for y in v)) for h,v in(('Ao',z[2]),('Aw',z[3])) if v); u+=1; seen[st]+=1; break
            if r==0 and k==len(AT)+1:
                H=[(float(g[10+2*z]),float(g[11+2*z])) for z in range(k)][1:]
                for _,name,t,full,c,z in o:
                    if t!=tex or not c or H[-1][1]<=0: continue
                    R_=rough(c); s=H[-1][1]/max(R_[-1][1],1e-9)
                    if any(abs(a-b)>1e-3 or abs(x-y*s)>.012*H[-1][1] for (a,x),(b,y) in zip(H,R_)): continue
                    N=total(c,s); g=g[:9]+['%d'%len(N)]+[z for a,y in N for z in('%.4g'%a,'%.4g'%y)]+g[10+2*k:]; T[f][q]=' '.join(g); m+=1; seen[st]+=1; break
    for f,L in T.items(): open(D+f,'w',encoding='utf8',newline='\n').write('\n'.join(L))
    print('layers that begin or end in time',n,'lists made exact',m,'looks that change',u,'effects',len(seen),sorted(seen)[:200]); assert n>60,'the courses did not fit the tables'
if __name__=='__main__': import ds_ages; ds_ages.main()
