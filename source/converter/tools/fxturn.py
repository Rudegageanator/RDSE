import sys,os,pickle,math,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; import numpy as np
A=sys.argv; LIVE='--live' in A; V='-v' in A; sys.argv=['x']; os.chdir(R+'out')
import _turnrule as Q
from _axes import cam
D=os.environ.get('DS_DATA') or R+'NexusUE/Content/Ds/Data/'; LD=R+'NexusUE/Content/Ds/Data/'
CA,CB=[np.array(c) for c in cam(0,0)],[np.array(c) for c in cam(70,35)]; RY=Q.RY; un=Q.un; L2=np.linalg.norm; UP=np.array([0,1.,0])
def view(q,C): return un(q['c']-C[2]*8.)
def lay(kind,d,q,C):
    v=view(q,C)
    if kind==1: X=d; Y=np.cross(X,v)
    elif kind==2: Y=d; X=np.cross(v,Y)
    elif kind in(4,5):
        p=d-v*(d@v)
        if L2(p)<.02: return None
        p=un(p)
        if kind==4: X=p; Y=np.cross(X,v)
        else: Y=p; X=np.cross(v,Y)
    if L2(X)<1e-3 or L2(Y)<1e-3: return None
    return un(X),un(Y)
def err(XY,q):
    if XY is None: return 1.
    X,Y=XY; w,h=q['w'],q['h']; sx=1-abs(X@q['X']); sy=1-abs(Y@q['Y']); return float((w*sx+h*sy)/(w+h))
def rows():
    return pickle.load(open('_axes_bad.pkl','rb'))
def rule(o):
    S=o['S']; best=[]
    def mean(f): return float(np.mean([f(s) for s in S]))
    def dirs(src,s,when,turned):
        q=s[when]
        if src=='flight':
            a,b=(s['z'],s['a7']); 
            if not a or not b or L2(b['c']-a['c'])<.004: return None
            d=un(b['c']-a['c']); return RY@d if turned else d
        if src=='radial': return un(q['c']) if L2(q['c'])>.004 else None
        if src=='start':
            if not s['z'] or L2(s['z']['c'])<.004: return None
            d=un(s['z']['c']); return RY@d if turned else d
        return None
    for kind in(1,2,4,5):
        side='X' if kind in(1,4) else 'Y'
        for src in('flight','radial','start'):
            E=[]
            for s in S:
                for when,C in(('a',CA),('b',CB)):
                    d=dirs(src,s,when,False); 
                    if d is not None: E.append(err(lay(kind,d,s[when],C),s[when]))
            if len(E)>=max(6,len(S)): 
                g=[(dirs(src,s,'a',False)@s['a'][side]) if kind<4 else np.sign(dirs(src,s,'a',False)@s['a'][side]) for s in S if dirs(src,s,'a',False) is not None]; m=float(np.mean(np.sign(g))); best.append((float(np.mean(E)),kind,src,1 if m>.6 else -1 if m<-.6 else 0,None,1))
        if kind<4: G=[s['a'][side] for s in S]
        else:
            o2='Y' if side=='X' else 'X'; G=[]
            for s in S:
                d=np.cross(s['a'][o2],s['b'][o2])
                if L2(d)>.05: d=un(d); G.append(d*np.sign(d@s['a'][side] or 1))
        if len(G)>=max(3,len(S)//2):
            G=np.array(G); w_,v_=np.linalg.eigh((G[:,:,None]*G[:,None,:]).mean(0)); d=v_[:,-1]; d=d*(1 if (G@d).mean()>=0 else -1); sg=float(np.mean(np.sign(G@d)))
            E=[err(lay(kind,d,s[w],C),s[w]) for s in S for w,C in(('a',CA),('b',CB))]; T=[s for s in S if s['t']]; lw=[err(lay(kind,d,s['t'],CA),s['t']) for s in T]; ll=[err(lay(kind,RY@d,s['t'],CA),s['t']) for s in T]
            best.append((float(np.mean(E)),kind,'one',1 if sg>.6 else 0,[d],1 if ll and np.mean(ll)<np.mean(lw)-.02 else 0))
    n=np.array([s['a']['n'] for s in S]); X=np.array([s['a']['X'] for s in S]); w_,v_=np.linalg.eigh((X[:,:,None]*X[:,None,:]).mean(0)); x=v_[:,-1]; x*=1 if (X@x).mean()>=0 else -1; Y=np.array([s['a']['Y'] for s in S]); w_,v_=np.linalg.eigh((Y[:,:,None]*Y[:,None,:]).mean(0)); y=v_[:,-1]; y*=1 if (Y@y).mean()>=0 else -1
    E=[err((x,y),s[w]) for s in S for w in 'ab']; T=[s for s in S if s['t']]; lw=[err((x,y),s['t']) for s in T]; ll=[err((RY@x,RY@y),s['t']) for s in T]; best.append((float(np.mean(E)),3,'one',1,[(x,y)],1 if ll and np.mean(ll)<np.mean(lw)-.02 else 0))
    best.sort(key=lambda b:b[0]+(.0 if b[2]=='one' else .004)); b=best[0]
    if b[0]>.06:
        k=o['kind']; T=[s for s in S if s['t']]; fr=lambda q: 1 if o.get('turned',0)>o.get('world',0)+.02 else 0
        if k in 'XY': K_={'X':1,'Y':2}[k]; b=(1-o['xs' if k=='X' else 'ys'],K_,'list',1,[s['a'][k] for s in S],fr(0))
        elif k=='plane': b=(1-o['ns'],3,'list',1,[(s['a']['X'],s['a']['Y']) for s in S],fr(0))
        elif k=='roll':
            an=np.radians(o['A']); b=(.0,6,'list',1,[np.array([math.cos(x),0.,math.sin(x)]) for x in an],0)
        elif k=='proj':
            G=[]
            for s in S:
                d=np.cross(s['a']['X'],s['b']['X'])
                if L2(d)>.05: d=un(d); G.append(d*np.sign(d@s['a']['Y'] or 1))
            if len(G)>=6: b=(.0,5,'list',1,G,0)
    ln=0.
    if b[1] in(4,5) and b[2]!='list':
        P=[]; Lr=[]; pa_=[]; lo,sh=('h','w') if b[1]==5 else ('w','h')
        for s in S:
            d=b[4][0] if b[2]=='one' else dirs(b[2],s,'a',False)
            if d is None: continue
            va,vb=view(s['a'],CA),view(s['b'],CB); pa,pb=L2(d-va*(d@va)),L2(d-vb*(d@vb)); la,lb=s['a'][lo]-s['a'][sh],s['b'][lo]-s['b'][sh]; pa_.append(pa)
            if pa>.1 and pb>.1 and la>.05*s['a'][sh] and lb>0: P.append(math.log(pb/pa)); Lr.append(math.log(lb/la))
        if len(P)>=6 and np.std(P)>.05:
            k_=float((np.array(P)@np.array(Lr))/(np.array(P)@np.array(P)))
            if k_>.5: ln=1/max(.2,float(np.mean(pa_)))
    return b+(ln,),best[:4]
if __name__=='__main__':
    import fxlit as K
    RW={(r['file'],r['no']):r['row'] for r in pickle.load(open('_rowlayer.pkl','rb'))}; O=pickle.load(open('_turnrule.pkl','rb')); B=rows(); F={}; out=[]; n=collections.Counter(); RU={}; ks={'flight':1,'radial':2,'start':2,'one':0,'list':0}
    U=lambda d:'%.4g %.4g %.4g'%(d[0],d[2],d[1])
    for f,no,st,layer,kind,b,(w,h,op) in B:
        o=O.get(layer)
        if not o: n['no measurement']+=1; continue
        if layer not in RU: RU[layer]=rule(o)
        r,_=RU[layer]; asp=max(w,h)/max(min(w,h),1e-6)
        if r[1] in(4,5,6) and asp<1.2 and r[2]=='list': n['round and facing: left']+=1; continue
        if r[0]>.12: n['no rule']+=1; continue
        if f not in F:
            p=D+f if os.path.exists(D+f) else LD+f; F[f]={}; cu=''
            for l in open(p,encoding='utf8',errors='replace'):
                if l.startswith('C '): cu=l.split()[1]
                elif l.startswith('E '):
                    q=l.split()
                    if len(q)>46: F[f].setdefault(cu,[]).append(q)
        w0=RW[f,no]; T=[q for q in F[f].get(st,[]) if q[1]==w0[1]]; T=sorted(T,key=lambda q:(sum(a_!=b_ for a_,b_ in zip(q[10:33],w0[10:33])),sum(a_!=b_ for a_,b_ in zip(q[40:],w0[40:]))))
        if not T or sum(a_!=b_ for a_,b_ in zip(T[0][10:33],w0[10:33]))>8: n['row gone']+=1; continue
        T=T[0]
        hs=K.fnv('%s|%s|%s|%s|%s|%s'%(st,T[1],T[8],T[9],','.join(T[10:16]),','.join(T[44:47]))) if hasattr(K,'fnv') else None
        G=r[4] or []; G=G[:24]
        if r[1]==3: nums=[U(x)+' '+U(y) for x,y in G]
        elif r[1]==6: nums=['%.4g %.4g 0 0 0 0'%(d[0],d[2]) for d in G]
        elif r[1] in(1,4): nums=[U(d)+' 0 0 0' for d in G]
        else: nums=['0 0 0 '+U(d) for d in G]
        out.append((hs,'T %s %d %d %d %d %.3g 0 0 0 %d %s'%('%016x'%hs,r[1],ks[r[2]],r[5],r[3],r[6],len(nums),' '.join(nums)),st,layer,r,(w,h,op))); n['kind %d %s'%(r[1],r[2])]+=1
    print(len(out),'rows',len({x[3] for x in out}),'layers',dict(n))
    if V:
        for x in sorted(out,key=lambda x:-max(x[5][:2])*x[5][2])[:70]: print('%-34s %-30s err %.3f kind %d %-6s sign %d local %d length %.2f | w %.2f h %.2f op %.2f'%(x[2][-34:],x[3][1][:30],x[4][0],x[4][1],x[4][2],x[4][3],x[4][5],x[4][6],*x[5]))
    pickle.dump(RU,open('_turns.pkl','wb')); p=(D if LIVE else R+'out/')+'fxturn.txt'; own=[]
    q=D+'fxturn.txt'
    if os.path.exists(q): own=[l for l in open(q,encoding='utf8').read().split('\n') if l.startswith('T ') and l.endswith(' .')]
    seen={l.split()[1] for l in own}; open(p,'w',encoding='utf8',newline='\n').write('\n'.join(own+[x[1] for x in {x[0]:x for x in out}.values() if x[1].split()[1] not in seen])+'\n'); print('->',p,os.path.getsize(p)//1024,'KB')
