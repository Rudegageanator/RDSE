import sys,os,re,struct,math,collections
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
FILES=('fxg.txt','fxmore.txt','fxg_all.txt'); WHO=re.compile(r'(soulform|bluephantom|blackphantom)_skinned_\w+$'); LAYER={'gradient_circle_pfx':'soul_embers','storm_ruler_cloud_bits_8x4_pfx':'soul_glow','soulform_mist5_7x7_pfx':'soul_mist'}; TRIES=8000; FLOWS=('24356349','ab879a34','0db8b004')
def begin():
    import types
    if 'fx2_names' not in sys.modules: m=types.ModuleType('fx2_names'); m.rooms=[]; m.props=lambda *a,**k: {}; sys.modules['fx2_names']=m
    import ds_wind as W
    W.begin(); import ds_fxskin as X
    return X.tools()[0]
def throw(a):
    k,o,n=a; import io,contextlib,random
    with contextlib.redirect_stdout(io.StringIO()):
        K=begin(); import fx2_place as FP; S=sys.modules['fx2_sim']; e=K.layer(k); S.meshbind=K.mb; full=struct.unpack_from('<I',e['raw'],0x18)[0]; b=0; rnd=random.Random(o+1)
        for j in range(o,o+n):
            K.CUR.update(C=(rnd.uniform(-.4,.4),rnd.uniform(0,1.8),rnd.uniform(-.4,.4)),q=K.enc(K.FR['id'])); fs=rnd.random()
            T={'u':.5,'cam':3.,'CR':K.cam(0,0),'par':FP.par(e),'burst_index':-1,'start':0,'frac':rnd.random(),'pre':lambda m,fs=fs:m.f(3,0,fs)}
            m,g=S.spawn(e,20.+j*.0731,T,j+1,rnd.randrange(max(1,full))); b+=any(28 in x and 32 in x and FP.fl(x[32])>0 for x in g.values())
        return k,b,n,full
def births(e,area):
    import fx2_place as FP; from fx2_rates import cont; import fx2_rates as FR; fl=FP.fl; T=FR.env(e,{'par':FP.par(e)}); u=lambda x:struct.unpack('<I',struct.pack('<f',x))[0]
    def step(iv,dt,now,flag):
        def pre(m):
            FR.mats(T)(m); m.f(4,4,dt); m.u(6,196,10000); m.u(5,196,10000); m.f(4,7644,3.); m.u(5,208,flag); [m.f(5,r*20,1.) for r in range(3)]; m.f(5,212,.5)
            for i,x in enumerate(iv): m.u(7,4*i,x); m.u(0x19,4*i,x)
            m.f(3,8,area); m.u(6,0,0)
        g=FR.go(e,0,now,pre=pre)[1]; w=g.get('?1900',{}); return [w.get(4*i,iv[i]) for i in range(4)]
    dt=1e-7
    while 1:
        v=step([0,0,u(1.),0],1e-9,10.001,1); a=step(v,dt,12.,0); b=step(a,dt,12.,0); d=(fl(b[0])-fl(a[0]))%1
        if .04<d<.6 or dt>=.02: return d/dt if d<.9 else 0.
        dt*=4
LIVES=(.05,.15,.25,.35,.5,.7); PARTS=(0.,.05,.1,.2,.3,.4,.6,.8,1.)
def looks(a):
    k,seed=a; import io,contextlib,random
    with contextlib.redirect_stdout(io.StringIO()):
        K=begin(); import fx2_place as FP; S=sys.modules['fx2_sim']; S.meshbind=K.mb; e=K.layer(k); full=max(1,struct.unpack_from('<I',e['raw'],0x18)[0]); rnd=random.Random(seed); out=[]
        for j in range(400):
            K.CUR.update(C=(rnd.uniform(-3,3),rnd.uniform(0,2),rnd.uniform(-3,3)),q=K.enc(K.FR['id'])); fs=rnd.random(); n=rnd.randrange(1,1<<20)
            o=S.track(e,20+rnd.uniform(0,30),{'u':.5,'cam':3.,'CR':K.cam(0,0),'par':FP.par(e),'burst_index':-1,'start':0,'frac':0.,'pre':lambda m,fs=fs:m.f(3,0,fs)},seed=n,idx=n%full,dt=1/60.,maxs=1.4)[1]
            if len(o)>2: L=len(o); out.append((L/60.,[(lambda q:(float(q['op']),float(q['h'])*100) if q else (0.,0.))(o[min(L-1,max(1,int(u*L)))][2]) for u in PARTS]))
    return k,out
def rule(k):
    import io,contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        K=begin(); e=K.layer(k); c=struct.unpack_from('<I',e['raw'],0)[0]//4; C=[struct.unpack_from('<f',e['raw'],0x40+4*i)[0] for i in range(c)]; full=struct.unpack_from('<I',e['raw'],0x18)[0]; one,small,most=births(e,1.),births(e,.02),births(e,1e4)
    A=(small/.02,most,full) if small<.5*most else None
    F=(C[15],.5,C[4]*C[11],C[16],C[17],C[4]*C[10],C[20],C[21],C[22],C[27],C[24],C[4],C[9]/C[4]) if k[1]=='soul_glow' and e['prog'][:8] in FLOWS else None
    return k,A,F,one
def main():
    import ds_fx as F; T={}; W=collections.defaultdict(list)
    for f in FILES:
        if not os.path.exists(D+f): continue
        L=T[f]=[l for l in open(D+f,encoding='utf8').read().split('\n') if l[:3] not in('Fl ','Ar ','Fo ')]; st=None
        for i,l in enumerate(L):
            if l[:2]=='C ': st=l.split()[1].split(':')[-1]
            elif l[:2]=='E ' and st and WHO.match(st) and l.split(' ')[1] in LAYER:
                q=next((q for q in range(i+1,min(i+5,len(L))) if L[q][:2]=='G '),None)
                if q and not any(L[z][:2] in('E ','C ') for z in range(i+1,q)): W[st,LAYER[l.split(' ')[1]]].append((f,i,q))
    assert len(W)>20,('phantom layers',len(W)); K=begin(); J={}
    for k in sorted(W):
        if k[1]=='soul_mist': continue
        e=K.layer(k)
        if e: J.setdefault(K.key(e),[]).append(k)
    kinds=collections.defaultdict(list)
    for v in J.values(): kinds[v[0][1]].append(v[0])
    C=collections.Counter(); N=collections.Counter()
    for k,b,n,full in F.pool(throw,[(v[q%len(v)],q*250,250) for v in kinds.values() for q in range(TRIES//250)],'dice'): C[k[1]]+=b; N[k[1]]+=n
    share={q:C[q]/N[q] for q in N}; print('births that live',{q:round(x,4) for q,x in share.items()}); assert all(.03<x<.3 for x in share.values()),share
    n=0
    share['soul_mist']=1.; GOT=list(F.pool(rule,sorted(W),'rules')); RU={k:(A,Fl) for k,A,Fl,_ in GOT}; RATE={q[0]:q[3] for q in GOT}; FO={}; one={}
    for k,(A,Fl) in RU.items():
        if Fl: one.setdefault(K.layer(k)['prog'][:8],k)
    got=collections.defaultdict(list); [got[k].extend(o) for k,o in F.pool(looks,[(k,z) for k in one.values() for z in range(28)],'looks')]
    for g,k in one.items():
        t=[]
        for i,l in enumerate(LIVES):
            lo=(LIVES[i-1]+l)/2 if i else 0; hi=(l+LIVES[i+1])/2 if i+1<len(LIVES) else 9; q=[x for x in got[k] if lo<=x[0]<hi]; assert len(q)>5,(k,l,len(q)); t+=[(sum(x[1][u][0] for x in q)/len(q),sum(x[1][u][1] for x in q)/len(q)) for u in range(len(PARTS))]
        FO[g]='Fo %d %d '%(len(LIVES),len(PARTS))+' '.join('%.4g'%x for x in LIVES+PARTS)+' '+' '.join('%.4g %.4g'%x for x in t)
    more=collections.defaultdict(dict)
    for k,at in W.items():
        rate=RATE[k]; e=K.layer(k)
        if rate<=0 or not e: print('LEFT',k); continue
        full=struct.unpack_from('<I',e['raw'],0x18)[0]; A,Fl=RU[k]
        for f,i,q in at:
            z=[]
            if A: z.append('Ar %.5g %.5g %d'%(A[0]*share[k[1]],A[1]*share[k[1]],A[2]))
            if Fl: z.append('Fl '+' '.join('%.5g'%x for x in Fl))
            if Fl: z.append(FO[e['prog'][:8]])
            if z: more[f][q]=z
            if k[1]=='soul_mist': continue
            w=T[f][i].split(' '); g=T[f][q].split(' '); l0,l1=float(w[8]),float(w[9]); r=min(rate*share[k[1]],full/((l0+l1)/2)); m=int(float(g[9])); w[7]=str(min(int(math.ceil(r*l1))+2,full)); T[f][i]=' '.join(w); T[f][q]=' '.join(['G','%.4g'%r,'0']+g[3:9]+['0']+g[10+2*m:]); n+=1
    for f,L in T.items():
        for q in sorted(more[f],reverse=True): L[q+1:q+1]=more[f][q]
        open(D+f,'w',encoding='utf8',newline='\n').write('\n'.join(L))
    print(n,'layers of the phantom forms with the births that live,',sum(A is not None for A,_ in RU.values()),'by the size of the piece,',sum(x is not None for _,x in RU.values()),'in a flow')
if __name__=='__main__': import ds_dice; ds_dice.main()
