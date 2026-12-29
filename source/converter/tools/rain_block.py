import sys,json,struct,re,collections,numpy as np; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
from look import glb
NM=json.load(open(R+'tools/lv_names.json')); W=collections.defaultdict(list)
for k,v in NM.items():
    try: I=json.load(open(R+'export_'+k+'/scene.json',encoding='utf8'))['inst']
    except FileNotFoundError: continue
    for i in I:
        if not re.search('rain_?blocker',i['m']) or 'x' in i: continue
        t=np.array(i['t'],float); M=t[:9].reshape(3,3); s=np.array(i.get('s',[1,1,1]),float)*np.ones(3); n=0
        for name,P,T in glb('export_'+k,i['m']): X=((P*s)@M+t[9:12])[:,[0,2,1]]*100; W[re.sub(r'\d+$','',v)].append(X[T].reshape(-1,9)); n+=len(T)
        print(v,i['m'],n,'triangles')
for w,L in W.items():
    A=np.concatenate(L).astype('<f4'); print(w,len(A),'triangles, from',A.reshape(-1,3).min(0).round(),'to',A.reshape(-1,3).max(0).round())
    if '--live' in sys.argv: open(R+'NexusUE/Content/Ds/Data/rainblock_%s.bin'%w,'wb').write(struct.pack('<i',len(A))+A.tobytes())
