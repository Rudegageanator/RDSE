import glob,struct,os,json
import linkraw as R
from lt_dump import nm,comp
L=set(); Out=[]
for m in('m01','m02','m08'):
  for p in sorted(glob.glob('E:/DemonsSouls/data/other/scripts/worlds/%s*/**/*.cgpr'%m,recursive=True)):
    if 'legacy_instances' in p: continue
    try: T=R.B.tree(p)
    except Exception: continue
    S={c.g:(x,c) for x in T for c in x.c}; G={x.g:x for x in T}; f=os.path.basename(p)[:-5]
    for x in T:
        bx=[c for c in x.c if nm(c.sub) in('Box','Cylinder','Capsule','Sphere')]
        if not bx: continue
        rows=[]; snd=0; fol=[]
        for c in x.c:
            try: q=R.raw(c)
            except Exception: continue
            for part,ev,g,a,mm,d,pl in q:
                y=S.get(g); t,k=struct.unpack('<fi',a[:8]); z=y[0] if y else G.get(g); tk=nm(y[1].sub) if y else '-'
                r=dict(by=nm(c.sub),ev=nm(ev),to=z.n+'#%d'%z.i if z else g.hex()[:8],kind=tk,msg=nm(mm),t=t,k=k,f=a[8],pl=pl.hex()[:60])
                if tk=='SoundEventPlayer':
                    cm=comp(y[1])[2]; r['snd']=cm.get('Common',{}).get('#2fc7b71c'); r['ap']={k:v for k,v in cm.items() if k!='Common'}; r['sph']=[str(comp(q)[2].get('Radius'))+nm(q.sub) for q in y[0].c if nm(q.sub)=='Sphere']; snd=1
                    X=[comp(q)[2] for q in y[0].c if nm(q.sub)=='BaseGameProperties'][0].get('#f7642d1d',{}); r['at']=X.get('Transform')
                rows.append(r)
        if snd:
            B=[comp(q)[2] for q in x.c if nm(q.sub)=='BaseGameProperties'][0]; Out.append(dict(file=f,box=x.n+'#%d'%x.i,base=B,comps={nm(c.sub):comp(c)[2] for c in x.c if nm(c.sub)!='BaseGameProperties'},rows=rows,par=str(getattr(x,'p',None))))
json.dump(Out,open('E:/DemonsSouls/source/nexus_ue/out/next/links/boxsnd.json','w'),indent=0,default=str); print(len(Out))
