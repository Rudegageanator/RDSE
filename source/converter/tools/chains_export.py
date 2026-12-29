import sys,os,glob,json,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out']
import numpy as np, propanim_export as P, lt_dump as L, b12_scene as B12
W='E:/DemonsSouls/data/other/scripts/worlds/'; OUT=R+'export_chains/'
def desc(T,i):
    for j in T[i].ch or []: yield j; yield from desc(T,j)
def place(x):
    for k in x.c:
        q=k.b.find(P.T,k.o,k.e)
        if q>=0: return np.array(struct.unpack_from('<12f',k.b,q+5)[9:12],float)
    return np.full(3,1e9)
def f3(v): return [round(float(x),2) for x in v]
SC=collections.defaultdict(list)
for f in sorted(glob.glob(R+'export*/scene.json')+glob.glob(R+'export_void/*/*/scene.json')+glob.glob(R+'export_void/*/scene.json')):
    I=json.load(open(f,encoding='utf8')); I=I.get('inst',[]) if isinstance(I,dict) else []; I=I if isinstance(I,list) else list(I.values()); d=os.path.dirname(f)
    re_=json.load(open(d+'/reused.json')) if os.path.exists(d+'/reused.json') else {}
    for x in I:
        if 'x' not in x and 'm' in x and 't' in x: SC[x['r']].append((os.path.relpath(d,R),x['m'],x['t'],re_.get('meshes',{}).get(x['m'],x['m']) if x.get('bol') else x['m']))
rows=[]; props={}; miss=collections.Counter(); seen=set()
for f in sorted(glob.glob(W+'*/*/_cmn/*.cgpr')+glob.glob(W+'*/_cmn/*.cgpr')):
    if '/test/' in f.replace('\\','/'): continue
    try: T=L.B.tree(f)
    except Exception: continue
    room=os.path.basename(f)[:-5]
    for i,x in enumerate(T):
        c={L.comp(k)[1]:k for k in x.c}
        if 'Chain' not in c or 'Skin' not in c: continue
        ch=next((L.comp(k)[2] for k in x.c if L.comp(k)[0]=='RigidBody' and L.comp(k)[1]=='Chain'),None)
        if not ch: continue
        cm=L.comp(c['Skin'])[2]['Instance'].get('Model') or ''; key=P.key_of(cm)
        if not cm.startswith('$/props/') or 'augite' in key or 'drooping' in key: continue
        b=ch['#14610050']; mo=b['Motion']; pl=place(x); con=ch['#bc82c292']['Data']
        hit=sorted((float(np.abs(np.array(t[9:12])-pl).max()),ex,mn,t,ue) for ex,mn,t,ue in SC.get(room,[]) if P.stem(mn+'.x')==key or mn==key)
        ev=[L.comp(k)[2]['Common']['#2fc7b71c'] for j in desc(T,i) for k in T[j].c if L.comp(k)[1]=='SoundEventPlayer']
        if not hit or hit[0][0]>.02: miss[(room,key,round(hit[0][0],2) if hit else None)]+=1; continue
        d,ex,mn,t,ue=hit[0]; q=(ue,)+tuple(f3([t[9]*100,t[11]*100,t[10]*100]))
        if q in seen: continue
        seen.add(q); h=next((e for e in ev if e.endswith('_hit')),'-'); s=next((e for e in ev if not e.endswith('_hit')),'-'); props.setdefault(key,cm)
        rows.append((ue.split('/')[-1],)+q[1:]+(key,ch['#e87b1125'],round(b['Shape']['Radius']*100,2),mo.get('#198200c6',mo.get('LinearDamping',0)),mo.get('#1f6c53e1',mo.get('AngularDamping',0)),con.get('#dd41d1c3',con.get('ConeAngularLimit',45)),h,s,room))
for r in rows: print(*r)
print('missing',dict(miss))
if 'list' in sys.argv: sys.exit()
def skel_only(cm,m,clip):
    n=P.key_of(cm)
    for f in glob.glob(P.D+'animations/props/**/*.cskl',recursive=True):
        if os.path.basename(f)[:-5].lower()==n: return P.skel(f),f
    raise ValueError('no skeleton '+n)
P.OUT=OUT; P.skeleton_for=skel_only
class NoClip(list):
    def __iter__(self): return iter(())
for k,cm in sorted(props.items()): v=P.export(k,cm,NoClip(['-']),True); print(k,v['bones'],'bones',v['slots'])
json.dump(dict(props={k:dict(clips={}) for k in props},inst=[[r[1],r[2],r[3],r[0],r[4]] for r in rows]),open(R+'out/chains_imp.json','w'))
with open(OUT+'chains.txt','w',newline='\n') as o:
    o.write('# tools/chains_export.py: static piece, place (cm), skinned twin, master joint, capsule radius (cm), linear and angular damping, cone (deg), sound of a hit, sound of sliding, world\n')
    for r in rows: o.write(' '.join(str(y) for y in r[:-1])+' '+('TutorialDragon' if r[-1][:6]=='m08_02' else {'m02':'Boletaria','m03':'Storms','m04':'Latria','m05':'Valley','m06':'Stonefang','m08':'Tutorial'}[r[-1][:3]])+'\n')
print(len(rows),'chains')
