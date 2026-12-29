import sys,os,json,tempfile
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; B='E:/DemonsSouls/data/other/cp11demonssouls/dvdroot/obj/'
for q in(R+'tools',R+'clean'):
    if q not in sys.path: sys.path.append(q)
def mesh(d):
    import numpy as np
    T=d['meshTree']; lo,hi=(np.array(T['domain'][k][:3],float) for k in('min','max')); PV=T['packedVertices']; SV=T['sharedVertices']; SI=T['sharedVerticesIndex']; V=[]; F=[]; most=np.array([(1<<21)-1,(1<<21)-1,(1<<22)-1],float)
    for s in T['sections']:
        c=np.array(s['codecParms'],float); f,n,fs,fp,np_=(s[k] for k in('firstPackedVertexIndex','numPackedVertices','firstSharedVertexIndex','firstPrimitiveIndex','numPrimitives'))
        def at(i):
            if i<n: v=PV[f+i]; return c[:3]+c[3:]*np.array([v&0x7ff,v>>11&0x7ff,v>>22&0x3ff],float)
            v=SV[SI[fs+i-n]]; return lo+(hi-lo)*np.array([v&0x1fffff,v>>21&0x1fffff,v>>42&0x3fffff],float)/most
        for p in T['primitives'][fp:fp+np_]:
            i=p['indices']
            if i==[0xde,0xad,0xde,0xad]: continue
            k=len(V); V+=[at(j) for j in(i if i[3]!=i[2] else i[:3])]; F.append((k,k+1,k+2))
            if i[3]!=i[2]: F.append((k,k+2,k+3))
    return np.array(V),F
def bodies(raw):
    import numpy as np,hkphys_common as H
    f=tempfile.NamedTemporaryFile(suffix='.hkt',delete=False); f.write(raw); f.close()
    try: t=H.K.Tag(f.name)
    finally: os.remove(f.name)
    O=[]
    def add(ref,M,o):
        n=t.name(ref[1]); s=H.obj(t,ref)
        if n=='hknpCompressedMeshShape':
            V,F=mesh(H.obj(t,s['data'])); V=(M@np.c_[V,np.ones(len(V))].T).T[:,:3]; o.append((V,F))
        elif n=='hknpCompoundShape' or n.endswith('CompoundShape'):
            for e in s['instances']['elements']:
                if not e.get('isEmpty'): add(e['shape'],M@H.hk_transform(e['transform']),o)
        elif 'hull' in s and s['hull'].get('faces') and len(H.vtx(s['hull']))>3:
            V=H.vtx(s['hull']); X=s['hull']['indices']; X=[x if isinstance(x,int) else next(iter(x.values())) for x in X]; F=[]
            for y in s['hull']['faces']: a,n=y['firstIndex'],y['numIndices']; F+=[(X[a],X[a+k],X[a+k+1]) for k in range(1,n-1)]
            o.append(((M@np.c_[V,np.ones(len(V))].T).T[:,:3],F))
        else:
            for p in H.shape(t,ref,M):
                if p['t'] not in('sphere','capsule'): raise ValueError(str(p)[:80])
                a=np.array([p['c'],p['c']] if p['t']=='sphere' else [p['a'],p['b']],float); w=a[1]-a[0]; w=w/np.linalg.norm(w) if np.linalg.norm(w)>1e-6 else np.array([0,1.,0]); u=np.cross(w,[1,0,0] if abs(w[0])<.9 else [0,0,1]); u/=np.linalg.norm(u); v=np.cross(w,u); V=[]
                for k in range(7):
                    q=np.pi*k/6
                    for g in range(10): V.append(a[int(k>3)]-w*p['r']*np.cos(q)+p['r']*np.sin(q)*(u*np.cos(g*np.pi/5)+v*np.sin(g*np.pi/5)))
                o.append((np.array(V),[f for k in range(6) for g in range(10) for f in((10*k+g,10*k+(g+1)%10,10*k+10+g),(10*k+(g+1)%10,10*k+10+(g+1)%10,10*k+10+g))]))
    for i in H.find(t,'hknpPhysicsSystemData'):
        for b in t.item(i)[0]['bodyCinfos']:
            q=np.asarray(b['orientation'],float); o=[]; add(b['shape'],H.m4(H.qmat(q/np.linalg.norm(q)),np.asarray(b['position'][:3],float)),o); O.append((b['name'],o))
    return O
def main():
    import bnd3
    J=json.load(open(D+'objects.json',encoding='utf8')); L=[]; n=[0,0,0]; bad=[]
    f3=lambda v:' '.join('%.5g'%(100*x) for p in v for x in(p[0],p[2],p[1]))
    for k in sorted(J):
        f=B+k[:5]+'.objbnd'
        if not J[k].get('boxes') or not os.path.exists(f) or not(len(k)==5 or k.startswith('o0500_')): continue
        r=bnd3.bnd(f); h=next((v for x,v in r.items() if x.endswith('.hkt')),None)
        if h is None: L.append('N '+k); n[0]+=1; continue
        try: O=bodies(h)
        except Exception as x: bad.append((k,repr(x)[:80])); continue
        L.append('O '+k); n[1]+=1
        for b,S in O:
            if not S: continue
            V=[v for v,_ in S]; at=[0]
            for v in V: at.append(at[-1]+len(v))
            n[2]+=1; L.append('m %s %d %s %s'%(b.replace(' ','_'),at[-1],' '.join(f3(v) for v in V),' '.join(str(q+a) for (_,F),a in zip(S,at) for y in F for q in y)))
    assert n[0]>10 and n[1]>60 and len(bad)<5,(n,bad[:4])
    with open(D+'objcol.txt','w',encoding='ascii',errors='replace',newline='\n') as h: h.write('\n'.join(L)+'\n')
    print('objects without a shape %d, with their own %d, pieces %d, not read %d'%(*n,len(bad)),bad[:4])
if __name__=='__main__': main()
