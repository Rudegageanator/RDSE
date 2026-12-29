import json,os,re,struct,glob,fx2_prefab as PF
import numpy as np
PF.L.CUT=4000; R={}; J=json.load(open('../export_fx2/gameplay_fx.json',encoding='utf8'))
def blink(v):
    b=bytes.fromhex(v[4:]); n=b[3]; return [struct.unpack_from('<2f',b,7+24*i) for i in range(n)]
for p in sorted(glob.glob('E:/DemonsSouls/data/other/particles/**/*.cgpr',recursive=True)):
    if b'vfx_impact_decal' not in open(p,'rb').read(): continue
    M={}; q=[]; n=os.path.basename(p)[:-5]
    for i,nn,fl,par,t,s,C in PF.dump(p):
        m=np.eye(4)
        if t is not None and len(t)==12: m[:3,:3]=np.array([t[0:3],t[3:6],t[6:9]]).T; m[:3,3]=t[9:12]
        sc=np.array(s if s else [1,1,1],float); W=M.get(par,np.eye(4))@m; L=dict(W=W); M[i]=W
        for c in C:
            if c[0]!='Decal': continue
            d=c[2]['#e211bce2']; k=re.search(r'decal_(\w+)\.cmat',d['Material'])[1]; a=d['Alpha']; ks=blink(a['#a6d90da4']) if isinstance(a,dict) else [(0,1),(99,1)]
            A=W[:3,:3]; ce=W[:3,3]-0.5*sc[2]*A[:,2]; q.append(dict(k=k,c=[round(float(x),4) for x in ce],s=[float(x) for x in sc],z=[round(float(x),3) for x in A[:,2]],x=[round(float(x),3) for x in A[:,0]],life=fl,keys=[[round(x,3) for x in y] for y in ks]))
    R[n]=q
json.dump(R,open('marks.json','w')); print(len(R)); 
for n in('fire_slash_sm_stone_outdoor_104000001','fire_slash_lg_stone_outdoor_104001001','energy_slash_sm_wood_105000004','fire_arrow_sm_weapon_104000000'): print(n,*R.get(n,[]),sep='\n  ')
print([n for n in R if 'slash' not in n])
