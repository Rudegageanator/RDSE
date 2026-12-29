import sys,json,os,re,struct,collections,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; LIVE=os.environ.get('LIVE')=='1'; W={'Boletaria':['Boletaria','Boletaria12','Boletaria13','Boletaria14'],'Stonefang':['Stonefang21','Stonefang22','Stonefang23'],'Latria':['Latria31','Latria32','Latria33'],'Storms':['Storms41','Storms42','Storms43'],'Valley':['Valley51','Valley52','Valley53']}
F={'Tutorial':'export_tut','Nexus':'export','Boletaria':'export_bol','Boletaria12':'export_b12',**{v:'export_'+k for k,v in json.load(open(R+'tools/lv_names.json')).items()}}
END={}
for l in open(R+'NexusUE/Content/Ds/Data/parts.txt'):
    x=l.split()
    if x and x[0]=='N': END[x[2]]=(int(x[3]),int(x[4]))
CUT=collections.defaultdict(dict); SHUT=collections.defaultdict(list)
if os.path.exists(R+'NexusUE/Content/Ds/Data/shut.txt'):
    for l in open(R+'NexusUE/Content/Ds/Data/shut.txt'):
        x=l.split()
        if len(x)==4: SHUT[x[0]].append(np.array([float(v) for v in x[1:]]))
for l in open(R+'NexusUE/Content/Ds/Data/colsplit.txt'):
    x=l.split()
    if len(x)>1: CUT[x[0]]={y.split('=')[0]:(y.split('=')[1].split('/')[5] if '/COLS/' in y else None) for y in x[1:]}
def glb(p):
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); B=28+n; ac=j['accessors']; bv=j['bufferViews']; L=[]
    def g(a,dt,c): v=bv[ac[a]['bufferView']]; return np.frombuffer(b,dt,ac[a]['count']*c,B+v.get('byteOffset',0)+ac[a].get('byteOffset',0)).reshape(-1,c)
    for me in j['meshes']:
        for q in me['primitives']: t={5125:'<u4',5123:'<u2'}[ac[q['indices']]['componentType']]; P=g(q['attributes']['POSITION'],'<f4',3).astype(float); L.append(P[g(q['indices'],t,1).reshape(-1,3).astype(int)])
    return np.concatenate(L) if L else None
C={}
def shape(part,m):
    k=(F[part],m)
    if k in C: return C[k]
    p=R+F[part]+'/col/'+m+'.glb'; keys=CUT.get(part+'/'+m.lower()); r=None
    if keys:
        L=[glb(R+F[part]+'/colsplit/'+f+'.glb' if f else p) for q,f in keys.items() if 'w' in q and (not f or os.path.exists(R+F[part]+'/colsplit/'+f+'.glb'))]; L=[x for x in L if x is not None]; r=np.concatenate(L) if L else None
    elif os.path.exists(p): r=glb(p)
    C[k]=r; return r
def placed(i,mp):
    if re.search('enemywall|fogdoor|mapaction|trigger',i['n']+i['m'],re.I): return False
    if re.match(r'^l\d{4}B',i['n']) or (i['fl']&1 and not i['fl']&4): return False
    if i['n']=='Unbroken' or re.match(r'o\d',i['n']) or re.match(r'o\d',i['m']): return False
    if os.environ.get('NOSHUT')!='1' and any(abs(a-np.array([i['t'][9],i['t'][11],i['t'][10]])*100).max()<2 for a in SHUT.get(mp+'/'+i['m'].lower(),[])): return False
    return True
def clip(P,n,d):
    s=P@n+d; out=[]
    for a in range(len(P)):
        b=(a+1)%len(P)
        if s[a]>=0: out.append(P[a])
        if (s[a]>=0)!=(s[b]>=0): out.append(P[a]+(P[b]-P[a])*(s[a]/(s[a]-s[b])))
    return np.array(out)
rows=[]
for w in (sys.argv[1:] or list(W)):
    b=open(R+'NexusUE/Content/Ds/Data/nav_%s.bin'%w,'rb').read(); nv,nt=struct.unpack_from('<ii',b); V=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3).astype(float)/100; T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6)[:,:3]; out={}
    S={}
    for p in W[w]:
        L=[]; own=[]; k=0
        for i in json.load(open(R+F[p]+'/collision.json',encoding='utf8'))['inst']:
            if not placed(i,p): continue
            g=shape(p,i['m'])
            if g is None: continue
            t=np.array(i['t'],float); q=(g*np.array(i['s'],float))@t[:9].reshape(3,3)+t[9:12]; L.append(q[:,:,[0,2,1]]); own+=[i]*len(q)
        S[p]=(np.concatenate(L),own)
    for Q in W[w]:
        a,e=END[Q]; N=V[T[a:e]]; nlo=N.min(1); nhi=N.max(1); lo=nlo.min(0)-1; hi=nhi.max(0)+3
        for p in W[w]:
            if p==Q: continue
            G,own=S[p]; glo=G.min(1); ghi=G.max(1); k=np.where((glo<hi).all(1)&(ghi>lo).all(1))[0]
            if not len(k): continue
            glo=glo[k].astype('f4'); ghi=ghi[k].astype('f4'); hit={}
            for n in range(len(N)):
                x=np.where((glo[:,0]<nhi[n,0])&(ghi[:,0]>nlo[n,0])&(glo[:,1]<nhi[n,1])&(ghi[:,1]>nlo[n,1])&(glo[:,2]<nhi[n,2]+1.5)&(ghi[:,2]>nlo[n,2]+.4))[0]
                if not len(x): continue
                A,B,D=N[n]; nn=np.cross(B-A,D-A)
                if abs(nn[2])<1e-6: continue
                if nn[2]<0: B,D=D,B; nn=-nn
                pl=nn/nn[2]; PL=[(pl,-pl@A-.4),(-pl,pl@A+1.5)]
                for s,f in ((A,B),(B,D),(D,A)): ed=f-s; m=np.array([-ed[1],ed[0],0]); m/=max(np.hypot(*m[:2]),1e-9); PL.append((m,-m@s))
                for y in x:
                    P=G[k[y]]
                    for m,d in PL:
                        P=clip(P,m,d)
                        if len(P)<3: break
                    if len(P)<3: continue
                    c=np.cross(P[1:-1]-P[0],P[2:]-P[0]); ar=np.linalg.norm(c.sum(0))/2
                    if ar<.005: continue
                    i=own[k[y]]; h=hit.setdefault((i['n'],i['m'],i['r'],tuple(round(v*100,2) for v in (i['t'][9],i['t'][11],i['t'][10]))),[0,set(),P.mean(0)]); h[0]+=ar; h[1].add(n)
            if hit: out.setdefault(Q,{})[p]=hit
    print('==',w)
    for Q in out:
        for p,hit in out[Q].items():
            r=collections.defaultdict(lambda:[0,0,0]); 
            for (n,m,room,at),(ar,tr,c) in hit.items(): z=r[room]; z[0]+=1; z[1]+=ar; z[2]+=len(tr)
            for room,z in sorted(r.items(),key=lambda z:-z[1][1]): print('   in %-11s stands %-11s %-36s %4d shapes %8.1f m2 over %5d triangles'%(Q,p,room,*z))
    json.dump({Q:{p:[dict(n=k[0],m=k[1],r=k[2],at=k[3],area=round(v[0],2),tris=len(v[1]),where=[round(x*100) for x in v[2]]) for k,v in h.items()] for p,h in o.items()} for Q,o in out.items()},open(R+'out/blockers_%s.json'%w,'w'),indent=0)
