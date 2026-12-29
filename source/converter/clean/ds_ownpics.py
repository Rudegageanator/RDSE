import os,sys,struct,math,random,time
import numpy as np
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
for _p in(H_,H_+'../tools'):
    if _p not in sys.path: sys.path.append(_p)
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; MANY={'fogloop'}
def steps(step): step('fogloop','ds_ownpics','fog','fx_prog'); step('ccenv','ds_ownpics','env',''); step('ballcol','ds_ownpics','colours','fx_prog fxmodels')
W4=np.array([0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64]); NEAR=np.abs(np.arange(65)[:,None]-W4[None]).argmin(1)
def blocks(I):
    h,w,c=I.shape; return I.reshape(h//4,4,w//4,4,c).swapaxes(1,2).reshape(-1,16,c)
def line(B):
    m=B.mean(1,keepdims=True); X=B-m; C=np.einsum('nki,nkj->nij',X,X); v=C[np.arange(len(C)),np.argmax(np.einsum('nii->ni',C),1)]+1e-12
    for _ in range(4): v=np.einsum('nij,nj->ni',C,v); v/=np.linalg.norm(v,axis=1,keepdims=True)+1e-20
    t=np.einsum('nki,ni->nk',X,v); return m[:,0]+v*t.min(1)[:,None],m[:,0]+v*t.max(1)[:,None]
def pack(head,B,a,b):
    d=b-a; t=np.einsum('nki,ni->nk',B-a[:,None],d)/(np.einsum('ni,ni->n',d,d)[:,None]+1e-20); i=NEAR[np.clip(np.rint(t*64),0,64).astype(int)]; sw=i[:,0]>7; i=np.where(sw[:,None],15-i,i).astype(np.uint64)
    lo=np.zeros(len(B),np.uint64); hi=np.zeros(len(B),np.uint64)
    def put(at,v):
        nonlocal lo,hi
        v=v.astype(np.uint64)
        if at<64: lo|=v<<np.uint64(at)
        if at<64<at+16 and at>48: hi|=v>>np.uint64(64-at)
        if at>=64: hi|=v<<np.uint64(at-64)
    for p,q,x,y in head: put(p,np.where(sw,y,x)); put(q,np.where(sw,x,y))
    put(65,i[:,0])
    for k in range(1,16): put(64+4*k,i[:,k])
    return lo,hi
def out(lo,hi): return np.stack([lo,hi],1).astype('<u8').tobytes()
def bc7(I):
    o=[]
    for y in range(0,I.shape[0],256):
        B=blocks(I[y:y+256].astype('f4')); a,b=line(B); solid=B[...,3].min(1)>=255; e=lambda v: np.where(solid[:,None],np.clip(np.rint((v-1)/2),0,127)*2+1,np.clip(np.rint(v/2),0,127)*2); a,b=e(a),e(b); pa,pb=(a[:,0]%2),(b[:,0]%2)
        lo,hi=pack([(7+14*k,14+14*k,a[:,k]//2,b[:,k]//2) for k in range(4)]+[(63,64,pa,pb)],B,a,b); o.append(out(lo|np.uint64(64),hi))
    return b''.join(o)
def bc6(I):
    h=np.clip(I,0,65504).astype('f2').view('u2').astype('f4'); B=blocks(h); a,b=line(B); q=lambda v: np.clip(np.rint(v/31-.5),0,1023); a,b=q(a),q(b); r=lambda v: (np.where(v==0,0,np.where(v==1023,65535,v*64+32))*31)/64; lo,hi=pack([(5+10*k,35+10*k,a[:,k],b[:,k]) for k in range(3)],B,r(a),r(b)); return out(lo|np.uint64(3),hi)
def keep(f,w,h,dxgi,sizes,sides,data):
    os.makedirs(os.path.dirname(f),exist_ok=True)
    with open(f,'wb') as o: o.write(b'DST1'+struct.pack('<5I',w,h,dxgi,sizes,sides)+data)
def half(p,most=1024):
    b,w,h,m,f=_dds(p); z=8 if f in(71,72,80,81) else 16; o=0; k=0
    while m-k>1 and max(w,h)>>k>most: o+=max(1,(max(1,w>>k)+3)//4)*max(1,(max(1,h>>k)+3)//4)*z; k+=1
    if not k: return p
    n=sum(max(1,(max(1,w>>i)+3)//4)*max(1,(max(1,h>>i)+3)//4)*z for i in range(k,m)); A=R+'export_bol/hair/own/'+p.split('/')[-1][:-5].lower()+'_half.dst'; keep(A,w>>k,h>>k,f,m-k,1,b[o:o+n]); return A
def _dds(p):
    b=open(D+'textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read(); h,w=struct.unpack_from('<2I',b,12); return b[148:],w,h,struct.unpack_from('<I',b,28)[0],struct.unpack_from('<I',b,128)[0]
def _levels(b,w,h,m):
    o=0
    for k in range(m):
        n=max(1,(max(1,w>>k)+3)//4)*max(1,(max(1,h>>k)+3)//4)*8; yield k,b[o:o+n]; o+=n
def _green(b):
    q=np.frombuffer(b,'<u2').reshape(-1,4).astype(np.int64); g=(q[:,:2]>>5&63); g=g<<2|g>>4; four=q[:,0]>q[:,1]; ix=(q[:,2]|q[:,3]<<16)[:,None]>>(2*np.arange(16))&3; hi,lo=g.max(1),g.min(1); turn=g[:,0]<g[:,1]
    at=np.where(four[:,None],np.array([0,7,2,5])[ix],np.array([0,7,4,7])[ix]); at=np.where(turn[:,None],7-at,at); at[hi==lo]=0
    code=np.array([0,2,3,4,5,6,7,1],np.uint64)[at]; v=hi.astype(np.uint64)|lo.astype(np.uint64)<<np.uint64(8)
    for k in range(16): v|=code[:,k]<<np.uint64(16+3*k)
    return v.astype('<u8').tobytes()
def _values(b,ch):
    if ch is None:
        v=np.frombuffer(b,'<u8'); r0=(v&np.uint64(255)).astype(float); r1=(v>>np.uint64(8)&np.uint64(255)).astype(float); c=(v[:,None]>>np.uint64(16)+np.uint64(3)*np.arange(16,dtype=np.uint64)&np.uint64(7)).astype(int); big=r0>r1
        T=np.stack([r0,r1]+[np.where(big,((7-i)*r0+i*r1)/7,((5-i)*r0+i*r1)/5 if i<5 else (0. if i==5 else 255.)) for i in range(1,7)],1); return np.take_along_axis(T,c,1)/255
    q=np.frombuffer(b,'<u2').reshape(-1,4).astype(np.int64); e=(q[:,:2]>>11&31)/31. if ch==0 else (q[:,:2]>>5&63)/63.; ix=(q[:,2]|q[:,3]<<16)[:,None]>>(2*np.arange(16))&3; f=q[:,0]>q[:,1]
    T=np.stack([e[:,0],e[:,1],np.where(f,(2*e[:,0]+e[:,1])/3,e.mean(1)),np.where(f,(e[:,0]+2*e[:,1])/3,0)],1); return np.take_along_axis(T,ix,1)
_SLIME={}
class _V:
    def __init__(s,*c): object.__setattr__(s,'q',list(c))
    def __getattr__(s,n): r=[s.q[('xyzw' if k in 'xyzw' else 'rgba').index(k)] for k in n]; return r[0] if len(r)==1 else _V(*r)
def _linear(p):
    import io
    from PIL import Image
    b=bytearray(open(D+'textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds','rb').read()); f=struct.unpack_from('<I',b,128)[0]; struct.pack_into('<I',b,128,{72:71,75:74,78:77,99:98}.get(f,f)); a=np.asarray(Image.open(io.BytesIO(bytes(b))).convert('RGBA')).astype('f4')/255; k=max(1,max(a.shape[:2])//1024)
    if f in(72,75,78,99): a[...,:3]=np.where(a[...,:3]<=.04045,a[...,:3]/12.92,((a[...,:3]+.055)/1.055)**2.4)
    return a[:a.shape[0]//k*k,:a.shape[1]//k*k].reshape(a.shape[0]//k,k,a.shape[1]//k,k,4).mean((1,3))
def slime(p,n=1024,edge=.08):
    if p in _SLIME: return _SLIME[p]
    import ds_surf as SU,ops
    O=R+'export_bol/hair/own/'+p.split('/')[-1][:-5].lower()+'_wet_'; F={k:O+k.lower()+'.dst' for k in('Col','Nml','Rgh')}; _SLIME[p]=F
    if all(os.path.exists(f) for f in F.values()): return F
    c=SU.read(p); g=SU.program(c['csdr'],c)
    if not g.get('body'): _SLIME[p]=None; print('LEFT OUT the wet skin of',p,g.get('why')); return None
    code=compile(ops.python(g['body']),'wet','exec'); T={}; f=lambda *a:_V(*a); sat=lambda a:np.clip(a,0,1)
    def smp(t,uv):
        if t not in T: T[t]=_linear(c['tex'][t])
        a=T[t]; h,w=a.shape[:2]; x,y=np.broadcast_arrays(np.asarray(uv.x,'f4'),np.asarray(uv.y,'f4')); x=np.mod(x,1)*w-.5; y=np.mod(y,1)*h-.5; i,j=np.floor(x).astype(int),np.floor(y).astype(int); u,v=(x-i)[...,None],(y-j)[...,None]
        r=(a[j%h,i%w]*(1-u)+a[j%h,(i+1)%w]*u)*(1-v)+(a[(j+1)%h,i%w]*(1-u)+a[(j+1)%h,(i+1)%w]*u)*v; return _V(*[r[...,k] for k in range(4)])
    def part(x,y):
        o=np.ones_like(x); one=_V(o,o,o,o); E=dict(f2=f,f3=f,f4=f,saturate=sat,sqrt=lambda a:np.sqrt(np.maximum(a,0)),rsqrt=lambda a:1/np.sqrt(np.maximum(a,1e-20)),abs=np.abs,exp2=lambda a:2.**np.clip(a,-60,60),log2=lambda a:np.log2(np.maximum(a,1e-30)),frac=lambda a:a-np.floor(a),floor=np.floor,max=np.maximum,min=np.minimum,
            dot=lambda a,b:sum(i*j for i,j in zip(a.q,b.q)),normalize=lambda a:_V(*[i/np.sqrt(np.maximum(sum(j*j for j in a.q),1e-20)) for i in a.q]),W=np.where,SMP=smp,GRD=lambda t,s:smp(t,_V(np.clip(s,.002,.998),.5)),M=lambda k:float(c['num'][k//4]),
            UV0=_V(x,y),UV1=_V(x,y),TIMEin=0.,GLOW=0.,NOISE=.5,COL1=one,COL0=one,InstV=_V(1.,1.,1.,1.),TW=_V(1.,0.,0.),BW=_V(0.,1.,0.),NW=_V(0.,0.,1.),WP=_V(0.,0.,0.),CAM=_V(0.,0.,1.))
        with np.errstate(all='ignore'): exec(code,E)
        z=E['nn'].q; return np.stack([np.broadcast_to(np.asarray(q,'f4'),x.shape) for q in(*E['BaseColor'].q,E['Roughness'],z[2],z[1],z[0])],-1)
    A=np.empty((n,n,7),'f4'); u=((np.arange(n)+.5)/n).astype('f4'); m=int(n*edge); k=(np.arange(m)/m).astype('f4')[None,:,None]
    for y in range(0,n,128): X,Y=np.meshgrid(u,u[y:y+128]); A[y:y+128]=part(X,Y); A[y:y+128,:m]=A[y:y+128,:m]*k+part(X[:,:m]+1,Y[:,:m])*(1-k)
    def small(I):
        L=[I]
        while L[-1].shape[0]>4: q=L[-1]; L.append((q[::2,::2]+q[1::2,::2]+q[::2,1::2]+q[1::2,1::2])/4)
        return L
    S=lambda I:np.where(I<=.0031308,I*12.92,1.055*np.maximum(I,1e-9)**(1/2.4)-.055); full=lambda I:np.concatenate([np.clip(I,0,1)*255,np.full(I.shape[:2]+(1,),255.)],-1); unit=lambda I:I/np.sqrt(np.maximum((I*I).sum(-1,keepdims=True),1e-12))*.5+.5
    for w,kind,L in(('Col',99,[S(i) for i in small(A[...,:3])]),('Nml',98,[unit(i) for i in small(A[...,4:7])]),('Rgh',98,[np.concatenate([i,np.ones_like(i),np.zeros_like(i)],-1) for i in small(A[...,3:4])])):
        t=F[w]+'.%d'%os.getpid(); keep(t,n,n,kind,len(L),1,b''.join(bc7(full(i)) for i in L)); os.replace(t,F[w])
    print('wet skin',p.split('/')[-1],'colour',A[...,:3].mean((0,1)).round(4).tolist(),'roughness %.3f'%A[...,3].mean(),'slope %.3f'%A[...,4:6].std()); return F
_HAIR={}
def hair(rgb,alpha):
    k=(rgb,alpha)
    if k in _HAIR: return _HAIR[k]
    nm=lambda p: p.split('/')[-1][:-5].lower(); O=R+'export_bol/hair/own/'; a,w,h,m,f=_dds(alpha); L=list(_levels(a,w,h,m)); _HAIR[k]=None
    if f!=80: print('LEFT OUT the soft edge of',alpha,'format',f); return None
    out=[]
    for _,b in L: q=np.frombuffer(b,'u1').reshape(-1,8).copy(); q[:,:2]=np.rint(q[:,:2]*.83); out.append(q.tobytes())
    A=O+nm(alpha)+'_own.dst'; keep(A,w,h,80,m,1,b''.join(out)); c,W_,H__,n,g=_dds(rgb)
    if g not in(71,72): print('LEFT OUT the strands of',rgb,'format',g); return None
    G=list(_levels(c,W_,H__,n)); V=O+nm(rgb)+'_own.dst'; keep(V,W_,H__,80,n,1,b''.join(_green(b) for _,b in G)); j=min(3,n-1); i=next((x for x,_ in L if max(1,w>>x)==max(1,W_>>j) and max(1,h>>x)==max(1,H__>>j)),None)
    t=_values(L[i][1],None) if i is not None else 1.; r=(_values(G[j][1],0)*t).sum(); g_=(_values(G[j][1],1)*t).sum(); _HAIR[k]=(V,A,float(2.4*r/max(g_,1e-6))); print('hair',nm(rgb),nm(alpha),'factor %.2f'%_HAIR[k][2]); return _HAIR[k]
def sheen(c):
    l=.3*c[0]+.59*c[1]+.11*c[2]; return [max(0.,1.19*x-.22*l+.0083) for x in c[:3]]+[1.]
def light(b,n):
    global _LT
    if '_LT' not in globals(): import ds_fx; s=ds_fx.text_of('sky_hdr'); _LT={}; exec(compile(s[:s.index('def run(')],'sky_hdr','exec'),_LT)
    k=max(1,n//4); return _LT['blocks'](b).reshape(k,k,4,4,3).transpose(0,2,1,3,4).reshape(k*4,k*4,3).astype('f4')
def sides(n):
    u,v=np.meshgrid((np.arange(n)+.5)/n*2-1,(np.arange(n)+.5)/n*2-1); o=np.ones_like(u); return [np.stack(q,-1) for q in((o,-v,-u),(-o,-v,u),(u,o,v),(u,-o,-v),(u,-v,o),(-u,-v,-o))]
def env():
    import bc6h
    for n in('default','shrine','stonefang'):
        b=open(D+'textures_dds/textures/ibl/charactercreator/_ps5/%s_ibl.dds'%n,'rb').read(); h,w=struct.unpack_from('<2I',b,12); M,=struct.unpack_from('<I',b,28); assert struct.unpack_from('<I',b,128)[0]==95 and h==w
        size=[max(1,(w>>m)+3>>2)**2*16 for m in range(M)]; F=[[light(b[148+f*sum(size)+sum(size[:m]):148+f*sum(size)+sum(size[:m+1])],w>>m) for m in range(M)] for f in range(6)]; new=[]
        for m in range(M):
            G=[F[f][m] for f in range(6)]; new.append([bc6(bc6h.look(G,np.stack([-q[...,0],q[...,2],q[...,1]],-1))) for q in sides(w>>m)])
        keep(R+'export_bol/ibl/cc_env_%s.dst'%n,w,h,95,M,6,b''.join(new[m][f] for f in range(6) for m in range(M))); print(n,w,'x',h,'sizes',M)
PER=6.; FPS=20; NF=120; N=18000; W,H=480,270; ACROSS,DOWN=8,15
def puffs(ks):
    import ds_fx as X
    X.machine(); import fx2_stat as S
    e=S.emitters('loading_fog')[0]; T=S.env(e); T['par'][0]=S.u(3.); o=[]
    for k in ks:
        b=PER*(k+random.Random(k).random())/N
        try: _,tr=S.track(e,20+b,dict(T),idx=k%4096,seed=1+k,dt=1/30,maxs=5.96,every=2)
        except Exception: continue
        r=[]
        for t,p,q,_ in tr:
            if not q: continue
            q=dict(q)
            try: fi=S.fidx(q)
            except Exception: continue
            if q.get('op') is None or q.get('rgb') is None: continue
            r.append([t,*q['p'],*q['ax'][:2],*q['ay'][:2],float(q['op']),*q['rgb'][:3],float(fi)])
        if len(r)>1: o.append((k,b,np.array(r,'f4')))
    return o
def draw(n):
    if not hasattr(draw,'P'):
        z=np.load(R+'export_fx2/_fog.npz'); draw.b=z['b']; i=np.cumsum(z['n'])[:-1]; draw.P=np.split(z['r'],i); draw.T=np.load(R+'export_fx2/_fogpic.npy')
    T=draw.T; C=T.shape[0]//8; f=H/2/math.tan(math.radians(30)); I=np.full((H,W,3),.037,'f4'); t0=n/FPS
    for b,P in zip(draw.b,draw.P):
        a=(t0-b)%PER
        if a<P[0,0] or a>P[-1,0]: continue
        i=min(np.searchsorted(P[:,0],a,'right')-1,len(P)-2); w=(a-P[i,0])/max(1e-6,P[i+1,0]-P[i,0]); A,B=P[i],P[i+1]; q=A*(1-w)+B*w
        if abs(B[12]-A[12])>32: q[12]=A[12]
        x,y,z=q[1:4]
        if z>-.1 or q[8]<.001: continue
        s=f/-z; cx,cy=W/2+x*s,H/2-y*s; ax=q[4]*s,-q[5]*s; ay=q[6]*s,-q[7]*s; rx,ry=(abs(ax[0])+abs(ay[0]))/2,(abs(ax[1])+abs(ay[1]))/2
        x0,x1,y0,y1=int(max(0,cx-rx)),int(min(W,cx+rx+1)),int(max(0,cy-ry)),int(min(H,cy+ry+1))
        if x0>=x1 or y0>=y1: continue
        det=ax[0]*ay[1]-ax[1]*ay[0]
        if abs(det)<1e-6: continue
        dx=(np.arange(x0,x1,dtype='f4')+.5-cx)[None]; dy=(np.arange(y0,y1,dtype='f4')+.5-cy)[:,None]; u=(dx*ay[1]-dy*ay[0])/det+.5; v=.5-(ax[0]*dy-ax[1]*dx)/det; ok=(u>=0)&(u<1)&(v>=0)&(v<1); fr=int(q[12])%64; w=q[12]%1; U=(np.clip(u,0,.999)*C).astype(int); V=(np.clip(v,0,.999)*C).astype(int)
        g=lambda k: T[(k//8)*C+V,(k%8)*C+U]; t=g(fr)*(1-w)+g((fr+1)%64)*w; al=(t[...,3]*q[8]*ok)[...,None]; I[y0:y1,x0:x1]+=al*(t[...,:3]*q[9:12]-I[y0:y1,x0:x1])
    return n,I.astype('f2')
def fog():
    import ds_fx as X, io
    from PIL import Image
    t0=time.time(); X.machine(); import fx2_stat as S
    pic=S.emitters('loading_fog')[0]['tex'][0].rsplit('.',1)[0]; f=next(os.path.join(d,x).replace('\\','/') for d,_,L in os.walk(D+'textures_dds/particles') for x in L if x==pic+'.dds'); b=bytearray(open(f,'rb').read()); srgb=struct.unpack_from('<I',b,128)[0] in(72,75,78,91,99,29); b[128:132]=struct.pack('<I',{72:71,75:74,78:77,99:98,29:28,91:87}.get(struct.unpack_from('<I',b,128)[0],struct.unpack_from('<I',b,128)[0]))
    T=np.asarray(Image.open(io.BytesIO(bytes(b))).convert('RGBA')).astype('f4')/255; T[...,:3]=np.where(T[...,:3]<=.04045,T[...,:3]/12.92,((T[...,:3]+.055)/1.055)**2.4) if srgb else T[...,:3]; np.save(R+'export_fx2/_fogpic.npy',T)
    L=sorted((q for o in X.pool(puffs,[range(k,min(N,k+250)) for k in range(0,N,250)]) for q in o),key=lambda q:q[0]); np.savez(R+'export_fx2/_fog.npz',b=np.array([q[1] for q in L]),n=np.array([len(q[2]) for q in L]),r=np.concatenate([q[2] for q in L])); print('puffs',len(L),'%.0f s'%(time.time()-t0),flush=True)
    A=np.full((DOWN*H*2,ACROSS*W*2,4),255,'u1')
    for n,I in X.pool(draw,list(range(NF))):
        I=np.stack([np.asarray(Image.fromarray(I[...,c].astype('f4'),'F').resize((W*2,H*2),Image.BICUBIC)) for c in range(3)],-1).clip(0,1); I=np.where(I<=.0031308,I*12.92,1.055*np.maximum(I,1e-9)**(1/2.4)-.055); A[n//ACROSS*H*2:(n//ACROSS+1)*H*2,n%ACROSS*W*2:(n%ACROSS+1)*W*2,:3]=I*255+.5
    print('drawn %.0f s'%(time.time()-t0),flush=True); keep(R+'export_fx2/loading_fog_loop.dst',A.shape[1],A.shape[0],99,1,1,bc7(A)); [os.remove(R+'export_fx2/'+x) for x in('_fog.npz','_fogpic.npy')]; print('fog of the loading page: %d x %d, %.0f s'%(A.shape[1],A.shape[0],time.time()-t0))
def colours():
    import ds_fx as X
    X.machine(); import fx2_place as FP, fx2_sim as S
    for ball,mat in((b'vfx_sphere_','vfx_shiny_instance_color'),(b'vfx_emissive_sphere_','vfx_emissive_instance_color')):
        C=[]; used=[]
        for f in X.all_effects():
            if ball not in open(X.PART+f+'.cprt','rb').read(): continue
            for e in FP.emitters(f.split('/')[-1]):
                if not any(('/'+ball.decode()) in q and q.endswith('.cmdl') for q in e['paths']): continue
                n=len(C); FP.env(e); T=dict(u=.5,start=5000,par=FP.par(e),scale=(1,1,1),burst_index=-1)
                for k in range(1,40):
                    T['start']=5000
                    try: _,g=S.spawn(e,20.+k*.13,T,seed=k,idx=k*7%64)
                    except Exception: continue
                    v=g.get('?2600',{}).get(96)
                    if v is not None: C.append([(v>>q&255)/255 for q in(0,8,16)])
                if len(C)>n: used.append(f.split('/')[-1]+'|'+e['name'])
        if C: import conv_things as TH; m=np.mean(C,0); TH.flat(mat+'_col',m,True); print(mat,len(C),'particles of',len(used),'layers',used[:4],'mean',(m*255).round(1))
        else: print(mat,'no particle with a colour')
if __name__=='__main__': {'fog':fog,'env':env,'colours':colours}[sys.argv[1]]()
