import sys,os,struct,random
B='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,B+'out'); os.chdir(B+'out')
import fx2_sim as F
FORMS=['player_death_body_form','player_death_soul_form','player_death_red_phantom_form','player_death_blue_phantom_form','player_death_ghost_form']; M=24; PX=[0,0,0]; CUR=[None]
def mb(m):
    for o,v in ((0,40),(8,2),(16,43),(24,2),(32,3),(40,4)): m.p(1,o,v)
    def d(seg,o,t,stride,n): m.u(seg,o,0); m.u(seg,o+4,(t<<8)|(stride<<16)); m.u(seg,o+8,n); m.u(seg,o+12,3<<28)
    for o in range(32,320,16): d(40,o,41,12,3)
    d(40,0,45,4,3); d(40,16,42,12,3)
    for i,p in enumerate(((0,0,.001),(.001,0,-.001),(-.001,0,-.001))):
        m.u(45,4*i,i)
        for j in range(3): m.f(42,12*i+4*j,p[j]+PX[j]); m.f(41,12*i+4*j,.5)
    for o in range(0,128,16): d(43,o,44,0,256)
    for r in range(3):
        for c in range(4): m.f(44,16*r+4*c,1.0 if r==c else 0.0)
    m.u(3,28,0); n=struct.unpack_from('<I',CUR[0]['raw'],0)[0]
    for o in range(n,n+4096,4): m.u(2,o,0)
F.meshbind=mb
WARPS=['player_warp_in_skinned','player_archstone_teleport_skinned','player_archstone_shard_teleport_skinned']; MW=48
DOWN=[[0,1,0],[-1,0,0],[0,0,1]]
def grid():
    R=random.Random(5); G=[]; j=lambda:R.uniform(-.03,.03)
    for a in range(5):
        for b in range(5):
            for h in range(13): G.append((True,(-.32+.16*a+j(),-1.0+.15*h+j(),-.32+.16*b+j())))
    L=[]
    for a in range(10):
        for b in range(10):
            for h in range(3):
                x,z=-.95+.21*a,-.95+.21*b
                if max(abs(x),abs(z))>.38: L.append((False,(x+j(),-.25+.25*h+j(),z+j())))
    return G,G+L
GW,GD=grid()
def front(st): return (0,-6,0) if st else (6,0,0)
def wjob(a):
    f,i,k=a; e=F.emitters(f)[i]; CUR[0]=e; st,q0=GW[k]; PX[:]=q0; C=front(st)
    P,o=F.track(e,10.0+k*1.737,{'u':0.0,'start':int((10.0+k*1.737)*1000),'cam':20.0,**({'R':DOWN} if st else {})},seed=k+1,idx=(k*37)%64,dt=1/60,maxs=7)
    dist=sum((C[n]-PX[n])**2 for n in range(3))**.5; D=max(0,dist-5)**.5; t0=D-1.0; v=[(t,q,p) for t,p,q,_ in o if q and t>=t0]
    if len(v)<10: return f,i,k,None
    t1=v[-1][0]; s=[]
    for j in range(MW):
        t=t0+(t1-t0)*j/(MW-1); q,p=min(v,key=lambda z:abs(z[0]-t))[1:]; pos=[F.fl(p.get(c,0)) for c in(0,4,8)] if 0 in p else q['pos']
        n=[z for z in v if abs(z[0]-t)<=(t1-t0)/(MW-1)/2]; op=max([z[1]['a'] for z in n] or [q['a']])
        s+=[100*(pos[0]-PX[0]),100*(pos[2]-PX[2]),100*(pos[1]-PX[1]),100*q['hx'],100*q['hy'],op,*q['rgb']]
    return f,i,k,(t0-D,t1-t0,s,[100*PX[0],100*PX[2],100*PX[1]])
def job(a):
    f,i,k=a[:3]; lit=len(a)>3; e=F.emitters(f)[i]; CUR[0]=e; st,q0=GD[k]; PX[:]=q0; C=front(st)
    P,o=F.track(e,10.0+k*1.737,{'u':0.0,'start':int((10.0+k*1.737)*1000),'cam':20.0,**({'R':DOWN} if st else {})},seed=1 if lit else k+1,idx=0 if lit else (k*37)%64,dt=1/60,maxs=7)
    v=[(t,q) for t,p,q,_ in o if q and q['a']>0.01]
    if len(v)<3:
        if a[3:]: return f,i,k,None
        return (*job((f,i,k,1))[:4],0) if True else None
    t0,t1=v[0][0],v[-1][0]; dist=sum((C[n]-PX[n])**2 for n in range(3))**.5; c=t0-max(0,dist-5)**.5; s=[]
    for j in range(M):
        t=t0+(t1-t0)*j/(M-1); q=min(v,key=lambda z:abs(z[0]-t))[1]; p0=v[0][1]['pos']; p=q['pos']; s+=[100*(p[0]-p0[0]),100*(p[2]-p0[2]),100*(p[1]-p0[1]),100*q['hx'],100*q['hy'],q['a'],*q['rgb']]
    return f,i,k,(c,t1-t0,s,[100*PX[0],100*PX[2],100*PX[1]])
if __name__=='__main__':
    from multiprocessing import Pool
    T={}; J=[(f,i,k) for f in FORMS for i in range(len(F.emitters(f))) for k in range(len(GD))]
    with Pool(13) as p:
        SH={}
        for z in p.imap_unordered(job,J,4):
            f,i,k,r=z[:4]; SH.setdefault((f,i),[]).append(len(z)<5)
            if r: T.setdefault((f,i),[]).append(r)
    out=[]
    for f in FORMS:
        for i,e in enumerate(F.emitters(f)):
            L=T.get((f,i),[]); cs=sorted(x[0] for x in L); tex=e['tex'][0].rsplit('.',1)[0]; print(f,i,e['name'],tex,'ways',len(L),'c',[round(cs[n],3) for n in(0,len(cs)//2,-1)] if cs else None,'seen',round(min(x[1] for x in L),2) if L else None,round(max(x[1] for x in L),2) if L else None)
            sh=sum(SH[f,i])/len(SH[f,i]); print('  share lit',round(sh,3)); out.append('P %s#%d %s . %d near %.3f'%(f,i,tex,M,sh))
            for c,l,s,a in L: out+=['p %.4g %.4g '%(c,l)+' '.join('%.4g'%x for x in s),'a %.4g %.4g %.4g'%tuple(a)]
    with Pool(13) as p:
        W={}
        for f,i,k,r in p.imap_unordered(wjob,[(f,i,k) for f in WARPS for i in range(len(F.emitters(f))) for k in range(len(GW))],4):
            if r: W.setdefault((f,i),[]).append(r)
    for (f,i),L in sorted(W.items()):
        tex=F.emitters(f)[i]['tex'][0].rsplit('.',1)[0]; mid=[max(range(MW),key=lambda j:x[2][9*j+5])/(MW-1)*x[1]+x[0] for x in L]; off=[max(abs(x[2][9*max(range(MW),key=lambda j:x[2][9*j+5])+c]) for c in(0,1,2)) for x in L]
        print(f,i,tex,'ways',len(L),'seen',round(min(x[1] for x in L),2),round(max(x[1] for x in L),2),'flash after the front',round(min(mid),2),round(max(mid),2),'cm from its place then',round(sorted(off)[len(off)//2],1))
        out.append('P %s#%d %s . %d near 1'%(f,i,tex,MW))
        for c,l,s,a in L: out+=['p %.4g %.4g '%(c,l)+' '.join('%.4g'%x for x in s),'a %.4g %.4g %.4g'%tuple(a)]
    D=B+'NexusUE/Content/Ds/Data/fxpath.txt'; keep=[]; mine=False
    for s in open(D,encoding='utf8'):
        if s.startswith('P '): mine=s.startswith('P player_death_') or s.split()[1].split('#')[0] in WARPS
        if not mine: keep.append(s.rstrip('\n'))
    open(D,'w',encoding='utf8',newline='\n').write('\n'.join(keep+out)+'\n'); print('written',len(out),'lines')
