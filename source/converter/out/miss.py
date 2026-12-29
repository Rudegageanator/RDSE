import sys,json,re,os; sys.argv=['x']
import fx2_prefab as PF, fx2_eff as E, collections
txt=open('../NexusUE/Content/Ds/Data/fxg.txt').read(); K={l[2:].strip() for l in txt.split('\n') if l.startswith('K ')}; H=set()
for l in txt.split('\n'):
    if l.startswith('H '): H|=set(l.split('|')[-1].split()[1:])
m=sorted(n for n in H if n not in K and 'C g:'+n+'\n' not in txt)
J=json.load(open('../export_fx2/gameplay_fx.json')); N={}; 
for a in E.E: 
    r=E.E.get(a); n=os.path.basename(str(r)).replace('.cgpr',''); N[n]=r
got=0; use=collections.Counter(); bad=[]; R={}
for n in m:
    p=PF.path(N[n]) if n in N else None
    if not p: 
        import glob; g=glob.glob('E:/DemonsSouls/data/other/**/'+n+'.cgpr',recursive=True); p=g[0] if g else None
    if not p: bad.append(n); continue
    R[n]=p
print(len(m),'found',len(R),'no file',bad[:6],len(bad))
for n in ('energy_slash_sm_stone_outdoor_105000001','metal_slash_sm_grass_100000005','fire_slash_sm_wood_104000004'):
    if n in R:
        print('#',n)
        for i,nn,fl,par,t,s,C in PF.dump(R[n]):
            print('  ',i,nn,par); [print('      ',c[0],c[1],json.dumps(c[2],ensure_ascii=False)[:260]) for c in C]
json.dump(R,open('miss.json','w'))
