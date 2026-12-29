import pickle,numpy as np,math,sys
from collections import Counter,defaultdict
A=pickle.load(open('_axes.pkl','rb')); R=pickle.load(open('_rowlayer.pkl','rb')); 
def cam(yaw,pitch):
    y,p=math.radians(yaw),math.radians(pitch); b=np.array([math.sin(y)*math.cos(p),math.sin(p),math.cos(y)*math.cos(p)]); r=np.cross([0,1,0],b); r/=np.linalg.norm(r); return r,np.cross(b,r),b
CA,CB=cam(0,0),cam(70,35); D=8.
un=lambda v:v/max(np.linalg.norm(v),1e-12)
def cls(d):
    K=[]; 
    for sd,i,life,a,a2,b,a7 in d['P']:
        if not a or not b: continue
        a,b=np.array(a,float),np.array(b,float); Xa,Ya,Xb,Yb=a[3:6],a[6:9],b[3:6],b[6:9]; la,lb=np.linalg.norm(Xa),np.linalg.norm(Ya)
        if la<1e-5 or lb<1e-5 or np.linalg.norm(Xb)<1e-5 or np.linalg.norm(Yb)<1e-5: continue
        na,nb=un(np.cross(Xa,Ya)),un(np.cross(Xb,Yb)); pa,pb=CA[2]*D,CB[2]*D; fa=max(abs(na@un(pa-a[:3])),abs(na@CA[2])); fb=max(abs(nb@un(pb-b[:3])),abs(nb@CB[2]))
        xs,ys,ns=abs(un(Xa)@un(Xb)),abs(un(Ya)@un(Yb)),abs(na@nb); vel=None
        if a2:
            a2=np.array(a2,float); v=a2[:3]-a[:3]
            if np.linalg.norm(v)>1e-5: vel=un(v)
        roll=math.degrees(math.atan2(un(Xa)@CA[1],un(Xa)@CA[0])); turn=None
        if a7:
            a7=np.array(a7,float)
            if np.linalg.norm(a7[3:6])>1e-5: turn=abs(un(a7[3:6])@un(Xa))
        K.append(dict(fa=fa,fb=fb,xs=xs,ys=ys,ns=ns,w=la,h=lb,X=un(Xa),Y=un(Ya),n=na,vel=vel,roll=roll,turn=turn,op=a[9],c=a[:3]))
    if not K: return None
    med=lambda k:float(np.median([x[k] for x in K])); f=min(med('fa'),med('fb'))
    if f>.965: kind='facing'
    elif med('ns')>.995: kind='plane'
    elif med('xs')>.995 or med('ys')>.995: kind='axis'
    else: kind='mixed'
    return kind,K
if __name__=='__main__':
    C={k:cls(d) for k,d in A.items()}; pickle.dump(C,open('_axes_cls.pkl','wb')); n=Counter(c[0] if c else 'nothing drawn' for c in C.values()); print(n)
    rows=defaultdict(list)
    for r in R:
        if r['layer']: rows[r['layer']].append(r)
    T=Counter(); L=defaultdict(list)
    for k,c in C.items():
        if not c: continue
        for r in rows[k]:
            w=r['row']; face=w[6]!='0'; lay=int(r['X'][0]) if 'X' in r else 0; along=bool(r.get('G') and r['G'][2]>0); fog=w[1][0]=='&'
            have='X%d'%lay if lay else 'along' if along else 'flat' if not face else 'fog' if fog else 'facing'
            T[c[0],have]+=1; L[c[0],have].append((k,r))
    for k,v in sorted(T.items(),key=lambda x:-x[1]): print(k,v)
    for key in(('plane','facing'),('axis','facing'),('mixed','facing')):
        S=defaultdict(list)
        for k,r in L[key]: S[k].append(r)
        print('=====',key,len(S),'layers')
        for k,rs in sorted(S.items(),key=lambda x:x[0]):
            K=C[k][1]; m=lambda q:np.median([x[q] for x in K]); print('  %-52s %-34s %s x%d sets %s | w %.2f h %.2f op %.3f fa %.2f fb %.2f ns %.2f xs %.2f'%(k[0][:52],k[1][:34],rs[0]['file'],len(rs),sorted({q['set'][:26] for q in rs})[:2],m('w'),m('h'),m('op'),m('fa'),m('fb'),m('ns'),m('xs')))
