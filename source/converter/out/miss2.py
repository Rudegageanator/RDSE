import json,os,collections,fx2_prefab as PF,re
PF.L.CUT=4000
R=json.load(open('miss.json')); J=json.load(open('../export_fx2/gameplay_fx.json')); Q={}; W=collections.Counter(); Lk=collections.Counter(); D=collections.Counter()
import struct
import numpy as np
def tr(v):
    if isinstance(v,str) and v.startswith('hex:'): b=bytes.fromhex(v[4:]); v=list(struct.unpack('<%df'%(len(b)//4),b))
    return v if v and len(v)==12 else None
for n,p in R.items():
    T=PF.dump(p); L={}; A_={}; q=dict(fx=[],lights=[])
    for i,nn,fl,par,t,s,C in T:
        o=[1,0,0,0,1,0,0,0,1,0,0,0]
        for c in C:
            if c[1]=='BaseGameProperties':
                for v in c[2].values():
                    if isinstance(v,dict) and 'Transform' in v: o=tr(v['Transform']) or o
        b=A_.get(par,(np.eye(3),np.zeros(3))); R3=np.array(o[:9]).reshape(3,3).T; A_[i]=(b[0]@R3,b[0]@np.array(o[9:])+b[1]); L[i]=[float(x) for x in A_[i][1]]
        for c in C:
            if c[0]=='ParticleInstance':
                for v in c[2].values():
                    if isinstance(v,dict) and 'ParticleSystem' in v: f=os.path.basename(v['ParticleSystem']).replace('.cprt',''); q['fx'].append([f,L[i],v.get('Controls') or {}]); W[f]+=1
            if c[0]=='Light': q['lights'].append([L[i],c[2]]); Lk[str({k:c[2].get(k) for k in('Brightness','Radius','BrightnessUnits')})]+=1
            if c[0]=='Decal': D[os.path.basename(str(re.findall(r'\$[^"\']+cmat',json.dumps(c[2]))))]+=1
    Q[n]=q
json.dump(Q,open('miss_kits.json','w'))
print('effects',[(f,c,f in J['effects']) for f,c in W.most_common()]); print('lights',Lk); print('decals',D)
x=next(q for q in Q.values() if q['lights'])['lights'][0]; print(json.dumps(x)[:1500])
