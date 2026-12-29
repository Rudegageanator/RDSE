import pickle,numpy as np,math
from collections import Counter,defaultdict
import _axes_cls as X
A=X.A; R=X.R; C=pickle.load(open('_axes_cls.pkl','rb')); un=X.un
def port(r,K,x,cam):
    w=r['row']; vr,vu,vb=cam; c=np.array(x['c']); eye=vb*X.D; view=un(c-eye)
    lay=int(r['X'][0]) if 'X' in r else 0; along=bool(r.get('G') and r['G'][2]>0); fog=w[1][0]=='&'
    if lay==1 or lay==2:
        q=[float(v) for v in r['X'][1:7]]; n=np.array([q[0],q[2],q[1]]); l=np.array([q[3],q[5],q[4]])
        if lay==1: return un(l),un(np.cross(l,n))
        return un(l),un(np.cross(l,view))
    if lay==3: return None
    if along and x['vel'] is not None:
        f=x['vel']-view*(x['vel']@view)
        if np.linalg.norm(f)>1e-3: y=un(f); return un(np.cross(view,y)),y
    if w[6]=='0': return np.array([1.,0,0]),np.array([0,0,1.])
    if w[1].startswith('fire') or fog: return vr,np.array([0,1.,0])
    return vr,vu
S=Counter(); O=[]
for r in R:
    k=r['layer']; c=C.get(k) if k else None
    if not c: continue
    kind,K=c; bad=[]; 
    for x in K:
        p=port(r,K,x,X.CA)
        if p is None: bad=None; break
        n=np.cross(*p); nn=np.linalg.norm(n); 
        if nn<1e-6: continue
        dn=abs(float(un(n)@x['n'])); long=x['w']>1.3*x['h'] or x['h']>1.3*x['w']
        dx=max(abs(float(p[0]@x['X'])),0); bad.append((dn,dx if long else 1.))
    if not bad: S['band' if bad is None else 'none']+=1; continue
    b=np.median(np.array(bad),0); w,h,op=[float(np.median([x[q] for x in K])) for q in('w','h','op')]; ok=b[0]>.94 and b[1]>.9
    S[kind,'ok' if ok else 'wrong']+=1
    if not ok: O.append((max(w,h)*min(op,1),r,kind,b,w,h,op))
print(S); O.sort(key=lambda x:-x[0]); pickle.dump([(o[1]['file'],o[1]['no'],o[1]['set'],o[1]['layer'],o[2],o[3].tolist(),o[4:]) for o in O],open('_axes_bad.pkl','wb'))
D=defaultdict(list)
for o in O: D[o[1]['layer']].append(o)
print(len(O),'rows',len(D),'layers')
for lim in(1,.3,.1,.05,.02): print('bigger than',lim,'m: layers',sum(1 for v in D.values() if v[0][0]>lim),'rows',sum(len(v) for v in D.values() if v[0][0]>lim))
F=Counter()
for k,v in D.items():
    r=v[0][1]; g=r.get('G'); w=r['row']; f=[]
    if g: f+=[n for n,i in(('along',2),('skin',3),('child',4),('ghost',5)) if g[i]>0]
    if 'X' in r: f.append('X')
    if w[6]=='0': f.append('flat')
    if w[1][0] in'%@~&': f.append(w[1][0])
    F[v[0][2],tuple(f)]+=1
for k,n in F.most_common(40): print(n,k)
