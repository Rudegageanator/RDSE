import sys,os,re,glob,math,struct,json,hashlib,functools,collections,pickle
import ds_fx as F
R=F.R; D=F.D; X=F.X; O=F.O; WORLD='E:/DemonsSouls/data/other/scripts/worlds/'; MARK='# >>> far banks','# <<< far banks'
PARTS='m02_00','m02_01','m02_02','m02_03'; BANK=re.compile(r'^m02_01_distance_fog_.*$'); WATER=re.compile(r'^(waterfall_.*|water_splash_.*|m02_03_waterfall_.*|m02_river_edge_.*|m02_02_mist|m02_02_castletower_sky_smoke)$'); TABLES='fxlit.txt','fxtwo.txt','fxturn.txt','fxwind.txt'
FALLS={'4x4_waterfalll_rf2_flipped_1024_pfx':-1,'2x2_water_soft_fall_pfx':1}
hx=lambda t: functools.reduce(lambda a,c:((a^c)*0x100000001b3)&0xffffffffffffffff,t.encode('utf8'),0xcbf29ce484222325)
key=lambda c,w:'%016x'%hx('|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))
rd=lambda p:open(p,encoding='utf8').read().split('\n') if os.path.exists(p) else []
def wr(p,L):
    L=list(L)
    while L and not L[-1].strip(): L.pop()
    open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
def turns():
    N={}; n=collections.Counter()
    for f in sorted(os.listdir(D)):
        if not re.match(r'fx[gp][^a]*\.txt$|fxmore\.txt$',f) and not f.startswith('fxp_'): continue
        c=''
        for l in rd(D+f):
            w=l.split()
            if not w: continue
            if w[0]=='C' and len(w)>1: c=w[1]
            elif w[0]=='E' and len(w)>46 and w[1] in FALLS: N[key(c,w)]='T %s 5 1 0 %d 0 0 0 0 0 .'%(key(c,w),FALLS[w[1]]); n[f]+=1
            elif w[0]=='E' and len(w)>46 and w[1]=='test8x8_wispysmoke_light_1024_pfx' and w[16:22]==['-50','-50','0','0','-500','-500']: N[key(c,w)]='T %s 5 1 0 1 0 0 0 0 0 .'%key(c,w); n[f]+=1
    L=[l for l in rd(D+'fxturn.txt') if len(l.split(' '))<2 or l.split(' ')[1] not in N]; wr(D+'fxturn.txt',L+[N[k] for k in sorted(N)]); print('falling water that points along its way',len(N),dict(n)); return len(N)
def placed(parts,want,every):
    import lt_dump as L, fx2_place as FP
    from lt_dump import B,comp
    t=F.text_of('fx2_place_m02_01'); t=t[:t.index('def need():')].replace('from fx2_hlsl_m02_01 import FS as NEWF','NEWF=[]'); g={'__name__':'far'}; exec(compile(t,'far','exec'),g); import scene; o=[]
    for part in parts:
        for p in sorted(glob.glob(WORLD+part+'_00_00/**/_cmn/*.cgpr',recursive=True)):
            r=os.path.basename(p)[:-5]; b=open(p,'rb').read()
            if re.search('_low$|legacy_instances|_collision$',r) or not any(want.match(q.split(b'/')[-1].decode('latin1')) for q in re.findall(rb'\$/([ -~]*?)\.cprt',b)): continue
            Q=[]
            for n,fl_,par_,cs in g['PL'].comps(r):
                at=None
                for h,q in cs:
                    if h=='c1a69458': k=q.find(scene.T); at=list(struct.unpack_from('<12f',q,k+5)) if k>=0 else at
                for h,q in cs:
                    if h=='bc448068':
                        m=re.search(rb'\$/[ -~]*?\.cprt',q)
                        if m: Q.append((n,m[0].decode(),at,{k:g['pval'](v) for k,v in g['props'](q)}))
            for x in B.tree(p):
                for c in x.c:
                    if c.cls!=B.H('ParticleInstance'): continue
                    a,s,q=comp(c); k=(q or {}).get('#4e6ecf39') or {}; fx=k.get('ParticleSystem') if isinstance(k,dict) else None
                    if not fx or not want.match(fx.split('/')[-1][:-5]) or not every and x.fl&1 and not x.fl&4: continue
                    t_,sc=B.xform(x); z=sorted((q for q in Q if q[0]==x.n and q[1]==fx),key=lambda q:math.dist(q[2][9:12],t_[9:12]) if q[2] else 9e9); o.append(dict(room=r,fx=fx.split('/')[-1][:-5],t=[float(v) for v in t_],s=[abs(round(float(q),2)) or .01 for q in sc],v=z[0][3] if z else {}))
    for x in o: x['k']=hashlib.md5(json.dumps([x['fx'],x['s'],x['v']],sort_keys=True).encode()).hexdigest()[:8]
    return o
def machine(FP,x,e):
    P=FP.par(e); tb=FP.table(e)
    for q,v in x['v'].items():
        if q in tb and not isinstance(v,str):
            for j,y in enumerate((v if isinstance(v,list) else [v])[:tb[q][1]//4]): P[tb[q][0]+4*j]=FP.u(float(y))
    FP.env(e); return {'u':.5,'start':5000,'par':P,'scale':tuple(x['s']),'burst_index':-1}
def ways(FP,x,e,T,many=48,few=12):
    B=[]; Z=[]; life=[]
    for i in range(many):
        T['frac']=(i*.618)%1; _,q=FP.track(e,20+i*1.737,T,idx=(i*37)%64,seed=i+1,dt=1/30,maxs=(20 if i<few else .04)); q=[(a[0],a[2]['p']) for a in q if a[2]]
        if not q: continue
        B.append([100*q[0][1][a] for a in(0,2,1)])
        if i<few and len(q)>4: life.append(q[-1][0]); Z.append([[100*(q[int(round((len(q)-1)*k/10))][1][a]-q[0][1][a]) for a in(0,2,1)] for k in range(11)])
    if len(B)<many//2 or len(Z)<few//2: return None
    n=len(Z); M=[[sum(z[k][a] for z in Z)/n for a in range(3)] for k in range(11)]; D=[math.sqrt(sum((z[10][a]-M[10][a])**2 for z in Z)/n) for a in range(3)]
    return [(min(b[a] for b in B),max(b[a] for b in B)) for a in range(3)],M,D,sum(life)/len(life)
def slowing(spread,v,life):
    g=spread/max(1e-6,v)
    if v<1 or g>=life*.98: return .001
    lo,hi=.001,30.
    for _ in range(40):
        d=(lo*hi)**.5; lo,hi=(d,hi) if (1-math.exp(-d*life))/d>g else (lo,d)
    return d
def stubs():
    for f,v in (('placements.json',dict(configs={},placements=[],effects={})),('fx.json',{}),('drawn_share.json',{}),('start_meshes.json',dict(meshes={})),('used_tex.json',[]),('models.json',{}),('follow.json',{}),('axes.json',{})):
        if not os.path.exists(X+f): F.keep(X+f,v)
    for f in('export_tut/others.json','export_bol/others.json','export_b12/others.json'):
        if not os.path.exists(R+f): F.keep(R+f,dict(fx=[],lights=[],decals=[]))
    if not os.path.exists(O+'meshread.json'): F.keep(O+'meshread.json',{})
def falls():
    stubs(); F.machine(); import fx2_place as FP; os.chdir(R+'out'); PL_=placed(PARTS,WATER,True); K={x['k']:x for x in PL_}; new={}; n=collections.Counter(); g3=lambda v:'%.4g'%v
    for f in('fxp.txt','fxp_Boletaria.txt'):
        L=rd(D+f); c=''; used=collections.Counter()
        for i,l in enumerate(L):
            w=l.split(' ')
            if w[0]=='C': c=w[1].strip(); used.clear()
            if w[0]!='E' or c not in K or len(w)<50 or w[36]!='-1' or w[1][:1] in '~@': continue
            x=K[c]; pic=w[1].lstrip('%&'); E=[e for e in FP.emitters(x['fx']) if any(q.endswith('/'+pic+'.ctxr') for q in e['paths']) and not any(q.endswith('.cmsh') for q in e['paths'])]; e=E[used[pic]] if used[pic]<len(E) else None; used[pic]+=1
            if e is None: n['no layer']+=1; continue
            q=ways(FP,x,e,machine(FP,x,e))
            if q is None: n['not measured']+=1; continue
            B,M,S,life=q; x.setdefault('w',[]).append((B,M)); old=key(c,w); wide=max(range(3),key=lambda a:S[a]*(abs(float(w[17+2*a])-float(w[16+2*a]))>1)); v=abs(float(w[17+2*wide])-float(w[16+2*wide]))/3.4641
            for a in range(3): w[10+2*a],w[11+2*a]=g3(B[a][0]),g3(B[a][1])
            if v>1 and S[wide]>20: w[35]=g3(slowing(S[wide],v,life))
            for k in range(int(w[39])):
                t=min(1.,max(0.,float(w[40+10*k])))*10; j=min(9,int(t)); z=[M[j][a]+(M[j+1][a]-M[j][a])*(t-j) for a in range(3)]; w[47+10*k:50+10*k]=[g3(q) for q in z]
            L[i]=' '.join(w); new[old]=key(c,w); n[x['fx']]+=1
        wr(D+f,L)
    for f in TABLES:
        L=rd(D+f); have={l.split(' ')[1] for l in L if len(l.split(' '))>2}; o=[]
        for l in L:
            w=l.split(' '); o.append(l)
            if len(w)>2 and w[1] in new and new[w[1]] not in have: w[1]=new[w[1]]; have.add(w[1]); o.append(' '.join(w))
        if len(o)>len(L): wr(D+f,o)
    print('water measured where it stands',sum(n.values()),dict(n)); return n,[dict(x,w=K[x['k']]['w']) for x in PL_ if 'w' in K[x['k']]]
def solid(parts):
    import zones as Z, inst_pieces as IP, cmsh, numpy as np
    from b12_scene import S,model
    area,_,zz,_=Z.world('Boletaria'); want=set()
    for z in parts: want|={r[:-4] if r.endswith('_low') else r for r in Z.drawn(area,zz,z)}
    o=[]; M={}
    for f in sorted(glob.glob(WORLD+'m02_0[0-3]_00_00/**/_cmn/*.cgpr',recursive=True)):
        if os.path.basename(f)[:-5] not in want: continue
        for m,t,s_,_,_ in IP.pieces(f):
            if not m or re.search('collision|_sky|cloud|water|decal|foliage|bush|grass|tree|vine|banner|flag|rope|chain|skybox|fog|helper|occluder',m): continue
            if m not in M:
                M[m]=None
                try: g,_,al=model(S.res(m,'models'))
                except Exception: g,al=None,[]
                for h in [h for h in al if '_shadow' in h]+([g] if g else [])+list(al):
                    q=S.res(h,'models')
                    for w in dict.fromkeys((q,re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',q))):
                        try: a=cmsh.read(w); p=a['pos'].astype(np.float32); M[m]=(p,a['idx'].reshape(-1,3),p.min(0),p.max(0)); break
                        except Exception: pass
                    if M[m]: break
            if M[m] is None: continue
            _,_,lo,hi=M[m]; s_=np.array(s_,float)*np.ones(3); R_=np.array(t[:9],float).reshape(3,3); c=((lo+hi)/2*s_)@R_+np.array(t[9:12],float); q=float(np.linalg.norm((hi-lo)/2*s_))
            if 2<q<4000: o.append((m,R_,np.array(t[9:12],float),s_,c,q))
    print('pieces that can throw a shadow',len(o),'shapes',len(M),'unread',sum(v is None for v in M.values())); return o,M
def sunlit(L):
    import numpy as np
    U=next(l.split() for l in rd(D+'look_Boletaria.txt') if l.startswith('U ')); d=-np.array([float(U[5]),float(U[7]),float(U[6])]); d/=np.linalg.norm(d); a=np.cross(d,[0,1.,0]); a/=np.linalg.norm(a); b=np.cross(d,a); G=np.array([a,b,d]).T; P=[]; W=[]
    for i,x in enumerate(L):
        t=np.array(x['t'],float); X_,Z_,Y_=t[0:3],t[6:9],t[3:6]; o=t[9:12]
        for B,Mv in x['w']:
            mid=[(q[0]+q[1])/2 for q in B]; e=max(range(3),key=lambda k:B[k][1]-B[k][0]); pts=[mid,[q if k!=e else B[k][0]*.8+B[k][1]*.2 for k,q in enumerate(mid)],[q if k!=e else B[k][1]*.8+B[k][0]*.2 for k,q in enumerate(mid)],[q+Mv[4][k] for k,q in enumerate(mid)],[q+Mv[7][k] for k,q in enumerate(mid)]]
            for q in pts: P.append(o+(q[0]*X_+q[1]*Z_+q[2]*Y_)/100+d*.4); W.append(i)
    P=np.array(P)@G; W=np.array(W); dark=np.zeros(len(P),bool); O_,M=solid(('bridge_2','bridge_3','boletaria_2'))
    for m,R_,t,s_,c,q in O_:
        c=c@G; k=np.nonzero(~dark&(np.hypot(P[:,0]-c[0],P[:,1]-c[1])<q)&(P[:,2]<c[2]+q))[0]
        if not len(k): continue
        p,T,_,_=M[m]; v=((p*s_)@R_+t)@G; A,B_,C_=v[T[:,0]],v[T[:,1]],v[T[:,2]]; e1=B_-A; e2=C_-A; det=e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0]; ok=np.abs(det)>1e-12; A,e1,e2,det=A[ok],e1[ok],e2[ok],det[ok]
        for i in k:
            x,y=P[i,0]-A[:,0],P[i,1]-A[:,1]; u=(x*e2[:,1]-y*e2[:,0])/det; w=(y*e1[:,0]-x*e1[:,1])/det; h=(u>=0)&(w>=0)&(u+w<=1)&(A[:,2]+u*e1[:,2]+w*e2[:,2]>P[i,2])
            if h.any(): dark[i]=True
    o=[]
    for i,x in enumerate(L):
        g=1-dark[W==i].mean(); t=x['t']; o.append('S Boletaria %.1f %.1f %.1f %.2f'%(t[9]*100,t[11]*100,t[10]*100,g))
    wr(D+'fxsun.txt',sorted(set(o))); print('places that know their sun',len(set(o)),'in full shade',sum(l.endswith(' 0.00') for l in set(o)),'in full sun',sum(l.endswith(' 1.00') for l in set(o)))
def second(d):
    q=(d.get('extra_textures') or [None])[0]
    if not q or 'distortion_noise' not in (d.get('texture') or ''): return d
    c={'mist01_2x2_pfx.png':(2,2,0.,3.)}.get(q)
    if not c: return None
    return {**d,'texture':q,'extra_textures':[],'cols':c[0],'rows':c[1],'sheet_fps':dict(mean=0.,min=0.,max=0.),'first_frame':dict(mean=(c[2]+c[3])/2,min=c[2],max=c[3])}
def way(FP,c,name,o):
    if not o.get('curves'): return {}
    e=next(x for x in FP.emitters(c['fx']) if x['name']==name); x=dict(v=c['values'],s=c['box_scale']); q=ways(FP,x,e,machine(FP,x,e),24,10); dl=o.get('distance_limit') or {}
    if not q: return {}
    B,M,S,life=q; at=lambda t:[(lambda u,j:M[j][a]+(M[j+1][a]-M[j][a])*(u-j))(t*10,min(9,int(t*10))) for a in range(3)]
    return dict(curves=[{**k,'move':at(min(1.,k['t']))} if 'w' in k or 'move' in k else k for k in o['curves']],start_velocity_cm_s={},w=[(B,M)],start_cm={a:dict(min=b[0],max=b[1]) for a,b in zip('xyz',B)},distance_limit=dict(full_up_to_m=dl.get('full_up_to_m') or 500,none_from_m=dl.get('none_from_m') or 100000))
def banks():
    F.machine(); import fx2_place as FP; os.chdir(R+'out'); P=placed(('m02_01',),BANK,False); C={}; E={}
    for x in P: C.setdefault(x['k'],dict(fx=x['fx'],box_scale=x['s'],values=x['v'],emitters={}))
    jobs=[]
    for f in sorted({x['fx'] for x in P}): L=FP.emitters(f); E[f]=dict(file=f,parameters={},emitters={}); jobs+=[('D',f,f,e['i'],(1.,1.,1.),{},24) for e in L]
    for k,c in C.items(): jobs+=[('C',k,c['fx'],e['i'],c['box_scale'],c['values'],14) for e in FP.emitters(c['fx'])]
    for w,k,n,o in F.pool(F._place,jobs,'far banks'): (E[k] if w=='D' else C[k])['emitters'][n]=o
    for f in E:
        for n in list(E[f]['emitters']):
            d=second(E[f]['emitters'][n])
            if d is None: del E[f]['emitters'][n]
            else: E[f]['emitters'][n]=d
    for c in C.values():
        for n,o in c['emitters'].items(): o.update(way(FP,c,n,o))
    for c in C.values():
        c['emitters']={n:{a:b for a,b in o.items() if a not in('texture','extra_textures','cols','rows','sheet_fps','first_frame')} for n,o in c['emitters'].items() if n in E[c['fx']]['emitters']}
    print('places',len(P),'kinds',len(C),{f:list(v['emitters']) for f,v in E.items()}); return P,C,E
def rows(P,C,E):
    h=F.text_of('fxp_export'); q={'__file__':R+'tools/fxp_export.py','__name__':'far'}; exec(h[:h.index('\nat={}')].replace('executioner|',''),q); q['J']={**q['J'],**E}; q['at']={x['k']:(x['t'][9]*100,x['t'][11]*100,x['t'][10]*100) for x in P}; n0=len(q['out'])
    for k in sorted(C): q['emit'](k,C[k])
    L=q['out'][n0:]; V=lambda a:(a[0],a[2],a[1]); used=q['used']
    for x in P:
        if x['k'] in used: t=x['t']; L.append('P Boletaria %s %.1f %.1f %.1f '%(x['k'],t[9]*100,t[11]*100,t[10]*100)+' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in V(a)))
    f=D+'fxp_Boletaria.txt'; A=rd(f); n=A.index(MARK[0]) if MARK[0] in A else len(A); z=A.index(MARK[1])+1 if MARK[1] in A else len(A); wr(f,[*[l for l in A[:n] if l.strip()],MARK[0],*L,MARK[1],*[l for l in A[z:] if l.strip()]]); print('rows',collections.Counter(l.split(' ')[0] for l in L),'skipped',dict(q['skip'])); return used
def rooms(P,used):
    f=D+'rooms_Boletaria.bin'; b=open(f,'rb').read(); assert b[:4]==b'DSR1'; o=4
    def u(): 
        nonlocal o; o+=4; return struct.unpack_from('<I',b,o-4)[0]
    def s():
        nonlocal o; n=b[o]; o+=1+n; return b[o-n:o].decode()
    N=[]
    for _ in range(u()): N.append(s()); s()
    nz=u(); nw=u()
    for _ in range(nz): s(); o+=8*nw
    k=u(); o+=4*k
    for _ in range(u()): s(); s(); s(); o+=4+60+8
    for _ in range(u()): w,h=u(),u(); o+=w*h
    for t in range(5):
        a=o
        if a>=len(b): names=[]; q=[]; break
        names=[s() for _ in range(u())]; n=u(); q=[b[o+20*i:o+20*i+20] for i in range(n)]; o+=20*n
    e=o; have=[r for r in q if names[struct.unpack_from('<I',r)[0]] not in used]
    for x in P:
        if x['k'] not in used: continue
        if x['k'] not in names: names.append(x['k'])
        have.append(struct.pack('<I3f2H',names.index(x['k']),x['t'][9]*100,x['t'][11]*100,x['t'][10]*100,N.index(x['room']),0))
    st=lambda t: struct.pack('B',len(t))+t.encode(); c=b[:a]+struct.pack('<I',len(names))+b''.join(map(st,names))+struct.pack('<I',len(have))+b''.join(have)+b[e:]; open(f,'wb').write(c); print('rooms',len(q),'->',len(have),'effects')
def main():
    n,L=falls(); assert n['waterfall_long_lit_v01']>=8 and n['waterfall_mist_with_controls']>=6,n; assert turns()>40,'the falling water is missing'; P,C,E=banks(); assert len(P)>=17,'the far banks are missing'; used=rows(P,C,E); assert len(used)>=10,used; rooms(P,used); sunlit([x for x in L if x['room'].startswith('m02_01')]+[dict(x,w=next(o['w'] for o in C[x['k']]['emitters'].values() if 'w' in o)) for x in P if x['k'] in used])
if __name__=='__main__': main()
