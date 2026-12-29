import sys,os,re,json,glob,struct
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out/next/fps')
import numpy as np, cmsh, char_mesh as C, char_skel as K, char_export as X, enemy_export as E, lodlist as LL
R='E:/DemonsSouls/source/nexus_ue/'; DA='E:/DemonsSouls/data/'; OUT=R+'export_lodb/'
CT={5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}; NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}
def gl(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; return json.loads(b[20:20+n]),b[28+n:]
def acc(j,b,i):
    a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; c=NC[a['type']]; return np.frombuffer(b,CT[a['componentType']],a['count']*c,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(a['count'],c)
def creatures():
    for d in sorted(glob.glob(R+'export*/enemy/*/parts.json')+glob.glob(R+'export*/game/enemy/*/parts.json')): yield d.replace('\\','/')[:-10]
_c={}
def rd(f):
    if f not in _c:
        try: _c[f]=C.read(f)
        except Exception as e: _c[f]=None
    return _c[f]
def models(j,b,ch,skel):
    P={}
    for p in j['meshes'][0]['primitives'] if len(j['meshes'])==1 else [q for m in j['meshes'] if m['name']!='anim_marker' for q in m['primitives']]: P.setdefault(p['attributes']['POSITION'],[]).append(p)
    D=sorted(set(glob.glob(DA+'models/characters/'+ch+'*/**/*.cmdl',recursive=True)+glob.glob(DA+'models/characters/'+skel+'*/**/*.cmdl',recursive=True))); out=[]
    for a in P:
        pos=acc(j,b,a); hit=None
        for d in D:
            L=LL.lods(d)
            if not L: continue
            f=E.alt(L[0][0])
            if not os.path.exists(f): continue
            m=rd(f)
            if m is not None and len(m['pos'])==len(pos) and np.abs(m['pos']-pos).max()<1e-3: hit=(os.path.basename(d)[:-5],d,L); break
        out.append((len(pos),hit))
    return out
def files(d):
    c=d.split('/')[-2]; F=[]
    for f in sorted(glob.glob(d+'*_moves.glb')+glob.glob(d+'part_*.glb')): F.append(f.replace('\\','/'))
    return c,F
KEEP=0.8; MOST=6
def pick(L,rad,q):
    if q is None: return 0
    ph=1080*rad*q*.999
    for i,(p,s) in enumerate(L):
        if ph>=s: return i
    return len(L)-1
def radius(m): return float(np.linalg.norm(m['pos'].max(0)-m['pos'].min(0))/2)
def make(d,only):
    c,F=files(d); J=json.load(open(d+'parts.json')); skel=J['skeleton']; M={}
    for f in F:
        j,b=gl(f); mo=models(j,b,c,skel)
        if any(h is None for _,h in mo): print('   ',c,os.path.basename(f),'has a model that is not found: file left out'); continue
        M[f]=(j,b,[h for _,h in mo])
    if not any(f.endswith('_moves.glb') for f in M): print('  ',c,'left out: its body is not found'); return None
    Q=set(); mods={}
    for f,(j,b,H) in M.items():
        for h in H:
            L=[(E.alt(p),s) for p,s in h[2]]; L=[(p,s) for p,s in L if os.path.exists(p) and rd(p) is not None and 'bi' in rd(p)]; rad=radius(rd(L[0][0])); mods.setdefault(f,[]).append((h[0],h[1],L,rad))
            for i in range(1,len(L)):
                if L[i-1][1]>0: Q.add(L[i-1][1]/(1080*rad))
    ld=[f for f in mods if f.endswith('_moves.glb')]; big=max(mods,key=lambda f:sum(len(rd(L[0][0])['pos']) for _,_,L,_ in mods[f])); size=lambda f:sum(len(rd(L[0][0])['pos']) for _,_,L,_ in mods[f])
    if size(ld[0])<.3*size(big): ld=[big]
    tot=lambda q:sum(len(rd(L[pick(L,rad,q)][0])['pos']) for f in ld for _,_,L,rad in mods[f]); steps=[(None,tot(None))]
    for q in sorted(Q,reverse=True):
        t=tot(q)
        if t<=KEEP*steps[-1][1] and len(steps)<MOST: steps.append((q,t))
    if len(steps)<2: print('  ',c,'no coarser models'); return None
    SK=K.load(glob.glob(DA+'animations/characters/'+skel+'/_cmn/*.cskl')[0]); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1; X.IB=IB; out=OUT+c+'/'; os.makedirs(out,exist_ok=True); R_=[]
    for f in M:
        j,b,H=M[f]; name=os.path.basename(f)[:-4]; jn=[j['nodes'][i]['name'] for i in j['skins'][0]['joints']]; bones=[X.N.index(n) for n in jn]; nodes,_=X.skel_nodes(bones)
        if any(np.abs(np.array(n.get('translation',[0,0,0]))-np.array(j['nodes'][i].get('translation',[0,0,0]))).max()>1e-4 for n,i in zip(nodes,j['skins'][0]['joints'])): print('   ',c,name,'rest pose differs: left out'); continue
        base={m['name'] for m in j['materials']}; row=[]; nam={}
        by={}
        for p in [q for m in j['meshes'] if m['name']!='anim_marker' for q in m['primitives']]: by.setdefault(p['attributes']['POSITION'],[]).append((j['accessors'][p['indices']]['count'],j['materials'][p['material']]['name']))
        for (n,cm,L,rad),a in zip(mods[f],by):
            m=rd(L[0][0]); sl=E.borrow(E.slotfix(C.slots(cm),[x[0] for x in m['subs']]),L[0][0]); cnt={}
            for x in m['subs']: cnt[X.mname(sl[x[0]])]=cnt.get(X.mname(sl[x[0]]),0)+x[2]
            for k,v in cnt.items():
                h=[q for c_,q in by[a] if c_==v]
                if k not in base and len(h)==1: nam[k]=h[0]; print('   ',c,name,'material',k,'->',h[0])
        for i,(q,_) in enumerate(steps[1:],1):
            P=[]; nv=0; bad=None
            for n,cm,L,rad in mods[f]:
                m=rd(L[pick(L,rad,q)][0]); sl=E.borrow(E.slotfix(C.slots(cm),[x[0] for x in m['subs']]),L[0][0]); sl={k:nam.get(X.mname(v),v) for k,v in sl.items()}; P.append((n,m,sl,np.zeros(len(m['pos']),bool))); nv+=len(m['pos'])
                w=set(np.unique(m['bi'][m['bw']>0]).tolist())-set(bones)
                if w: bad='bones the first LOD has not got: %s'%[X.N[x] for x in w][:6]
                u=[X.mname(v) for v in sl.values() if X.mname(v) not in base]
                if u: bad='materials the first LOD has not got: %s'%u
            if bad: print('   ',c,name,'LOD',i,bad)
            g=out+'%s__L%d.glb'%(name,i); X.build(g,P,bones); row.append(dict(file=g,q=q,verts=nv,bad=bad))
        R_.append(dict(asset='/Game/Ds/%s/%s/%s/SkeletalMeshes/%s'%(c,name,name,name),verts=sum(len(rd(L[0][0])['pos']) for _,_,L,_ in mods[f]),lods=row))
    r=max((x for f in mods for x in mods[f]),key=lambda x:len(rd(x[2][0][0])['pos']))[3]
    print(c,'| LODs from metres (lens 0.35)',['%.1f'%(1/(q*.35)) for q,_ in steps[1:]],'|',' ; '.join('%s %d: %s'%(os.path.basename(x['asset']),x['verts'],' '.join(str(l['verts']) for l in x['lods'])) for x in R_)); return dict(creature=c,dir=d,files=R_)
if __name__=='__main__':
    only=sys.argv[2:]
    if sys.argv[1]=='make':
        J={}
        for d in creatures():
            c=d.split('/')[-2]
            if (only and c not in only) or c in J: continue
            if not os.path.exists(R+'NexusUE/Content/Ds/%s/%s_moves/%s_moves/SkeletalMeshes/%s_moves.uasset'%(c,c,c,c)): continue
            try: x=make(d,only)
            except Exception as e: print('  ',c,'FAILED',repr(e)[:200]); continue
            if x: J[c]=x
        f=OUT+'lods.json'; old=json.load(open(f)) if os.path.exists(f) and only else {}; old.update(J); json.dump(old,open(f,'w'),indent=1)
        T=['# where on the coarser models of a creature are shown (1 / metre; made by tools/bodylod.py from the original\'s SwitchSize): creature, LOD 1, LOD 2 ...']+['%s %s'%(k,' '.join('%.5f'%l['q'] for l in v['files'][0]['lods'])) for k,v in sorted(old.items())]; open(OUT+'bodylod.txt','w',newline='\n').write('\n'.join(T)+'\n'); print(len(J),'creatures,',sum(len(x['files']) for x in J.values()),'meshes'); sys.exit()
    for d in creatures():
        c,F=files(d)
        if only and c not in only: continue
        skel=json.load(open(d+'parts.json'))['skeleton']; print('==',c,d.split('nexus_ue/')[1])
        for f in F:
            j,b=gl(f)
            for n,h in models(j,b,c,skel):
                if not h: print('   ',os.path.basename(f),n,'NOT FOUND'); continue
                print('   ',os.path.basename(f),h[0],' '.join('%g:%s'%(s,(lambda q:'%d'%len(q['pos'])+('' if 'bi' in q else 'rigid') if q else '?')(rd(E.alt(p))) if os.path.exists(E.alt(p)) else '%g:-'%s) for p,s in h[2]))
