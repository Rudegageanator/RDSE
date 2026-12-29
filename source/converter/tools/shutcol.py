import sys,json,re,os,collections
os.environ['NOSHUT']='1'; sys.argv=['x']; src=open('E:/DemonsSouls/source/nexus_ue/tools/blockers.py',encoding='utf8').read(); src=src[:src.index('rows=[]')]; exec(src); LIVE=os.environ.get('LIVE')=='1'
sys.path[:0]=[R+'tools']; from lv_collision import glb as write_glb
CUTS=[('Stonefang','Stonefang21','Stonefang22','m06_01_sec01_rails_collision'),('Valley','Valley52','Valley51','m05_00_sec13_leechmonger_collision'),('Storms','Storms43','Storms42','m03_02_sec04_clifflower_collision')]
def place(g,i): t=np.array(i['t'],float); return ((g*np.array(i['s'],float))@t[:9].reshape(3,3)+t[9:12])[:,:,[0,2,1]]
def at(i): return [round(i['t'][9]*100,2),round(i['t'][11]*100,2),round(i['t'][10]*100,2)]
def pts(tr,st):
    P=[]; I=[]
    for n,(a,b,c) in enumerate(tr):
        k=max(1,int(np.ceil(max(np.linalg.norm(b-a),np.linalg.norm(c-a),np.linalg.norm(c-b))/st))); u,v=np.meshgrid(np.arange(k+1),np.arange(k+1)); m=(u+v)<=k; u=u[m]/k; v=v[m]/k; P.append(a+u[:,None]*(b-a)+v[:,None]*(c-a)); I.append(np.full(len(u),n))
    return (np.concatenate(P),np.concatenate(I)) if P else (np.zeros((0,3)),np.zeros(0,int))
class Space:
    def __init__(s,part,w):
        b=open(R+'NexusUE/Content/Ds/Data/nav_%s.bin'%w,'rb').read(); nv,nt=struct.unpack_from('<ii',b); V=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3).astype(float)/100; T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6)[:,:3]; a,e=END[part]; s.tri=V[T[a:e]]; s.col=collections.defaultdict(list)
        p,_=pts(s.tri,.25)
        for x,y,z in p: s.col[(int(x//.25),int(y//.25))].append(z)
        s.col={k:np.array(sorted(set(np.round(v,1)))) for k,v in s.col.items()}
    def near(s,P,r,lo,hi):
        n=int(np.ceil(r/.25)); D=[(i,j) for i in range(-n,n+1) for j in range(-n,n+1) if (i*i+j*j)*.0625<=r*r+.01]; out=np.zeros(len(P),bool); memo={}
        for k,(x,y,z) in enumerate(P):
            c=(int(x//.25),int(y//.25)); h=memo.get(c)
            if h is None: L=[s.col[(c[0]+i,c[1]+j)] for i,j in D if (c[0]+i,c[1]+j) in s.col]; h=memo[c]=np.concatenate(L) if L else np.zeros(0)
            if len(h): d=z-h; out[k]=((d>=lo)&(d<=hi)).any()
        return out
    def floor(s,P,r,lo,hi):
        n=int(np.ceil(r/.25)); L=[]
        for x,y,z in P:
            c=(int(x//.25),int(y//.25))
            for i in range(-n,n+1):
                for j in range(-n,n+1):
                    h=s.col.get((c[0]+i,c[1]+j))
                    if h is not None and (i*i+j*j)*.0625<=r*r+.01: L.append(h[(z-h>=lo)&(z-h<=hi)])
        L=np.concatenate(L) if L else np.zeros(0); return float(np.median(L)) if len(L) else None
class Real(Space):
    def __init__(s,part,w,box):
        Space.__init__(s,part,w); L=[]
        for i in json.load(open(R+F[part]+'/collision.json',encoding='utf8'))['inst']:
            if not placed(i,part) or re.match(r'h\d{4}',i['n']): continue
            g=shape(part,i['m'])
            if g is None: continue
            q=place(g,i); k=(q.max(1)[:,:2]>=box[0][:2]-2).all(1)&(q.min(1)[:,:2]<=box[1][:2]+2).all(1)
            if k.any(): L.append(q[k])
        if not L: s.col={}; return
        q=np.concatenate(L); n=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]); q=q[abs(n[:,2])/np.maximum(np.linalg.norm(n,axis=1),1e-12)>.6]; lo,hi=q.min(1),q.max(1); new={}
        for (a,b),H in s.col.items():
            x,y=(a+.5)*.25,(b+.5)*.25
            if x<box[0][0]-2 or x>box[1][0]+2 or y<box[0][1]-2 or y>box[1][1]+2: continue
            k=np.where((lo[:,0]<=x)&(hi[:,0]>=x)&(lo[:,1]<=y)&(hi[:,1]>=y))[0]
            if not len(k): continue
            A,B,C_=q[k,0],q[k,1],q[k,2]; d=(B[:,1]-C_[:,1])*(A[:,0]-C_[:,0])+(C_[:,0]-B[:,0])*(A[:,1]-C_[:,1]); ok=abs(d)>1e-9; dd=np.where(ok,d,1); u=((B[:,1]-C_[:,1])*(x-C_[:,0])+(C_[:,0]-B[:,0])*(y-C_[:,1]))/dd; v=((C_[:,1]-A[:,1])*(x-C_[:,0])+(A[:,0]-C_[:,0])*(y-C_[:,1]))/dd; z=(u*A[:,2]+v*B[:,2]+(1-u-v)*C_[:,2])[ok&(u>=-1e-6)&(v>=-1e-6)&(u+v<=1+1e-6)]
            r=[z[abs(z-h)<1].max() for h in H if (abs(z-h)<1).any()]
            if r: new[(a,b)]=np.array(r)
        s.col=new
SP={}
def space(w,p):
    if p not in SP: SP[p]=Space(p,w)
    return SP[p]
shut=[]; seen=set(); rep=collections.defaultdict(lambda:[0,0])
for w in W:
    hitlist={(h['m'],tuple(h['at'])) for Q,o in json.load(open(R+'out/block2_%s.json'%w)).items() for P,L in o.items() for h in L}
    for p in W[w]:
        for i in json.load(open(R+F[p]+'/collision.json',encoding='utf8'))['inst']:
            if not placed(i,p) or re.match(r'h\d{4}',i['n']): continue
            far=bool(re.search('vista|everywhere',i['r'])); hit=(i['m'],tuple(at(i))) in hitlist
            if not far and not hit: continue
            g=shape(p,i['m'])
            if g is None: continue
            q=place(g,i); S=space(w,p); lo,hi=q.min((0,1)),q.max((0,1)); mn,mx=S.tri.min(1),S.tri.max(1); r=rep[(p,i['r'],'far' if far else 'in the way')]; r[0]+=1
            if ((mn[:,0]<hi[0]+1.5)&(mx[:,0]>lo[0]-1.5)&(mn[:,1]<hi[1]+1.5)&(mx[:,1]>lo[1]-1.5)&(mn[:,2]<hi[2]+1.5)&(mx[:,2]>lo[2]-3)).any():
                P_,_=pts(q,.5)
                if S.near(P_,1.25,-1.0,3.0).any(): continue
            r[1]+=1; k=(p,i['m'],tuple(at(i)))
            if k not in seen: seen.add(k); shut.append('%s/%s %.2f %.2f %.2f'%(p,i['m'].lower(),*at(i)))
for k,(a,b) in sorted(rep.items()): print('  %-11s %-40s %-10s %4d shapes, %4d switched off'%(*k,a,b))
print('switched off',len(shut))
def wide(p,m,i): q=place(glb(R+F[p]+'/col/'+m+'.glb'),i); return q.min((0,1)),q.max((0,1))
cuts={}
for w,Q,p,m in CUTS:
    L=[i for i in json.load(open(R+F[p]+'/collision.json',encoding='utf8'))['inst'] if i['m']==m and placed(i,p)]; assert L; keys={k for k in (CUT.get(p+'/'+m) or {'wca'})}; full={}; print(p,m,'placed',len(L),'pieces',keys)
    for key in sorted(keys):
        if key=='n': continue
        f=R+F[p]+('/colsplit/'+m+'__'+key+'.glb' if CUT.get(p+'/'+m) else '/col/'+m+'.glb'); g=glb(f); out=np.zeros(len(g),bool); both=0; extra=[]
        for i in L:
            q=place(g,i); P_,n=pts(q,.3); SR=SP.get((Q,m,i['n'])) or Real(Q,w,wide(p,m,i)); SP[(Q,m,i['n'])]=SR; nz=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]); fl=(abs(nz[:,2])/np.maximum(np.linalg.norm(nz,axis=1),1e-12)>.6)[n]; a=np.zeros(len(P_),bool); a[~fl]=SR.near(P_[~fl],1.0,.25,3.6); a[fl]=SR.near(P_[fl],.3,.25,3.6);
            own=space(w,p).near(P_,1.0,-1.2,3.0); A=np.zeros(len(g),bool); O=np.zeros(len(g),bool); A[n[a]]=True; O[n[own]]=True; out|=A&~O; both+=(A&O).sum()
            t=np.array(i['t'],float); M=t[:9].reshape(3,3); clipped=0
            for k in np.where(A&O)[0]:
                fq=SR.floor(P_[(n==k)&a],1.0,.25,3.6); fp=space(w,p).floor(P_[(n==k)&own],1.0,-1.2,3.0)
                if fq is None or fp is None or abs(fq-fp)<2.5: continue
                R_=clip(q[k],np.array([0,0,-1. if fq>fp else 1.]),(fq-.35) if fq>fp else -(fq+3.6)); out[k]=True; clipped+=1
                if len(R_)>=3:
                    V_=((R_[:,[0,2,1]]-t[9:12])@np.linalg.inv(M))/np.array(i['s'],float); extra+=[np.stack([V_[0],V_[j],V_[j+1]]) for j in range(1,len(V_)-1)]
            if (A&O).any(): c=q[A&O]; print('      both parts walk there: %d, clipped between the floors %d; e.g.'%((A&O).sum(),clipped),(c.mean(1)[:3]*100).round().astype(int).tolist())
        print('   piece %-4s %6d triangles, %5d taken out, %d stay because both walk there'%(key,len(g),out.sum(),both)); full[key]=[len(g),int(out.sum())-len(extra)]
        if out.any() and LIVE:
            k=np.concatenate([g[~out]]+([np.array(extra)] if extra else [])); flat=k.reshape(-1,3); u,inv=np.unique(flat.astype('<f4'),axis=0,return_inverse=True); write_glb(u,inv.reshape(-1).astype(np.uint32),R+F[p]+'/colsplit/'+m+'__'+key+'x.glb',m+'__'+key+'x')
    cuts[p+'/'+m]=dict(export=F[p],pieces=full)
if LIVE: open(R+'NexusUE/Content/Ds/Data/shut.txt','w',encoding='utf8',newline='\n').write('\n'.join(shut)+'\n'); json.dump(cuts,open(R+'out/shutcut.json','w'),indent=1); print('written')
