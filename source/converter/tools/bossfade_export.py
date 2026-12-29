import sys,glob,os,struct
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out')
import fx2_prefab as PF
PF.L.CUT=100000
W=['c1030','c2075','c3040','c4000','c4050','c5001','c5010','c5020','c5030','c5031','c5040','c5060','c5080','c5090','c5100','c5110','c6020','c6040','c6050','c7230']
def keys(v):
    if not isinstance(v,dict): return [(0,float(v),0,0)]
    h=bytes.fromhex(v['#a6d90da4'][4:]); n=struct.unpack_from('<I',h,3)[0]; assert len(h)==7+24*n,(len(h),n); r=[]
    for i in range(n):
        t,a,ix,iy,ox,oy=struct.unpack_from('<6f',h,7+24*i); r.append((t,a,iy/ix if abs(ix)>1e-6 else 0,oy/ox if abs(ox)>1e-6 else 0))
    i=v['Input']; assert i['Scale']==1.0 and i['Offset']==0.0; return r
out={}
for f in sorted(glob.glob('E:/DemonsSouls/data/**/c????_*.cgpr',recursive=True)):
    c=os.path.basename(f)[:5]
    if c not in W or c in out: continue
    K=None; C=None
    for x in PF.dump(f):
        for q in x[-1]:
            if q[0]=='CP11General' and q[1]=='ChrRenderModes' and '#564ea1f5' in str(q[2]):
                d=q[2]; d=d if '#564ea1f5' in d else next(v for v in d.values() if isinstance(v,dict) and '#564ea1f5' in v); K=(keys(d['#564ea1f5']),keys(d['#d71c384a']))
        if x[1]=='FX_fade_center':
            t=None;b='-'
            for q in x[-1]:
                if q[1]=='BaseGameProperties': t=q[2]['#f7642d1d']['Transform'][9:]
                if q[1]=='Attachment': b=q[2]['#4e6ecf39']['#8c382efc']
            if t: C=(b,t)
    if K and C: out[c]=(C,K)
L=[]
for c,((b,t),k) in sorted(out.items()):
    L.append(' '.join([c,b]+['%g'%(v*100) for v in (t[0],t[2],t[1])]+sum(([str(len(q))]+['%.5g'%v for r in q for v in r] for q in k),[]))); print(L[-1][:230])
print('missing',[c for c in W if c not in out]); open('E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/bossfade.txt','w',newline='').write('\n'.join(L)+'\n')
