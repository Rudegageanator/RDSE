import sys,os,json; A=sys.argv[1:]; sys.argv=['x']; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out/next/fps'); import bodylod as B,numpy as np,glob
def cost(f):
    j,b=B.gl(f); V=T=0
    for m in j['meshes']:
        if m['name']=='anim_marker': continue
        for p in m['primitives']:
            a=p['attributes']; ix=B.acc(j,b,p['indices'])[:,0]; z=np.concatenate([B.acc(j,b,a[k]).astype('<f4') for k in('POSITION','TEXCOORD_0','NORMAL')],1)[np.unique(ix)]
            z=np.round(z,5)+0.0; V+=len(np.unique(z.astype('<f4').view('V%d'%(4*z.shape[1])))); T+=len(ix)//3
    return V,T
if __name__=='__main__':
    P=B.OUT+'lods.json'; J=json.load(open(P)); D={c:d for d in B.creatures() for c in[d.split('/')[-2]]}
    for c,v in J.items():
        n=len(v['files'][0]['lods']); S=np.zeros((n+1,2)); cf=B.OUT+c+'/cost.json'
        if os.path.exists(cf): S=np.array(json.load(open(cf)))
        else:
            for f in v['files']:
                S[0]+=cost(v['dir']+os.path.basename(f['asset'])+'.glb')
                for i,l in enumerate(f['lods'],1): S[i]+=cost(l['file'])
            json.dump(S.tolist(),open(cf,'w'))
        k=[0]; tot=S.sum(1)
        for i in range(1,n+1):
            if tot[i]<=.8*tot[k[-1]]: k.append(i)
        print(c,' '.join('%d+%d%s'%(a,b,'' if i in k else ' (OUT)') for i,(a,b) in enumerate(S)),flush=True)
        if 'write' in A and len(k)<n+1:
            for f in v['files']: f['lods']=[f['lods'][i-1] for i in k[1:]]
    if 'write' in A: J={c:v for c,v in J.items() if v['files'][0]['lods']}; json.dump(J,open(P,'w'),indent=1); print('written',len(J))
