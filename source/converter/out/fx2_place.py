from fx2_export import *
from fx2_par import table
import fx2_sim as SSM, fx2_map as MP, fx2_pl as PL, re, hashlib
from fx2_names import props
PF=OUT+'placements.json'
def pval(v):
    if b'\x74\xf7\x81\x31' in v[:12] or b'\xf7\x81\x31\x4b' in v[:12]: return 'driven'
    for tag,n in ((b'\x6a\xf9\x47\xd1\x04',1),(b'\x6a\xf9\x47\xd1\x08',2),(b'\x6a\xf9\x47\xd1\x0c',3),(b'\x6a\xf9\x47\xd1\x10',4)):
        k=v.find(tag)
        if k>=0: 
            x=struct.unpack_from('<%df'%n,v,k+5); return x[0] if n==1 else list(x)
    return 'unread'
def scan(e,T,pre):
    o={}
    for d in(1,4,8,12,16,20,25,30,40,50,60,75,90,100,120,150,200,300,500,1000):
        try: o[d]=cont(e,2.0,cam=float(d),T=dict(T,pre=pre))[0][1] if e.get('cont') else cont(e,2.0,cam=float(d),T=dict(T,pre=pre))[1]
        except Exception: o[d]=None
    b=o[1]
    if not b: return None
    full=max([d for d in o if o[d] is not None and o[d]>.99*b and all(o[k] is not None and o[k]>.99*b for k in o if k<d)] or [0]); z=[d for d in o if o[d]==0 and d>full]
    return dict(full_up_to_m=full,none_from_m=min(z) if z else None)
VIEWBOX=('generic_dustmote_emitter','water_ambient_macro_ripple','m08_water_ambient_macro_ripple')
MAXS=40
ROT=None
FRONT=None
AGES=None
CAMS=(1.5,3.0,6.0,10.0,20.0,40.0,80.0,150.0)
def pstate(g):
    for k in('?2700','?2400'):
        if k in g and 28 in g[k] and 32 in g[k]: return g[k]
def lift(T,y,sc):
    T[0]=T[96]=(0,y,0); T[48]=T[144]=(0,-y/sc[1],0)
def camscan(e,T,scale):
    O=[]
    for c in CAMS:
        v=[]
        for k in range(5):
            T2=dict(T,cam=c,**({'start':int(1000*(20+k*1.7-AGES[k%len(AGES)]))} if AGES else {})); m,g=spawn(e,20+k*1.7,T2,seed=k+1,idx=(k*37)%64); P=pstate(g)
            if not P: continue
            L=fl(P[32]); L=L if 0<L<1e4 else 10.0; _,o=track(e,20+k*1.7,T2,seed=k+1,idx=(k*37)%64,dt=min(L/8,.4),maxs=min(L*.6,12)); v.append(max([y[2]['op'] for y in o if y[2]] or [0]))
        O.append(sum(v)/len(v) if v else 0.0)
    return O
def rot(m): 
    n=[math.sqrt(sum(m[4*i+j]**2 for i in range(3))) or 1 for j in range(3)]; return [[m[4*i+j]/n[j] for j in range(3)] for i in range(3)],n
def sim(a):
    f,i,scale,vals,n=a; e=emitters(f)[i]; tb=table(e); P=par(e); bad=[]
    for k,v in vals.items():
        if k not in tb: bad.append(k); continue
        if isinstance(v,str): continue
        o,s,_=tb[k]; v=v if isinstance(v,list) else [v]
        for j,x in enumerate(v[:s//4]): P[o+4*j]=u(float(x))
    T={'u':.5,'start':5000,'par':P,'scale':scale,'burst_index':-1}; env(e)
    if ROT: T['CR']=ROT
    rb=fx2_g.rb(e); c=int(round(rb['grid'][0])); rw=int(round(1/rb['grid'][2])); J={}; Y0=0.0
    if f=='crow_swarm': Y0=30.0; lift(T,Y0,scale); T['cam']=100.0
    model=next((p.replace('****/','') for p in e['paths'] if p.endswith('.cmdl')),None); w3=lambda p:[r(100*p[0],3),r(100*p[2],3),r(100*p[1],3)]
    J['params_not_in_file']=bad or None
    try:
        A=[cont(e,t,cam=1.0,T=T) for t in(.001,.4,1.0,1.7,2.7,5.1,9.3)]; rt=[x[0][1] for x in A]; bu=[x[1] for x in A]
        J['rate_per_s']=r(rt[0]) if max(rt)-min(rt)<1e-3*max(1,max(rt)) else dict(gusts=True,mean=r(ST.mean(cont(e,t*.37,cam=1.0,T=T)[0][1] for t in range(40)),3),max=r(max(rt),3)); J['burst']=bu[0] if len(set(bu))==1 else dict(zip(('0','0.4','1','1.7','2.7','5.1','9.3'),bu)); e['cont']=max(rt)>0; J['distance_limit']=scan(e,T,lambda m:0)
    except Exception as x: J['rate_per_s']=J['burst']=J['distance_limit']=None; J['emission_error']=repr(x)[:80]
    if f!='crow_swarm' and not model:
        try:
            O=camscan(e,T,scale); b=max(O)
            if b>0 and min(O)<.9*b:
                J['opacity_by_camera_distance']={'%g'%c_:r(x/b,2) for c_,x in zip(CAMS,O)}; T['cam']=CAMS[O.index(b)]; J['curves_measured_with_camera_at_m']=T['cam']
        except Exception as x: J['sim_error']='camera scan '+repr(x)[:80]
    R=[];ch=False
    for k in range(n):
        now=20.0+k*1.737
        for hi in(0,):
            try:
                if AGES: T['start']=int(1000*(now-AGES[k%len(AGES)]))
                if FRONT: SSM.MESHY=FRONT[0]+FRONT[1]*AGES[k%len(AGES)]
                T['frac']=0.0 if FRONT else (k*.618)%1; m,g=spawn(e,now,T,seed=k+1,idx=(k*37)%64); ch=ch or any(kk[0]=='?1b00' for kk in m.log); P0=pstate(g)
                if not P0: continue
                L=fl(P0[32]); L=L if 0<L<1e4 else 10.0; dt=min(1/15,max(1/60,L/40)) if L<4 else (1/20 if L<12 else min(.1,L/120))
                if 'ripple' in f or 'fly' in f or 'gnat' in f: dt=min(dt,1/20)
                P1,o=track(e,now,T,idx=(k*37)%64,seed=k+1,dt=dt,maxs=min(L+.1,MAXS))
                R.append((L,P0,o))
            except Exception as x: J['sim_error']=repr(x)[:100]
    J['child_of_parent']=ch or None
    V=[x for x in R if any(y[2] and y[2]['op']>0 for y in x[2])]; J['samples']=[len(R),len(V)]
    if not R: return J
    J['life_s']=mm([x[0] for x in R]); p0=[w3([fl(x[1].get(q,0))-(Y0 if q==4 else 0) for q in(0,4,8)]) for x in R]; v0=[w3([fl(x[1].get(q,0)) for q in(16,20,24)]) for x in R]
    J['start_cm']={q:mm([p[j] for p in p0],3) for j,q in enumerate('xyz')}; J['start_velocity_cm_s']={q:mm([p[j] for p in v0],3) for j,q in enumerate('xyz')}
    if model and R:
        J['model']=model; C=[]; sp=[]; sc_=[]
        for L,p,o in R:
            Mx=[(y[0],rot(y[3])) for y in o if y[3]]
            for (t0,(A0,n0)),(t1,(A1,n1)) in zip(Mx,Mx[1:]):
                tr_=sum(A0[i][j]*A1[i][j] for i in range(3) for j in range(3)); sp.append(math.degrees(math.acos(max(-1,min(1,(tr_-1)/2))))/(t1-t0)); sc_.append(n1[0])
        for t in(0,.05,.1,.2,.3,.4,.5,.6,.7,.8,.9,1):
            Z=[[fl(y[1].get(q,0))-fl(p.get(q,0)) for q in(0,4,8)] for L,p,o in R for y in [min(o,key=lambda y:abs(y[0]-t*L))]]; C.append(dict(t=t,move=[r(100*ST.mean(z[j] for z in Z),3) for j in(0,2,1)]))
        J['curves']=C; J['model_scale']=mm(sc_,3) if sc_ else None; J['model_turn_deg_per_s']=mm(sp,3) if sp else None; J['sideways_cm_over_life']=mm([100*math.hypot(fl(o[-1][1].get(0,0))-fl(p.get(0,0)),fl(o[-1][1].get(8,0))-fl(p.get(8,0))) for L,p,o in R],3)
    if not V: return J
    C=[]
    for t in(0,.05,.1,.2,.3,.4,.5,.6,.7,.8,.9,.95,1):
        Z=[]
        for L,p,o in V:
            y=min(o,key=lambda y:abs(y[0]-t*L)); 
            if y[2]:
                d_=[a_-b_ for a_,b_ in zip(y[2]['p'],[fl(p.get(q,0)) for q in(0,4,8)])]
                Z.append((y[2],d_))
        if not Z: C.append(dict(t=t,op=0)); continue
        M_=lambda g:r(ST.mean(g(z) for z in Z),3); C.append(dict(t=t,w=M_(lambda z:100*z[0]['w']),h=M_(lambda z:100*z[0]['h']),op=M_(lambda z:z[0]['op']),rgb=[r(ST.mean(z[0]['rgb'][j] for z in Z),3) for j in range(3)],move=[r(100*ST.mean(z[1][j] for z in Z),3) for j in(0,2,1)]))
    J['curves']=C; mid=[[y for y in x[2] if y[2] and y[2]['op']>0] for x in V]
    J['width_cm']=mm([100*max(y[2]['w'] for y in q) for q in mid],3); J['height_cm']=mm([100*max(y[2]['h'] for y in q) for q in mid],3); J['peak_opacity']=mm([max(y[2]['op'] for y in q) for q in mid],3); J['brightness']=mm([max(max(y[2]['rgb']) for y in q) for q in mid],3)
    ad=[y[2]['add'] for q in mid for y in q]; J['additive_share']=r(ST.mean(ad),3); J['lit_by_scene']=sorted({y[2]['lit'] for q in mid for y in q})!=[4]
    if c*rw>1:
        F=[((fidx(b_[2])-fidx(a_[2])+c*rw/2)%(c*rw)-c*rw/2)/(b_[0]-a_[0]) for q in mid for a_,b_ in zip(q,q[1:])]; J['sheet_fps']=mm(F,3); J['first_frame']=mm([fidx(q[0][2]) for q in mid],3)
    ro=[((math.degrees(math.atan2(b_[2]['ax'][1],b_[2]['ax'][0])-math.atan2(a_[2]['ax'][1],a_[2]['ax'][0]))+180)%360-180)/(b_[0]-a_[0]) for q in mid for a_,b_ in zip(q,q[1:])]; J['roll_deg_per_s']=mm(ro,3) if ro else None
    facing=[abs(q[0][2]['ax'][0]*q[0][2]['ay'][1]-q[0][2]['ax'][1]*q[0][2]['ay'][0])/max(1e-9,q[0][2]['w']*q[0][2]['h']) for q in mid]; J['faces_camera']=r(ST.mean(facing),2)
    return J
def static(e):
    rb=fx2_g.rb(e); a,b=rb['fl2'][2],rb['fl2'][3]; c=int(round(rb['grid'][0])); rw=int(round(1/rb['grid'][2]))
    mesh=next((p.replace('****/','') for p in e['paths'] if p.endswith('.cmsh')),None)
    return dict(start_mesh=mesh,texture=e['tex'][0][:-5]+'.png' if e['tex'] else None,extra_textures=[x[:-5]+'.png' for x in e['tex'][1:]],cols=c,rows=rw,max_alive=struct.unpack_from('<I',e['raw'],0x18)[0],pass_={0:'normal (translucent)',5:'distortion (bends the picture, not a colour)',8:'water height field (macro)',9:'water height field (micro)',13:'interface'}.get(rb['mode'],'mode %d, meaning not established'%rb['mode']),near_fade=None if a==100 else 'opacity * clamp(depth_m*%g + %g, 0, 1)'%(r(a,3),r(b,3)),soft_fade_cm=None if rb['fl2'][1]==float('inf') or not rb['flags']&8 else r(rb['fl2'][1]*100))
def load_(p): return json.load(open(p,encoding='utf8')) if os.path.exists(p) else {}
def save_(p,J):
    s=json.dumps(J,indent=1); s=re.sub(r'\[\s+([^\[\]{}]*?)\s+\]',lambda m:'['+' '.join(m[1].split())+']',s); s=re.sub(r'\{\s+([^\[\]{}]*?)\s+\}',lambda m:'{'+' '.join(m[1].split())+'}',s); open(p+'.tmp','w',encoding='utf8').write(s); os.replace(p+'.tmp',p)
def placed():
    D={}
    for n in('tut','bol'):
        for k,x in enumerate(json.load(open('E:/DemonsSouls/source/nexus_ue/export_%s/others.json'%n))['fx']): x['i']=k; x['map']=n; D.setdefault((x['room']),[]).append(x)
    import scene; O=[]
    for room,X in D.items():
        Q=[]
        for n,fl_,par_,C in PL.comps(room):
            t=None
            for h,q in C:
                if h=='c1a69458':
                    k=q.find(scene.T); t=list(struct.unpack_from('<12f',q,k+5)) if k>=0 else t
            for h,q in C:
                if h=='bc448068':
                    m=re.search(rb'\$/[ -~]*?\.cprt',q)
                    if m: Q.append((n,m[0].decode(),t,{k:pval(v) for k,v in props(q)}))
        for x in X:
            c=[q for q in Q if q[0]==x['n'] and q[1]==x['fx']]
            if len(c)>1: c=sorted(c,key=lambda q:math.dist(q[2][9:12],x['t'][9:12]) if q[2] else 9e9)
            x['par']=c[0][3] if c else None; O.append(x)
    return O
if __name__=='__main__':
    import scene
    G=[int(q) for q in sys.argv[1].split(',')]; n=int(sys.argv[2]) if len(sys.argv)>2 else 14; J=load_(PF) or dict(configs={},placements=[]); FX=load(); allp=placed(); t0=__import__('time').time()
    with M.Pool(12) as p:
        for g in G:
            fs=MP.GROUPS[g]; X=[x for x in allp if x['fx'].split('/')[-1][:-5] in fs]; names_=set(fs); J['placements']=[q for q in J['placements'] if q['fx'] not in names_]; jobs=[]; new={}
            for f in fs:
                E=emitters(f); FX.setdefault(f,{}); FX[f]['file']=next(q for q in MP.F if q.split('/')[-1]==f); FX[f]['parameters']={k:(v[2] if len(v[2])>1 else r(v[2][0],6)) for k,v in table(E[0]).items()}
                for e in E: jobs.append((('D',f,e['name']),(f,e['i'],(50.,50.,50.) if f in VIEWBOX else (1.,1.,1.),{},24)))
            X=[x for x in X]
            for x in X:
                f=x['fx'].split('/')[-1][:-5]; sc=[abs(round(q,2)) or .01 for q in x['s']]; v=x['par'] or {}; key=hashlib.md5(json.dumps([f,sc,v],sort_keys=True).encode()).hexdigest()[:8]
                J['placements'].append(dict(map=x['map'],i=x['i'],room=x['room'],n=x['n'],fl=x['fl'],fx=f,config=key,own_values=x['par'] is not None and len(v)>0)); 
                if key not in new and key not in J['configs']:
                    new[key]=1; J['configs'][key]=dict(fx=f,box_scale=sc,values=v,emitters={})
                    for e in emitters(f): jobs.append((('C',key,e['name']),(f,e['i'],tuple(sc),v,n)))
            print('group',g,'effects',len(fs),'placements',len(X),'configs',len(new),'jobs',len(jobs),flush=True)
            for (w,k,en),o in zip([j[0] for j in jobs],p.imap(sim,[j[1] for j in jobs],1)):
                if w=='C': J['configs'][k]['emitters'][en]={a:b for a,b in o.items() if b is not None}
                else:
                    FX[k].setdefault('emitters',{}); e=next(q for q in emitters(k) if q['name']==en); old=FX[k]['emitters'].get(en,{}); FX[k]['emitters'][en]={**static(e),**o}
            save_(JF,FX); save_(PF,J); print('  done',round(__import__('time').time()-t0),'s',flush=True)
