import struct,numpy as np,sys
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import cmsh
def load(p):
    b=open(p,'rb').read(); i=b.find(b'0SOP'); base=i-8; n=struct.unpack_from('<H',b,base)[0]; st={}
    for k in range(n):
        o=i+24*k; tag=b[o:o+4][::-1].decode('latin1'); fmt,kind=struct.unpack_from('<HH',b,o+4); off,size=struct.unpack_from('<QQ',b,o+8); st[tag]=(fmt,kind,off,size)
    nv=st['POS0'][3]//12; q=lambda t: np.frombuffer(b,'<f2',nv*2,base+st[t][2]).reshape(-1,2).astype(float) if t in st else None
    return cmsh.read(p),{t:q(t) for t in('TEX1','TEX2','TEX3')},st
if __name__=='__main__':
    m,T,st=load(sys.argv[1]); P=m['pos']; I=m['idx'].reshape(-1,3) if len(m['idx'])%3==0 else m['idx']; U=T['TEX2']
    A=.5*np.linalg.norm(np.cross(P[I[:,1]]-P[I[:,0]],P[I[:,2]]-P[I[:,0]]),axis=1)
    u=U[I].mean(1); on=(u[:,0]>0)&(u[:,0]<1); print('area %.2f m2, painted %.2f m2 (%.0f %%), strength there mean %.2f'%(A.sum(),A[on].sum(),100*A[on].sum()/A.sum(),(A[on]*u[on,1]).sum()/A[on].sum()))
    for n,s,c,bb in m['subs']:
        k=slice(s//3,(s+c)//3); a=A[k]; o=on[k]; C=P[I[k]].mean(1); v=u[k,1]
        if o.any(): w=a[o]*v[o]; print('  %-46s %.2f of %.2f m2, v %.2f, height %.2f..%.2f middle %.2f, x %.2f z %.2f'%(n[-46:],a[o].sum(),a.sum(),(a[o]*v[o]).sum()/a[o].sum(),*np.percentile(C[o][:,1],[2,98]),(C[o][:,1]*w).sum()/w.sum(),(C[o][:,0]*w).sum()/w.sum(),(C[o][:,2]*w).sum()/w.sum()))
    h=P[I].mean(1)[:,1]; 
    for lo in np.arange(0,2.6,.25):
        k=on&(h>=lo)&(h<lo+.25); print('   height %.2f: painted %.3f m2 v %.2f of %.3f m2'%(lo,A[k].sum(),(A[k]*u[k,1]).sum()/max(1e-9,A[k].sum()),A[(h>=lo)&(h<lo+.25)].sum()))
