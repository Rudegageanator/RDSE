import pickle,numpy as np,math
from collections import Counter,defaultdict
from _axes import cam
CA,CB=[np.array(c) for c in cam(0,0)],[np.array(c) for c in cam(70,35)]; D=8.; L2=np.linalg.norm
un=lambda v:v/max(L2(v),1e-12)
RY=np.array([[0.,0.,1.],[0.,1.,0.],[-1.,0.,0.]])
def quad(q):
    if q is None: return None
    q=np.array(q,float); X,Y=q[3:6],q[6:9]
    if L2(X)<1e-5 or L2(Y)<1e-5: return None
    sx=-1 if q[10]<0 else 1; sy=-1 if q[11]>0 else 1
    return dict(c=q[:3],X=un(X)*sx,Y=un(Y)*sy,w=L2(X),h=L2(Y),op=q[9],n=un(np.cross(X,Y)))
def rule(d):
    S=[]
    for r in d['P']:
        a,b,z,a7,t=[quad(r.get(k)) for k in(('A',.35),('B',.35),('A',.02),('A',.7),('T',.35))]
        if a and b: S.append(dict(a=a,b=b,z=z,a7=a7,t=t))
    if len(S)<3: return None
    med=lambda f:float(np.median([f(s) for s in S])); ma=lambda f:float(np.mean([f(s) for s in S]))
    fa=med(lambda s:max(abs(s['a']['n']@un(CA[2]*D-s['a']['c'])),abs(s['a']['n']@CA[2]))); fb=med(lambda s:max(abs(s['b']['n']@un(CB[2]*D-s['b']['c'])),abs(s['b']['n']@CB[2])))
    xs=med(lambda s:abs(s['a']['X']@s['b']['X'])); ys=med(lambda s:abs(s['a']['Y']@s['b']['Y'])); ns=med(lambda s:abs(s['a']['n']@s['b']['n']))
    o=dict(n=len(S),fa=fa,fb=fb,xs=xs,ys=ys,ns=ns,w=med(lambda s:s['a']['w']),h=med(lambda s:s['a']['h']),op=med(lambda s:s['a']['op']))
    if min(fa,fb)>.985:
        def ang(q,C): return math.degrees(math.atan2(q['X']@C[1],q['X']@C[0]))
        A=np.array([ang(s['a'],CA) for s in S]); B=np.array([ang(s['b'],CB) for s in S]); df=np.abs((A-B+180)%360-180); o['kind']='roll' if np.median(np.minimum(df,180-df))<3 else 'proj'; o['A']=A; o['B']=B
    elif ns>.995: o['kind']='plane'
    elif xs>.99 or ys>.99: o['kind']='X' if xs>=ys else 'Y'
    else: o['kind']='mixed'
    T=[s for s in S if s['t']]
    if T:
        w=lambda k:float(np.median([s['a'][k]@s['t'][k] for s in T])); l=lambda k:float(np.median([(RY@s['a'][k])@s['t'][k] for s in T])); k={'X':'X','Y':'Y'}.get(o['kind'],'n'); o['world'],o['turned']=abs(w(k)),abs(l(k))
        o['cw']=float(np.median([L2(s['a']['c']-s['t']['c']) for s in T])); o['cl']=float(np.median([L2(RY@s['a']['c']-s['t']['c']) for s in T]))
    for k in 'XYn': o['turnlife_'+k]=float(np.median([abs(s['a'][k]@s['a7'][k]) for s in S if s['a7']] or [1]))
    V=[un(s['a']['c']-s['z']['c']) if s['z'] is not None and L2(s['a']['c']-s['z']['c'])>1e-4 else None for s in S]
    for k in 'XYn':
        G=np.array([s['a'][k] for s in S]); m=G.mean(0); o['one_'+k]=float(L2(m)); Q=(G[:,:,None]*G[:,None,:]).mean(0); ev=np.linalg.eigvalsh(Q); o['line_'+k]=float(ev[-1]); o['mean_'+k]=m
        v=[g@q for g,q in zip(G,V) if q is not None]; o['fl_'+k]=float(np.median(np.abs(v))) if len(v)>2 else 0.; o['fls_'+k]=float(np.mean(np.sign(v))) if len(v)>2 else 0.
        e=[g@un(s['z']['c'] if s['z'] else s['a']['c']) for g,s in zip(G,S) if L2(s['z']['c'] if s['z'] else s['a']['c'])>.01]; o['ra_'+k]=float(np.median(np.abs(e))) if len(e)>2 else 0.
        e=[g@un(s['a']['c']) for g,s in zip(G,S) if L2(s['a']['c'])>.01]; o['rn_'+k]=float(np.median(np.abs(e))) if len(e)>2 else 0.
    o['S']=S; return o
if __name__=='__main__':
    A=pickle.load(open('_axes2.pkl','rb')); O={k:rule(d) for k,d in A.items()}; pickle.dump(O,open('_turnrule.pkl','wb')); print(len(O),'none',sum(1 for o in O.values() if o is None)); C=Counter()
    for k,o in O.items():
        if not o: continue
        if o['kind'] in 'XY':
            q=o['kind']; s='one' if o['line_'+q]>.99 else 'flight' if o['fl_'+q]>.99 else 'radial' if max(o['ra_'+q],o['rn_'+q])>.99 else 'list'
        elif o['kind']=='plane': s='one' if o['line_n']>.99 and o['line_X']>.99 else 'one n' if o['line_n']>.99 else 'flight n' if o['fl_n']>.99 else 'flight X' if o['fl_X']>.99 else 'flight Y' if o['fl_Y']>.99 else 'radial' if max(o['ra_n'],o['rn_n'])>.99 else 'list'
        elif o['kind']=='roll': s='same' if abs(np.mean(np.exp(1j*np.radians(2*o['A']))))>.98 else 'random'
        else: s='list'
        o['src']=s; w='world' if o.get('world',0)>o.get('turned',0)+.02 else 'turned' if o.get('turned',0)>o.get('world',0)+.02 else 'same'; o['frame']=w; C[o['kind'],s,w]+=1
    pickle.dump(O,open('_turnrule.pkl','wb'))
    for k,n in C.most_common(): print(n,k)
