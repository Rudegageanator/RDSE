import b12_scene as B, os,re,json,struct,collections,numpy as np
from multiprocessing import Pool
S=B.S; C=B.C; OUT=B.OUT
HIDE=re.compile(r'shadow_?caster|shadow_?blocker|light_?blocker|plane_xz|occluder|_collision',re.I)
SLOTHIDE=re.compile(r'^(occluder|shadow_caster|default)(_2sided)?(_[0-9a-f]{8})?$')
def one(a):
    try: return one_(a)
    except Exception as e: import leave; leave.note(e,a[0]); return a[0],None,repr(e)[:200],0,0,0,0,0
def one_(a):
    k,gf,slots=a; m,gf=B.mesh(gf); lost=[s[0] for s in m['subs'] if s[0] not in slots]
    out=[s for s in m['subs'] if SLOTHIDE.match(slots.get(s[0],'m_default'))]
    if out and len(out)<len(m['subs']): m['subs']=[s for s in m['subs'] if s not in out]; drop=len(out)
    else: drop=0
    f=OUT+'mesh/'+k+'.glb'
    used=C.glb(m,slots,f) if not os.path.exists(f) else list(dict.fromkeys(slots.get(s[0],'m_default') for s in m['subs']))
    p=m['pos']; return k,used,sum(s[2] for s in m['subs'])//3,len(p),p.min(0).round(4).tolist(),p.max(0).round(4).tolist(),lost,drop
if __name__=='__main__':
    os.makedirs(OUT+'mesh',exist_ok=True); me,ma,tx,old=B.names11()
    B.world(B.W1); I,L,DC,F=B.rooms(B.ROOMS); raw=len(I); print('raw instances',raw,'lights',len(L),'decals',len(DC),'effects',len(F),flush=True)
    mn={k:c for c,k in ma.items()}; tn={k:c for c,k in tx.items()}; gn={k:p for p,k in me.items()}; mats={}; models={}; bad=[]; jobs=[]; ti={}; reT=set()
    def mat(c):
        q=C.uniq(c,mn)
        if q not in mats:
            f=S.res(c,'materials')
            if not os.path.exists(f): mats[q]={'cmat':c,'tex':[],'shader':''}; bad.append((c,'material file missing')); return q
            b=open(f,'rb').read(); t=[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]; sh=re.search(rb'/([a-z]+)/([0-9a-f]{8})/\*\*\*\*/bundled',b)
            mats[q]={'cmat':c,'tex':[C.uniq(x,tn) for x in t],'shader':sh.group(0).decode()[:14] if sh else ''}
        return q
    slot11={}
    for p in dict.fromkeys(x[0] for x in I if x[0]):
        f=S.res(p,'models')
        if not os.path.exists(f): bad.append((p,'model file missing')); continue
        g,mt,al=B.model(f)
        if not g: bad.append((p,'helper, no shape')); continue
        gf=S.res(g,'models')
        if not os.path.exists(gf): bad.append((p,'mesh file missing: '+g)); continue
        k=me.get(p) or C.uniq(p,gn); slots={s:mat(c) for s,c in mt.items()}; models[p]=k; jobs.append((k,gf,slots,p in me))
    new=[j[:3] for j in jobs if not j[3]]; stat={}; slotj={}
    with Pool(2,B.low) as pool: r=pool.map(one,new,4)
    for k,u,t,v,lo,hi,lost,drop in r:
        if u is None: bad.append((k,'mesh unreadable '+t)); models={p:q for p,q in models.items() if q!=k}; continue
        stat[k]=dict(tris=t,verts=v,lo=lo,hi=hi); slotj[k]=u
        if lost: bad.append((k,'slots without material %s'%lost))
    for k,gf,slots,o in jobs:
        if not o: continue
        try: m,_=B.mesh(gf)
        except Exception as e: bad.append((k,'1-1 mesh unreadable %r'%e)); continue
        p=m['pos']; stat[k]=dict(tris=len(m['idx'])//3,verts=len(p),lo=p.min(0).round(4).tolist(),hi=p.max(0).round(4).tolist(),bol=1)
    out=[]; seen=collections.Counter(); why=collections.Counter()
    for i in I:
        if not i[0]: why['no model: '+i[4]]+=1; continue
        if i[0] not in models: why['model not converted']+=1; continue
        k=models[i[0]]; d={'m':k,'t':[float(v) for v in i[1]],'s':[float(v) for v in i[2]],'r':i[3],'fl':i[5],'n':i[4]}
        if i[0] in me: d['bol']=1
        if i[6]: d['p']=i[6]
        x=None; key=(k,tuple(np.round(d['t'],3)),tuple(np.round(d['s'],3)))
        if i[4]=='Simulated' or '_havok' in k: x='broken copy'
        elif HIDE.search(k): x='helper shape'
        elif all(SLOTHIDE.match(s) for s in slotj.get(k,['x'])): x='helper shape'
        elif i[5]&1 and not i[5]&4: x='switched off in the original'
        elif seen[key]: x='same piece twice'
        if not x: seen[key]+=1
        else: d['x']=x; why[x]+=1
        out.append(d)
    for d in DC: d['m']=mat(d['mat'])
    un=sorted(q for q,d in mats.items()); tu=sorted({t for d in mats.values() for t in d['tex']})
    rm=sorted(k for p,k in models.items() if p in me); rt=[t for t in tu if t in old['tex'] and old['tex'][t]==tn[t]]; rq=[q for q in un if q in old['mats'] and old['mats'][q]['cmat']==mats[q]['cmat']]
    json.dump({'inst':out,'mats':mats,'tex':{t:tn[t] for t in tu}},open(OUT+'scene.json','w')); json.dump({'lights':L,'decals':DC,'fx':F},open(OUT+'others.json','w')); json.dump(slotj,open(OUT+'slots.json','w')); json.dump(stat,open(OUT+'stats.json','w'))
    fix=set(json.load(open(B.BOL+'mesh_fix/list.json')))
    json.dump({'note':'already exported for 1-1, not repeated here. meshes: name -> Unreal folder in /Game/Boletaria; textures in /Game/Boletaria/T, materials in /Game/Boletaria/MI','meshes':{k:('SM_fix/' if k in fix else 'SM/')+k for k in rm},'textures':rt,'materials':rq},open(OUT+'reused.json','w'),indent=0)
    json.dump(bad,open(OUT+'left_out.json','w'),indent=0); vis=[d for d in out if 'x' not in d]
    print('models',len(models),'of which 1-1 has',len(rm),'| new meshes',len(new),'| pieces',len(out),'to draw',len(vis),'| raw check',raw,'=',len(out)+sum(v for k,v in why.items() if 'model' in k)); print('not drawn',dict(why))
    print('materials',len(mats),'reused',len(rq),'textures',len(tu),'reused',len(rt)); print('triangles new',sum(stat[j[0]]['tris'] for j in new if j[0] in stat),'placed',sum(stat[d['m']]['tris'] for d in vis if d['m'] in stat)); print('bad',len(bad)); [print('  ',b) for b in bad[:60]]
    print('shaders',collections.Counter(d['shader'].split('/')[1] if d['shader'] else '-' for d in mats.values()))
