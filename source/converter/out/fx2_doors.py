import sys,re; sys.path.insert(0,'.')
import fx2_pl as PL, struct
sys.path.append('E:/DemonsSouls/source/nexus_ue/tools')
import scene
pat=re.compile(rb'fogdoors/|fd_m0[28]|fog_?door|seal_break|FogDoor|fog_door_haze|Emissive_fog',re.I)
def tr(q):
    k=q.find(scene.T); return [round(x,3) for x in struct.unpack_from('<12f',q,k+5)] if k>=0 else None
if __name__=='__main__':
    for r in sys.argv[1:]:
        print('#####',r); X=PL.comps(r)
        for i,(n,fl,par,C) in enumerate(X):
            hit=[h for h,q in C if pat.search(q)]
            if hit or pat.search(n.encode()):
                t=next((tr(q) for h,q in C if h=='c1a69458'),None); print('##',i,n,fl,par,'t',t,'comps',[h for h,q in C])
                for h,q in C:
                    if h in hit: s=[x.decode() for x in re.findall(rb'[ -~]{5,}',q)]; print('    ',h,len(q),s[:60] if len(q)<60000 else [x for x in s if pat.search(x.encode())][:40])
