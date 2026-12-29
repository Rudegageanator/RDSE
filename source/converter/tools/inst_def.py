import sys,os,re,json,glob,collections; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
import inst_pieces as IP; from b12_scene import S,model
L=json.load(open(R+'export_lyr/layers.json',encoding='utf8')); by=collections.defaultdict(list)
for q,d in L.items():
    if d.get('cmat'): by[d['cmat'].lower()].append(q)
OL=json.load(open(R+'out/objlyr.json',encoding='utf8')) if os.path.exists(R+'out/objlyr.json') else {}
C=collections.defaultdict(collections.Counter); H=collections.defaultdict(collections.Counter); mm={}; miss=set(); np=0
for f in sorted(glob.glob(IP.W+'*/**/*.cgpr',recursive=True)):
    if '/test/' in f.replace('\\','/'): continue
    try: P=IP.pieces(f)
    except Exception as x: print('unreadable',f,repr(x)[:80]); continue
    for m,t,s,n,v in P:
        if not m: continue
        np+=1
        if m not in mm:
            q=S.res(m,'models')
            try: mm[m]=sorted({c.lower() for c in model(q)[1].values()})
            except Exception: mm[m]=[]; miss.add(m)
        k=tuple(round(x,6)+0.0 for x in v) if v else (1.0,)*4
        for c in mm[m]: (H if n=='Simulated' or '_havok' in m else C)[c][k]+=1
print('pieces',np,'models',len(mm),'without material list',len(miss),sorted(miss)[:5])
out={}
for c in set(C)|set(H):
    k=C[c] or H[c]
    for q in by.get(c,[])+[c]:
        out[q]=dict(**{'def':list(k.most_common(1)[0][0])},n=sum(k.values()),vals=[[list(a),b] for a,b in k.most_common(40)],kinds=len(k),only_broken=not C[c])
json.dump(out,open(R+'out/inst_def.json','w'),indent=0)
P=json.load(open(R+'out/inst_progs.json')); need=[k for h,(i,ks) in P.items() for k in ks]
no=[q for q in need if q not in out]; print('surfaces reading numbers',len(need),'never placed',len(no),no)
print(collections.Counter('1' if out[q]['def']==[1]*4 else '0' if out[q]['def']==[0]*4 else 'other' for q in need if q in out),'with one value only',sum(out[q]['kinds']==1 for q in need if q in out))
