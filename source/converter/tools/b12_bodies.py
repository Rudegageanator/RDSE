import leave
import b12_scene as B, re,os,json,collections,numpy as np, char_mesh as CM, char_skel as K, char_anim as A, obj_export as OE, brk_props as P
S=B.S; C=B.C; OUT=B.OUT; AN=B.D+'animations/'
def find(p,ext): return AN+p[2:].replace('/****/','/_cmn/')
if __name__=='__main__':
    sc=json.load(open(OUT+'scene.json')); st=json.load(open(OUT+'stats.json')); sl=json.load(open(OUT+'slots.json')); B.world(B.W1); rows=[]; made={}; bad=[]
    mn={d['cmat']:q for q,d in sc['mats'].items()}; tn={v:k for k,v in sc['tex'].items()}
    o=json.load(open(B.BOL+'scene.json')); names={q:d['cmat'] for q,d in o['mats'].items()}; names.update({q:d['cmat'] for q,d in sc['mats'].items()}); tnames={k:v for k,v in o['tex'].items()}; tnames.update(sc['tex'])
    def mat(c):
        q=C.uniq(c,names)
        if q not in sc['mats']:
            b=open(S.res(c,'materials'),'rb').read(); t=[x.decode() for x in re.findall(rb'\$/[ -~]*?\.ctxr',b)]; sh=re.search(rb'/([a-z]+)/([0-9a-f]{8})/\*\*\*\*/bundled',b)
            sc['mats'][q]={'cmat':c,'tex':[C.uniq(x,tnames) for x in t],'shader':sh.group(0).decode()[:14] if sh else ''}
            for x,k in zip(t,sc['mats'][q]['tex']): sc['tex'][k]=x
            print('   new material',q)
        return q
    for r in B.ROOMS:
        with leave.thing(r):
         for x in P.tree(P.path(r)):
             if x.n!='generic_dead_body': continue
             raw=lambda c:c.b[c.o-9:c.e]; g=lambda e:[y.decode() for c in x.c for y in re.findall(rb'\$/[ -~]+?\.'+e+rb'(?=[^a-z0-9]|$)',raw(c)+b'\0')]
             cm=list(dict.fromkeys(g(b'cmdl'))); sk=g(b'cskl'); an=g(b'cani'); t,s=P.xform(x)
             for m in cm:
                 key=(m,sk[0] if sk else '',an[0] if an else '')
                 if key not in made:
                     try:
                         f=S.res(m,'models'); gm,mt,_=B.model(f); gf=S.res(gm,'models'); M=CM.read(gf); n='body_'+C.nm(m)+('_'+C.nm(an[0]) if an else '')
                         if sk and 'bi' in M:
                             q=OE.skel(find(sk[0],'cskl')); W=q['W']; note='bind pose'
                             if an:
                                 a=A.load(find(an[0],'cani')); assert a['quat'].shape[1]==q['n'],(a['quat'].shape,q['n']); W=K.world(K.mats(a['scale'],a['quat'],a['trans']),q['parent'])[-1]; note='%s frame %d'%(C.nm(an[0]),a['n']-1)
                             T=W@q['IB']; w=M['bw']/255.; w=w/np.maximum(w.sum(1,keepdims=True),1e-9); X=np.einsum('vk,vkab->vab',w,T[M['bi']]); zero=M['bw'].sum(1)==0; X[zero]=np.eye(4)
                             pos=np.einsum('vab,vb->va',X[:,:3,:3],M['pos'])+X[:,:3,3]; nn,tt,sg=C.cmsh.frame(M['qut']); nn=np.einsum('vab,vb->va',X[:,:3,:3],nn); tt=np.einsum('vab,vb->va',X[:,:3,:3],tt); nn/=np.linalg.norm(nn,axis=1,keepdims=True)+1e-9; tt/=np.linalg.norm(tt,axis=1,keepdims=True)+1e-9
                             fr=C.cmsh.frame; C.cmsh.frame=lambda _q:(nn,tt,sg); M['pos']=pos.astype('f4'); C.glb(M,{a:mat(b) for a,b in mt.items()},OUT+'mesh/'+n+'.glb'); C.cmsh.frame=fr
                         else: note='rigid'; C.glb(M,{a:mat(b) for a,b in mt.items()},OUT+'mesh/'+n+'.glb')
                         p=M['pos']; made[key]=n; st[n]=dict(tris=len(M['idx'])//3,verts=len(p),lo=p.min(0).round(4).tolist(),hi=p.max(0).round(4).tolist()); sl[n]=list(dict.fromkeys(mat(mt[s_[0]]) for s_ in M['subs'])); print(n,note,st[n]['tris'],'size',(p.max(0)-p.min(0)).round(2),'lowest',p[:,1].min().round(2),flush=True)
                     except Exception as e: leave.note(e,m); made[key]=None; bad.append((m,repr(e)[:200])); print('FAILED',m,sk,an,repr(e)[:200])
                 if made[key]: rows.append({'m':made[key],'t':[float(v) for v in t],'s':[float(v) for v in s],'r':r,'fl':x.fl,'n':x.n,'body':1})
    k0=len(sc['inst']); sc['inst']=[i for i in sc['inst'] if i['n']!='generic_dead_body']; k1=len(sc['inst']); sc['inst']+=rows
    json.dump(sc,open(OUT+'scene.json','w')); json.dump(st,open(OUT+'stats.json','w')); json.dump(sl,open(OUT+'slots.json','w')); print('bodies placed',len(rows),'taken out',k0-k1,'poses',sum(bool(v) for v in made.values()),'failed',bad)
