import sys,os,pickle,math,glob
from collections import Counter,defaultdict
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']
import fxlit as K
FL,_=pickle.load(open(B+'out/_flags.pkl','rb')); TWO=pickle.load(open(B+'out/_two.pkl','rb')); one=lambda s:' '.join(s.split()); FLn={(s,one(n)):v for (s,n),v in FL.items()}; TWn={(s,one(n)):v for (s,n),v in TWO.items()}
def window(f,l,swap):
    d=TWn.get((f,one(l)))
    if not d or d['err']: return None
    a,b,c,e=(5,6,7,8) if swap else (1,2,3,4); H=set(); mid=[]; mx=set(); my=set(); V=[]
    for sd,i,life,r in d['L']:
        r=[x for x in r if any(x[1:5])]
        if not r: continue
        x,y=r[0],r[-1]; H.add((round(abs(x[a]),5),round(abs(x[b]),5))); mid.append((x[c],x[e])); mx.add((x[a]<0)!=(x[5]<0)); my.add((x[b]>0)!=(x[6]>0)); mx.add((x[a]<0)!=(x[5]<0))
        if y[0]>x[0]+.02 and len(r)>2:
            z=r[1]; V.append(((z[c]-x[c])/(z[0]-x[0]),(z[e]-x[e])/(z[0]-x[0])))
    if not mid: return None
    h=max(H); w,ht=2*h[0],2*h[1]; vx,vy=[sum(v[k] for v in V)/len(V) if V else 0 for k in(0,1)]
    if swap: vx=vy=0
    if abs(vx)<2e-3: vx=0
    if abs(vy)<2e-3: vy=0
    lo=[min(m[k] for m in mid)-h[k] for k in(0,1)]; hi=[max(m[k] for m in mid)-h[k] for k in(0,1)]; q=d['w']; sheet=(q[2],q[3]) if swap else (q[6],q[7]); n=[1,1]
    for k in(0,1):
        s=2*h[k]
        if vx or vy or s<=0: continue
        g=(hi[k]-lo[k])/s
        if s<.999: n[k]=max(1,round(1/s)); lo[k]=0.0 if g>.01 or n[k]>1 and abs(lo[k]/s-round(lo[k]/s))<.02 and len(mid)>=4 and g>.01 else lo[k]
        if s<.999 and g<.01: n[k]=1
    m2=lambda S: 2 if len(S)>1 else int(next(iter(S)))
    return [w,ht,lo[0],lo[1],n[0],n[1],m2(mx),m2(my),vx,vy]
def main():
    Key,Fx=K.descriptions(); g3=K.g3; Out={}; S=Counter(); Un=Counter(); Pic=Counter(); Pair={}
    Own=os.environ.get('DS_DATA',''); D=K.D; dat=lambda p: Own+p if Own and os.path.exists(Own+p) else D+p
    for (f,l),d in TWn.items():
        for sw in(False,True):
            q=window(f,l,sw)
            if q: Pair.setdefault((d['t'][0],d['t'][1],sw),Counter())[tuple(round(x,4) for x in q)]+=1
    for p in ['fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt']+sorted(os.path.basename(x) for x in glob.glob(D+'fxp*.txt')):
        if not os.path.exists(dat(p)) or p.startswith('fxpath'): continue
        cur=''
        for ln in open(dat(p),encoding='utf8',errors='replace'):
            w=ln.split()
            if not w: continue
            if w[0]=='C': cur=w[1]
            elif w[0]=='E' and len(w)>46 and w[1][0] not in '&@~':
                t=w[1].lstrip('%'); M=[]; how=''
                for k,name in(((t,g3(w[8]),g3(w[9]))+tuple(g3(x) for x in w[10:16]),'box'),((t,g3(w[8]),g3(w[9])),'life'),((t,),'picture')):
                    C=Key.get(k) or []
                    if name!='box': C=[x for x in C if K.alike(cur,x[2])[0]>=min(12,len(K.base(cur)))]
                    if C: M=C; how=name; break
                if cur in Fx and how!='box' or cur in Fx and p.startswith('fxp'):
                    C=[x for x in Fx[cur] if x[0]==t]
                    if C: d=min(abs(x[1]-float(w[8]))+abs(x[2]-float(w[9])) for x in C); M=[(x[3],x[4],cur,x[5]) for x in C if abs(x[1]-float(w[8]))+abs(x[2]-float(w[9]))<=d+1e-4]; how='configuration'
                if not M:
                    for (s,l),v in FLn.items():
                        if s==K.base(cur) and (v[0][14]>>14)&3 and t in v[1][:2]: M.append((s,l,cur,0)); how='second'
                if not M: S['no layer']+=1; continue
                best=max(K.alike(cur,x[2]) for x in M); M=[x for x in M if K.alike(cur,x[2])==best]
                if len(M)>1:
                    r=K.rowbright(w); far=lambda b:abs(math.log(max(b,1e-9)/max(r,1e-9))); M.sort(key=lambda x:far(x[3]))
                f,l=M[0][0].split('/')[-1],M[0][1]; v=FLn.get((f,one(l)))
                if not v: S['no flags']+=1; Un[(f,l)]+=1; continue
                m=(v[0][14]>>14)&3
                if not m: S['one picture']+=1; continue
                T=v[1]; sw=t==T[1] and t!=T[0]
                if t not in T[:2]: S['another picture']+=1; Un[(f,l,t,tuple(T[:2]))]+=1; continue
                q=window(f,l,sw); src='own'
                if not q:
                    c=Pair.get((T[0],T[1],sw)); q=list(c.most_common(1)[0][0]) if c else None; src='pair'
                if not q: q=[1,1,0,0,1,1,0,0,0,0]; src='whole'
                two=T[0] if sw else T[1]; Out[K.fnv('|'.join([cur,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))]=(two,m,q,cur,t,src); S[p,src]+=1; Pic[two]+=1
    L=['# made by tools/fxtwo.py: the second picture of effect layers and which part of it a particle shows; see there']+['W %016x %s %d %s'%(h,a,m,' '.join('%.5g'%x for x in q)) for h,(a,m,q,*_) in sorted(Out.items())]
    P=(Own or D)+'fxtwo.txt' if '--live' in sys.argv else B+'out/fxtwo.txt'; open(P,'w',newline='\n',encoding='utf8').write('\n'.join(L)+'\n'); print(P,len(L)-1,'rows'); print(dict(S)); print('second pictures',Pic.most_common()); print('unknown',Un.most_common(12))
    json_need=sorted(Pic); open(B+'out/fxtwo_pics.txt','w').write('\n'.join(json_need)+'\n')
    if '-v' in sys.argv:
        for h,(a,m,q,c,t,s) in sorted(Out.items(),key=lambda x:(x[1][3],x[1][4])): print(c,'|',t,'x',a,m,[round(x,4) for x in q],s)
if __name__=='__main__': main()
