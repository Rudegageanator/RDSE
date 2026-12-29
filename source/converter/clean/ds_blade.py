import sys,os,struct,time,io,contextlib
import numpy as np
LOOP=1.0; M=7
WHAT=(('turpentine','fire_main','turpentine_size3',25000),('turpentine','fire_main_ulr','turpentine_size3',25000),('turpentine','detail_fire','turpentine_size3',13333),('black_turpentine','detail_fire','black_turpentine_size3',13333))
fl=lambda x: struct.unpack('<f',struct.pack('<I',x&0xffffffff))[0]
_E={}
def _open(f,n):
    if (f,n) in _E: return _E[f,n]
    import ds_fx as F, types
    if 'fx2_names' not in sys.modules: m=types.ModuleType('fx2_names'); m.rooms=[]; m.props=lambda *a,**k: {}; sys.modules['fx2_names']=m
    with contextlib.redirect_stdout(io.StringIO()): F.machine()
    import fx2_place as FP; from fx2_t1 import mats
    e=[x for x in FP.emitters(f) if x['name'].strip()==n][0]; FP.static(e); T=sys.modules['fx2_stat'].env(e); z=(0.,0.,0.)
    T={**T,0:z,48:z,96:z,144:z}; _E[f,n]=(sys.modules['fx2_sim'],e,T,mats); return _E[f,n]
def part(a):
    f,n,rate,k0,k1=a; S,e,T0,mats=_open(f,n); B=[]; V=[]
    for k in range(k0,k1):
        T=dict(T0,frac=(k*.618034)%1); T['mats']=lambda a,T=T0: mats(T)
        try: P,o=S.track(e,20.+k/rate,T,idx=(k*37)%64,seed=k+1,dt=1/60,maxs=.34)
        except Exception: continue
        q=[(t,p,x) for t,p,x,_ in o if x and x['op']>0]
        if len(q)<2: continue
        life=min(o[-1][0],q[-1][0]+1/60); ts=[0.]+[t for t,_,_ in q if t>0]; r0=q[0]
        rows=[[fl(o[0][1][c])*100 for c in(0,4,8)]+[r0[2]['w']*100,r0[2]['h']*100,r0[2]['op'] if r0[0]==0 else r0[2]['op']*.5]]+[[fl(p[c])*100 for c in(0,4,8)]+[x['w']*100,x['h']*100,x['op']] for t,p,x in q if t>0]
        A=np.array(rows); ts=np.array(ts); s=np.linspace(0,life,M); R=np.stack([np.interp(s,ts,A[:,c]) for c in range(6)],1)
        if len(ts)>1 and life>ts[-1]: R[-1,:3]=A[-1,:3]+(A[-1,:3]-A[-2,:3])*(life-ts[-1])/(ts[-1]-ts[-2]); R[-1,5]=0
        B.append((k/rate,life)); V.append(R)
    return np.array(B,'<f4').reshape(-1,2),np.array(V,'<f4').reshape(-1,M,6)
def job(a): return a[0],part(a[1])
def run(out):
    import ds_fx as F; t0=time.time(); J=[(i,(f,n,r,k,min(k+500,int(r*LOOP)))) for i,(_,n,f,r) in enumerate(WHAT) for k in range(0,int(r*LOOP),500)]
    A=dict(F.pool(job,[(q,j) for q,(_,j) in enumerate(J)],'')); A=[A[q] for q in range(len(J))]
    o=[b'DSBF',struct.pack('<I',len(WHAT))]
    for i,(kit,n,_,r) in enumerate(WHAT):
        B=np.concatenate([a[0] for (k,_),a in zip(J,A) if k==i]); V=np.concatenate([a[1] for (k,_),a in zip(J,A) if k==i]); K=len(B); assert K>500,n
        for w in(kit,n): o.append(bytes([len(w)])+w.encode())
        P=np.stack([V[...,0],V[...,2],V[...,1]],-1)
        o+= [struct.pack('<IIf',K,M,LOOP),B[:,1].astype('<f4').tobytes(),np.clip(np.round(P*100),-32000,32000).astype('<i2').tobytes(),np.clip(np.round(V[...,3:5]*20),0,255).astype('u1').tobytes(),np.clip(np.round(V[...,5]*65535),0,65535).astype('<u2').tobytes()]
        print(kit,n,K,'flames a second, life %.3f to %.3f s, along %.1f to %.1f cm'%(B[:,1].min(),B[:,1].max(),P[:,0,2].min(),P[:,0,2].max()))
    b=b''.join(o); open(out,'wb').write(b); print('%.1f MB, %.0f s'%(len(b)/1e6,time.time()-t0)); assert len(b)>100000
if __name__=='__main__':
    H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); sys.path[:0]=[H]; import ds_fx as F
    if 'ds_vfs' not in sys.modules: sys.path[:0]=[H+'/../out',H+'/../tools']; os.chdir(H+'/../out')
    a=sys.argv[1] if len(sys.argv)>1 else F.D+'bladefire.bin'; sys.argv=['x']; os.makedirs(os.path.dirname(a),exist_ok=True); import ds_blade; ds_blade.run(a)
