import os,sys,json,pickle,collections,types,io,contextlib,time,shutil
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; O=R+'out/'; LIST=O+'next/swirl/rowlayer.pkl'; KEEP=O+'fxskin/'
FILES=('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt')
def cut(s,*c):
    for a,b in c: assert a in s,a[:90]; s=s.replace(a,b)
    return s
def tools():
    import ds_fx as F
    if 'skin' in F.G: return F.G['skin']
    V=F.machine(); V.CUT[0]=True; import fx2_place as FP; S=sys.modules['fx2_sim']
    em=types.ModuleType('em'); em.EM=lambda s:FP.emitters(s); sys.modules['em']=em
    pb=types.ModuleType('probe'); pb.fl=FP.fl; pb.par=FP.par; pb.track=lambda *a,**k:S.track(*a,**k); sys.modules['probe']=pb
    NOWIND=('for q in range(cbs,cbs+4096,4): m.u(2,q,0)','pass')
    def load(name,text,*c):
        m=types.ModuleType(name); m.__file__=O+name+'.py'; sys.modules[name]=m; old=sys.argv; sys.argv=[name+'.py']
        try: exec(compile(cut(text,*c),name,'exec'),m.__dict__)
        finally: sys.argv=old
        return m
    K=load('skin_normal',F.text_of('skin_normal'),('d(40,16*q,64+q,12,3)','d(40,16*q,44+q,12,3)'),('m.f(64+q,12*i','m.f(44+q,12*i'),NOWIND,('for ag in (.6,','for ag in (*LATE,.6,'),
        ("D=R+'out/next/%s/src/Content/Ds/Data/'%who","D=R+'NexusUE/Content/Ds/Data/'"),("    for l in open(D+'fxpath.txt',encoding='utf8'):\n        if l.startswith('P '): w=l.split(); own.add((w[1],'steady' in w[5:6]))\n","    own|=OWNWAYS\n"))
    K.OWNWAYS=set(); L=load('front_law',F.text_of('front_law'),NOWIND,("D=R+'out/next/%s/src/Content/Ds/Data/'%who","D=R+'NexusUE/Content/Ds/Data/'"))
    F.G['skin']=K,L; return K,L
def lists():
    RW=json.load(open(O+'fxrows.json',encoding='utf8')); A=[]; no=collections.Counter()
    for f in FILES:
        if not os.path.exists(D+f): continue
        st=None; j=-1; last=None
        for n,l in enumerate(open(D+f,encoding='utf8'),1):
            w=l.split()
            if not w: continue
            if w[0]=='C': st=w[1]; j=-1; last=None
            elif w[0]=='E' and st:
                j+=1; e=st.split(':')[-1]; e=e[6:] if e.startswith('wmore_') else e; N=RW.get(e); last=dict(file=f,no=n,set=st,row=w,layer=(e,N[j]) if N and j<len(N) else None); A.append(last); no[f,'known' if last['layer'] else 'not known']+=1
            elif w[0]=='G' and last is not None: last['G']=[float(x) for x in w[1:9]]
            elif w[0]=='X' and last is not None: last['X']=[float(x) for x in w[1:]]
    os.makedirs(os.path.dirname(LIST),exist_ok=True); pickle.dump(A,open(LIST,'wb')); print('rows and their layers',dict(no)); return A
def ownways():
    import ds_fx as F; J=F.load(F.X+'gameplay_fx.json')['effects']; RW=F.load(O+'fxrows.json'); W=set(); import fx2_place as FP
    have={x[:-4] for d in('particles/vector_fields/','textures/vfx/vector_field/') for x in(os.listdir('E:/DemonsSouls/data/textures_dds/'+d+'_ps5/') if os.path.isdir('E:/DemonsSouls/data/textures_dds/'+d+'_ps5/') else [])}
    if not have: print('LEFT OUT no flow fields: layers they steer are measured as if they had none')
    for s,N in RW.items():
        if s not in J: continue
        E=FP.emitters(s); nm=F.names_of(E)
        for n,m in enumerate(N):
            o=J[s]['emitters'].get(m) or {}
            if m in nm and (o.get('samples') or [0,0])[1] and (s in F.OWNWAY or any(x[:-5] in have for x in E[nm.index(m)]['tex'])): W.add(('%s#%d'%(s,n),True))
    q,_,(M,MW,WP)=F._death(('list','',0,0)); W|={('%s#%d'%(f,i),False) for f,i,k in q}
    return W
def late(k):
    import ds_fx as F
    if 'bursts' not in F.G: F.G['bursts']=F.load(F.X+'gameplay_fx.json')['effects']
    b=((F.G['bursts'].get(k[0]) or {}).get('emitters',{}).get(k[1]) or {}).get('burst'); return tuple(float(t)+d for t,n in b[:3] for d in(.002,.009,.016) if t>.02) if isinstance(b,list) else ()
def _run(a):
    with contextlib.redirect_stdout(io.StringIO()):
        try:
            K,L=tools(); os.chdir(O); w,x=a
            if w=='job': K.LATE=x[2]; x=x[:2]
            return w,getattr(K if w in('job','axes') else L,w)(x),None
        except Exception as z: import traceback; return a[0],a[1],repr(z)[:120]+traceback.format_exc()[-400:]
def whole():
    os.makedirs(KEEP,exist_ok=True)
    for f in FILES:
        if not os.path.exists(D+f): continue
        s=open(D+f,encoding='utf8',newline='').read()
        if not any(l[:3] in('In ','On ') for l in s.split('\n')) and '\n# fx_skin' not in s: shutil.copyfile(D+f,KEEP+f)
        elif os.path.exists(KEEP+f): shutil.copyfile(KEEP+f,D+f); print(f,'as before this step')
def main():
    import ds_fx as F; t0=time.time(); whole(); A=lists(); K,L=tools(); os.chdir(O); K.OWNWAYS=ownways(); print(len(K.OWNWAYS),'layers with ways of their own')
    J={}; bad=collections.Counter()
    for r in K.rows():
        try: J.setdefault(K.key(K.layer(tuple(r['layer']))),[]).append(tuple(r['layer']))
        except Exception as x: bad[repr(x)[:60]]+=1
    jobs=[('job',(v[0],24,late(v[0]))) for v in J.values()]; Q={}
    for w,z,e in F.pool(_run,jobs,'off the skin'):
        if e: bad[e[:100]]+=1; continue
        k,o=z; o['rows']=sorted(set(J[k])); Q[k]=o
    pickle.dump(Q,open(K.OUT,'wb')); X={}
    for w,z,e in F.pool(_run,[('axes',(o['layer'],o.get('age',(0,.6))[1])) for o in Q.values()],'how they lie'):
        if e: bad[e[:100]]+=1
        else: X[z[0]]=z[1]
    pickle.dump(X,open(O+'skin_axes.pkl','wb')); print(len(jobs),'different layers on',len(K.rows()),'rows; not measured',dict(bad),'%.0f s'%(time.time()-t0),flush=True)
    bad.clear(); rows=L.rows(); J={}; [J.setdefault(r[3],(r[3],r[4],r[5],r[8])) for r in rows]; Z={}; W=[v for v in J.values() if not(v[0][1] in('sparks','clouds') and (v[0][0],'peel') in J)]
    for w,z,e in F.pool(_run,[('one',v) for v in W],'dissolving'):
        if e: bad[e[:100]]+=1
        else: Z[z[0]]=z[1]
    pickle.dump(Z,open(L.OUT,'wb')); Y={}
    for w,z,e in F.pool(_run,[('exact',(k,v[1],v[2],[float(x) for x in Z[k]['X'][:,5]] if 'X' in Z.get(k,{}) else None)) for k,v in J.items()],'their front'):
        if e: bad[e[:100]]+=1
        else:
            Y[z[0]]=z[1]
            if 'err' in z[1]: bad[z[1]['err'][:60]]+=1
    pickle.dump(Y,open(L.OUT2,'wb')); print(len(J),'layers of',len(rows),'rows on dissolving bodies; not measured',dict(bad),'%.0f s'%(time.time()-t0),flush=True)
    no=K.write('x'); print('   left without an On line:',collections.Counter((s.split(':')[-1],why[:40]) for f,s,j,why in no).most_common(12))
    g=F.mesher(); mv=types.ModuleType('fxmiss_sim'); mv.__dict__.update({k:v for k,v in g.items() if not k.startswith('__')}); sys.modules['fxmiss_sim']=mv; L.write('x')
    P=types.ModuleType('fx_pool'); old=sys.argv; sys.argv=['x','check']; exec(compile(cut(F.text_of('fx_pool'),("D=R+('out/next/%s/src/Content/Ds/Data/'%who if who else 'NexusUE/Content/Ds/Data/')","D=R+'NexusUE/Content/Ds/Data/'"),("if not g or g[0]!='G' or","if w[1][0] in '@~' or not g or g[0]!='G' or")).split("if __name__=='__main__'")[0],'fx_pool','exec'),P.__dict__); sys.argv=old; P.FILES=[p for p in P.FILES if os.path.exists(D+p) or print('LEFT OUT',p,'is not there')]
    f=io.StringIO()
    with contextlib.redirect_stdout(f): P.main('write','x',[])
    q=f.getvalue().split('\n'); print('places:',len(q)-2,'rows;',q[-2][:300])
    J=F.load(F.X+'gameplay_fx.json')['effects']; WP=set(F._death(('list','',0,0))[2][2]); t=open(D+'fxg.txt',encoding='utf8',newline='').read().split('\n'); st=None
    for i,l in enumerate(t):
        if l[:2]=='C ': st=l.split()[1][2:]
        elif l[:2]=='E ' and st in WP and t[i+1][:2]=='G ':
            m=max(int(o.get('max_alive') or 0) for o in J[st]['emitters'].values()); w=l.split(' '); g=t[i+1].split(' ')
            if m>int(float(w[7])): print('comes or goes:',st,w[7],'->',m); w[7]=str(m); g[-1]=str(m); t[i]=' '.join(w); t[i+1]=' '.join(g)
    open(D+'fxg.txt','w',encoding='utf8',newline='').write('\n'.join(t))
    for p in FILES:
        if os.path.exists(D+p):
            s=open(D+p,encoding='utf8',newline='').read()
            if s!=open(KEEP+p,encoding='utf8',newline='').read() and '\n# fx_skin' not in s: open(D+p,'w',encoding='utf8',newline='').write(s.rstrip('\n')+'\n# fx_skin\n')
    print('%.0f s'%(time.time()-t0))
if __name__=='__main__': main()
