import sys,os,struct
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out']
import numpy as np, _uvmask as UM
C='E:/DemonsSouls/data/models/characters/'
PAINTED=(0.,1.)
LIST=[('c7230_robe',C+'c7230_falsekingallant/_cmn/c7230_falsekingallant.cmsh',*PAINTED,.5,[('body_smoke',(0,1,2,3))])]
N=2500
def table(p):
    b=open(p,'rb').read(); i=b.find(b'0SOP'); base=i-8
    for k in range(struct.unpack_from('<H',b,base)[0]):
        o=i+24*k
        if b[o:o+4]==b'_TAS': off,size=struct.unpack_from('<QQ',b,o+8); return np.frombuffer(b,np.float32,size//4,base+off)
    return None
def pick(p,r,n,count):
    t=table(p); return r.integers(count,size=n) if t is None else np.minimum(np.searchsorted(t,r.random(n),side='right'),count-1)
def points(mesh,lo,hi,v0,n=N,seed=7230):
    m,T,_=UM.load(mesh); P=m['pos']; I=np.asarray(m['idx']).reshape(-1,3); U=T['TEX2']; r=np.random.default_rng(seed); O=[]; tried=0
    while len(O)<n:
        t=I[pick(mesh,r,4096,len(I))]; a,b=r.random((2,4096)); f=a+b>1; a[f],b[f]=1-a[f],1-b[f]; w=np.stack([1-a-b,a,b],1)[:,:,None]
        p=(P[t]*w).sum(1); q=(U[t]*w).sum(1); ok=(q[:,0]>lo)&(q[:,0]<hi)
        for k in range(4096):
            tried+=1
            if ok[k]: O.append((*(100*p[k][[0,2,1]]),q[k,1]/v0))
            if len(O)>=n: break
    return np.array(O),len(O)/tried
def bynumber():
    import pickle,glob
    Z=pickle.load(open(R+'out/_smscan.pkl','rb')); M={}; O=set()
    for (s,n),r in Z.items():
        m=r.get('mesh') if isinstance(r,dict) else None
        if not m or 'vfx_axis' in m: continue
        if m not in M:
            q=m.replace('$/','').replace('****','_cmn'); f=[x for d in('E:/DemonsSouls/data/models/','E:/DemonsSouls/data/') for x in glob.glob(d+q)]; M[m]=None
            if f:
                b=open(f[0],'rb').read(); i=b.find(b'0SOP'); st=[b[i+24*k:i+24*k+4][::-1].decode('latin1') for k in range(struct.unpack_from('<H',b,i-8)[0])] if i>=8 else []; M[m]='BONW' in st and 'SAT_' not in st
        if M[m]: O.add(s)
    return sorted(O),sorted(m for m,x in M.items() if x is None)
if __name__=='__main__':
    who=sys.argv[1]; L=['# places painted on a body for an effect: tools/skinmark.py']
    for name,mesh,lo,hi,v0,sets in LIST:
        O,sh=points(mesh,lo,hi,v0); print(name,'%d places, %.1f %% of the births live, strength mean %.2f (%.2f..%.2f), height'%(len(O),100*sh,O[:,3].mean(),O[:,3].min(),O[:,3].max()),np.round(np.percentile(O[:,2],[0,5,25,50,75,95,100])),'x',np.round(np.percentile(O[:,0],[0,50,100])),'y',np.round(np.percentile(O[:,1],[0,50,100])))
        L.append('M %s %d %.4f'%(name,len(O),sh)); L+=['%.1f %.1f %.1f %.3f'%tuple(o) for o in O]
        for s,ls in sets: L+=['L %s %d %s'%(s,k,name) for k in ls]
    no,lost=bynumber(); print(len(no),'effects by number:',no); print('meshes not found:',len(lost),lost[:4]); have={l.split()[1][2:] for f in os.listdir(R+'NexusUE/Content/Ds/Data') if f.startswith(('fxg','fxmore')) for l in open(R+'NexusUE/Content/Ds/Data/'+f,encoding='utf8',errors='replace') if l.startswith('C g:')}; L+=['N '+x for s in no for x in(s,s+'__full') if x==s or x in have]
    D=R+'out/next/%s/src/Content/Ds/Data/'%who; os.makedirs(D,exist_ok=True); open(D+'skinmark.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
