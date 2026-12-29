import json,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; B=json.load(open(R+'export_bol/brk/brk.json',encoding='utf8')); S=json.load(open(R+'export_bol/brk/sounds.json',encoding='utf8'))['events']; I=json.load(open(R+'export_bol/scene.json'))['inst']
V=lambda a,s=100:[round(a[0]*s,3),round(a[2]*s,3),round(a[1]*s,3)]
def quat(M):
    K=np.array([[M[0,0]-M[1,1]-M[2,2],0,0,0],[M[0,1]+M[1,0],M[1,1]-M[0,0]-M[2,2],0,0],[M[0,2]+M[2,0],M[1,2]+M[2,1],M[2,2]-M[0,0]-M[1,1],0],[M[2,1]-M[1,2],M[0,2]-M[2,0],M[1,0]-M[0,1],M.trace()]]); w,v=np.linalg.eigh(K,UPLO='L'); return [round(float(x),6) for x in v[:,3]]
def place(t,s): X=np.array([V(t[0:3],1),V(t[6:9],1),V(t[3:6],1)]).T; s=s or [1,1,1]; return V(t[9:12])+quat(X)+[s[0],s[2],s[1]]
bits=lambda k:sum(b for n,b in(('attack',1),('arrow',2),('magic',4),('roll',8),('walk',16),('fall',32)) if k.get(n))
kinds=[]
for k in B['kinds']:
    b=k.get('burst') or [.3,1,5,1]; kinds.append([bits(k)|(bits(k['extra']) if k.get('extra') else 0),*b,k.get('explosive',0),k['blocks'],k.get('sound') or []])
names=list(B['models']); models=[]
for n in names:
    m=B['models'][n]; models.append({'n':n,'f':m.get('friction',.5),'b':m.get('bounce',.2),'s':m.get('static',0),'p':[[p['j'],*V(p['c']),*V(p['h']),*V(p.get('o',[0,0,0])),*((lambda q:[-q[0],-q[2],-q[1],q[3]])(p.get('q',[0,0,0,1]))),p.get('m',10),int(p.get('s') in('capsule','sphere'))] for p in m['pieces']]})
pl=[]; tag=[]
for i,p in enumerate(B['places']):
    a=I[p['wi']]; assert a['m']==p['w'],(i,a['m'],p['w']); d=p['b'] if p['b'] in B['models'] else p['w']
    pl.append({'k':p['k'],'m':names.index(d) if d in names else -1,'t':place(p.get('bt') or p['t'],p.get('s')),'l':p.get('l',[])}); tag.append([i,p['w'],V(a['t'][9:12]),p['b'] if p.get('bi') is not None and p['bi']!=p['wi'] else None,V(I[p['bi']]['t'][9:12]) if p.get('bi') is not None else None])
json.dump({'kinds':kinds,'models':models,'places':pl,'sounds':S},open(R+'NexusUE/Content/Ds/Data/brk_Boletaria.json','w'),separators=(',',':')); json.dump(tag,open(R+'out/brk_tag.json','w'))
print(len(pl),'places, without model',sum(p['m']<0 for p in pl),'static models',sum(m['s'] for m in models),'with a separate broken copy',sum(t[3] is not None for t in tag),'events missing',{e for k in kinds for e in k[7] if e not in S})
t=B['places'][0]; x,y,z,w=place(t['t'],None)[3:7]; print(np.round([1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)],4),np.round(V(t['t'][0:3],1),4))
