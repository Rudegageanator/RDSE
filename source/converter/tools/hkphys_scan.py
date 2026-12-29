import sys,os,json,glob,collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import brk_hkt as K
R='E:/DemonsSouls/data/other/'; OUT='E:/DemonsSouls/source/nexus_ue/out/hkphys/'
def kind(names):
    if 'hknpRagdollData' in names: return 'ragdoll'
    if 'hclClothContainer' in names or 'hclClothData' in names: return 'cloth'
    if 'hknpPhysicsSystemData' in names or 'hknpPhysicsSceneData' in names: return 'rigid'
    return 'other'
def scan(f):
    t=K.Tag(f); names=collections.Counter(t.name(i) for i in range(1,len(t.I)) if t.I[i][0])
    return dict(file=f[len(R):].replace('\\','/'),kind=kind(names),types=sorted(n for n in names if n.startswith(('hknp','hkp','hcl','hka')) and not n.startswith('hkaBone')))
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); L=[]
    fs=sorted(glob.glob(R+'**/*.chkt',recursive=True))
    for f in fs:
        try: L.append(scan(f))
        except Exception as e: L.append(dict(file=f[len(R):].replace('\\','/'),kind='error',error=repr(e)[:200]))
    json.dump(L,open(OUT+'scan.json','w'),indent=0)
    c=collections.Counter((x['file'].split('/')[0]+'/'+(x['file'].split('/')[1] if x['file'].startswith('props') else ''),x['kind']) for x in L)
    for k,v in sorted(c.items()): print(k,v)
    ty=collections.Counter(t for x in L for t in x.get('types',[])); print(ty.most_common())
