import sys,os,pickle,math,glob
from collections import Counter,defaultdict
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']
import fxlit as K
one=lambda s:' '.join(s.split())
FL,_=pickle.load(open(B+'out/_flags.pkl','rb')); FLn={(s,one(n)):n for (s,n) in FL}
Key,Fx=K.descriptions(); g3=K.g3; D=K.D; R=[]; S=Counter(); SEEN={}
for p in ['fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt']+sorted(os.path.basename(x) for x in glob.glob(D+'fxp*.txt')):
    if not os.path.exists(D+p) or p.startswith('fxpath'): continue
    cur=''; last=None
    for no,ln in enumerate(open(D+p,encoding='utf8',errors='replace'),1):
        w=ln.split()
        if not w: continue
        if w[0]=='C': cur=w[1]; last=None
        elif w[0]=='X' and last is not None: last['X']=[float(x) for x in w[1:]]
        elif w[0]=='G' and last is not None: last['G']=[float(x) for x in w[1:9]]
        elif w[0]=='E' and len(w)>46:
            last=None
            if w[1][0] in '@~': continue
            t=w[1].lstrip('%&'); M=[]; how=''
            for k,name in(((t,g3(w[8]),g3(w[9]))+tuple(g3(x) for x in w[10:16]),'box'),((t,g3(w[8]),g3(w[9])),'life'),((t,),'picture')):
                C=Key.get(k) or []
                if name!='box': C=[x for x in C if K.alike(cur,x[2])[0]>=min(12,len(K.base(cur)))]
                if C: M=C; how=name; break
            if cur in Fx and how!='box' or cur in Fx and p.startswith('fxp'):
                C=[x for x in Fx[cur] if x[0]==t]
                if C: d=min(abs(x[1]-float(w[8]))+abs(x[2]-float(w[9])) for x in C); M=[(x[3],x[4],cur,x[5]) for x in C if abs(x[1]-float(w[8]))+abs(x[2]-float(w[9]))<=d+1e-4]; how='configuration'
            if not M: S['no layer']+=1; f=l=None
            else:
                best=max(K.alike(cur,x[2]) for x in M); M=[x for x in M if K.alike(cur,x[2])==best]
                if len(M)>1:
                    r=K.rowbright(w); far=lambda b:abs(math.log(max(b,1e-9)/max(r,1e-9))); M.sort(key=lambda x:far(x[3]))
                f,l=M[0][0].split('/')[-1],M[0][1]
                if (f,one(l)) not in FLn: S['no flags']+=1; f=l=None
                else: l=FLn[(f,one(l))]; S['ok']+=1
            last=dict(file=p,no=no,set=cur,row=w,layer=(f,l) if f else None); R.append(last)
pickle.dump(R,open(B+'out/_rowlayer.pkl','wb')); print(len(R),dict(S),'layers',len({r['layer'] for r in R if r['layer']}))
print('face',Counter(r['row'][6] for r in R)); print('X rows',Counter((r['X'][0] if 'X' in r else None) for r in R)); print('along',Counter(bool(r.get('G') and r['G'][2]>0) for r in R))
