import sys,json,math,collections; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'out'); import os; os.chdir(R+'out'); import lt_dump as L
LAYER={None:2,'#a7e787cf':5,'#a5e784a9':3,'#a4e78316':4}
def read(worlds):
    rows=collections.defaultdict(list)
    for w in worlds:
        for p in L.files('worlds/%s/**/*.cgpr'%w):
            for x in L.B.tree(p):
                for c in x.c:
                    a=L.comp(c)
                    if a[0]!='Decal': continue
                    d=a[2].get('#e211bce2',{}); t,s=L.B.xform(x); v=lambda k,df: (d.get(k) or {}).get('Value',df) if isinstance(d.get(k),dict) else d.get(k,df)
                    lay=(d.get('#786f1e52') or {}).get('#09258d3b')
                    rows[x.n].append(dict(n=x.n,alpha=v('Alpha',1.),fade=[d.get('#462b11a6',0.),d.get('#472b1339',0.),d.get('#442b0e80',0.)],layer=LAYER.get(lay,'?'+str(lay)),level=d.get('#52c7884c',0),fade_start=d.get('#5c6db65f',50.),fade_end=d.get('#f8966b2a',20.),second=v('#c14da2f7',1.),centre=[t[9+i]-0.5*s[2]*t[6+i] for i in range(3)]))
    return rows
def pick(rows,n,c): return min(rows.get(n,[]),key=lambda r:math.dist(r['centre'],c),default=None)
if '--check' in sys.argv:
    P=json.load(open(R+'export_decal/placements.json'))['tutorial']; rows=read(['m08_00_00_00','m08_01_00_00']); bad=collections.Counter()
    for p in P:
        r=pick(rows,p['n'],p['centre'])
        for k in('alpha','fade','layer','level','fade_start','fade_end','second'):
            a,b=r[k],p[k]; same=all(abs(x-y)<1e-4 for x,y in zip(a,b)) if isinstance(a,list) else (a==b if isinstance(a,(int,str)) else abs(a-b)<1e-4)
            if not same: bad[k]+=1
    print('tutorial placements',len(P),'differences per field',dict(bad)); sys.exit()
O=json.load(open(R+'export_void/tut/m08_02/others.json'))['decals']; rows=read(['m08_02_00_00']); out=[]
for o in O:
    t=o['t']; s=o['s']; c=[t[9+i]-0.5*s[2]*t[6+i] for i in range(3)]; r=pick(rows,o['n'],c); assert r and math.dist(r['centre'],c)<1e-3,(o['n'],c)
    out.append(dict(r,room=o['room'],m=o.get('m')))
print('m08_02 decals',len(out),'layers',collections.Counter(x['layer'] for x in out))
json.dump(out,open(R+'export_void/tut/m08_02/decal_placements.json','w'),indent=0)
