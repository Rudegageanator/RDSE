import sys,os,json,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, hkphys_common as H
ROOT='E:/DemonsSouls/source/nexus_ue/'; CT={5126:('f4',4),5123:('u2',2),5125:('u4',4),5121:('u1',1)}; NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
_cache={}
def glb(p):
    if p in _cache: return _cache[p]
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); o=20+n+8; out=[]
    def acc(i):
        a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; t,z=CT[a['componentType']]; c=NC[a['type']]
        st=v.get('byteStride',z*c); s=o+v.get('byteOffset',0)+a.get('byteOffset',0)
        if st==z*c: return np.frombuffer(b,'<'+t,a['count']*c,s).reshape(a['count'],c)
        return np.array([np.frombuffer(b,'<'+t,c,s+k*st) for k in range(a['count'])])
    for mi,m in enumerate(j.get('meshes',[])):
        for pi,pr in enumerate(m['primitives']):
            if 'POSITION' in pr['attributes']: out.append((m.get('name',''),mi,pi,acc(pr['attributes']['POSITION']).astype(float),j['materials'][pr['material']].get('name') if 'material' in pr and j.get('materials') else None))
    _cache[p]=out; return out
def near(P,V):
    d=np.full(len(P),1e9)
    for k in range(0,len(V),4000):
        q=V[k:k+4000]; d=np.minimum(d,np.sqrt(((P[:,None,:]-q[None])**2).sum(-1)).min(1))
    return d
def cands(grp,o):
    if grp=='characters':
        L=glob.glob(ROOT+'export_*/game/enemy/%s/*.glb'%o)+glob.glob(ROOT+'export_bol/enemy/%s/*.glb'%o)
        return [p for p in L if not os.path.basename(p).startswith(('wp_',)) and '_moves' not in p and '/anim/' not in p.replace('\\','/')]
    if grp=='parts':
        f=o.split('/')[0]; return glob.glob(ROOT+'export_bol/armor/%s*.glb'%f)+glob.glob(ROOT+'export_bol/hair/%s*.glb'%f)
    return []
if __name__=='__main__':
    C=json.load(open(ROOT+'NexusUE/Content/Ds/Data/cloth.json')); out={}; n=ok=0
    for grp in ('characters','parts'):
        for o,files in C[grp].items():
            cs=cands(grp,o)
            for k,f in files.items():
                for pc in f['pieces']:
                    if pc['ue']['kind']!='mesh': continue
                    n+=1; P=(H.P@(np.array(pc['pos'],float)/100).T).T; best=None
                    for g in cs:
                        try: prims=glb(g)
                        except Exception as e: continue
                        for name,mi,pi,V,mat in prims:
                            d=near(P,V); sc=(float((d<0.01).mean()),-float(d.mean()))
                            if best is None or sc>best[0]: best=(sc,dict(glb=os.path.relpath(g,ROOT).replace('\\','/'),mesh=name,mesh_index=mi,primitive=pi,material=mat,within_1cm=round(sc[0],3),mean_cm=round(-100*sc[1],2)))
                    out.setdefault(grp,{}).setdefault(o,{}).setdefault(k,[]).append(dict(sim=pc['sim'],cloth=pc['cloth'],match=best[1] if best else None))
                    if best and best[0][0]>0.5: ok+=1
                    print('%-10s %-48s %-30s %s'%(o[:10],k[:48],pc['sim'][:30],(best[1]['glb'].split('/')[-1],best[1]['mesh'][:40],best[1]['primitive'],best[1]['within_1cm'],best[1]['mean_cm']) if best else 'no candidate glb'))
    json.dump(out,open(ROOT+'out/hkphys/cloth_match.json','w'),indent=1); print('mesh cloth pieces',n,'matched (>50% particles on a vertex)',ok)
