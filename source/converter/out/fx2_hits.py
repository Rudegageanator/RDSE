from fx2_esm import *
import itertools,collections
def ex(p):
    T,S,V=graph(W+p); return T,S,V
def isvar(x): return next((c[2].get('Variable') for c in x.d if c[0]=='SM_Switch'),None)
def sub(x): return any(c[1]=='SubStateMachine' for c in x.d)
def out(T,S,V,i,env,path=()):
    x=T[i]; a=[q.split('/')[-1][:-5] for q in assets(x) if q.endswith(('.cgpr','.cprt'))]; v=isvar(x); R=[]
    if a: R+=a
    if len(path)>40: return R
    if v:
        W_=env.get(v); t=next((j for j,w in zip(S[i],V[i]) if w==W_),None)
        if t is None: t=next((j for j,w in zip(S[i],V[i]) if w==9999 or w==-1),None)
        if t is not None: R+=out(T,S,V,t,env,path+(i,))
        else: R.append('?%s=%s'%(v,W_))
    else:
        tr=[(j,T[j]) for j in S[i]]; named=[(j,y) for j,y in tr if '|' in y.n]
        if named:
            t=next((j for j,y in named if y.n==env['weapon']),None)
            if t is not None: R+=out(T,S,V,t,env,path+(i,))
        else:
            for j,y in tr: R+=out(T,S,V,j,env,path+(i,))
    return R
if __name__=='__main__':
    for f in('weapon_hiteffects_environment.cesm','weapon_hiteffects_character.cesm','weapon_hiteffects_blood.cesm','weapon_hiteffects_weapontype.cesm'):
        T,S,V=ex(f); print('=====',f)
        for x in T:
            v=isvar(x)
            if v: 
                q=collections.OrderedDict()
                for w,j in zip(V[x.i],S[x.i]): q.setdefault(j,[]).append(w)
                print(x.i,x.n,v,[(w,j,T[j].n,[a.split('/')[-1] for a in assets(T[j])],len(S[j])) for j,w in q.items()][:40])
