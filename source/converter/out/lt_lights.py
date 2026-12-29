import lt_dump as L,re,math
G={'m08_00':'worlds/m08_00_00_00/**/*.cgpr','m08_01':'worlds/m08_01_00_00/**/*.cgpr','m02_00':'worlds/m02_00_00_00/**/*.cgpr','m01_00':'worlds/m01_00_00_00/**/*.cgpr'}
UN={'#bc7d422c':('lm',1.),'#546dda96':('W',15.),'#875056fe':('raw',None)}
def ev(e):
    if e is None: return None
    if isinstance(e,(int,float)): return (float(e),)*3+('const',)
    if isinstance(e,list): return (e,e,e,'const')
    if not isinstance(e,dict): return None
    t=e.get('_t')
    if t in('#1f865589','#6cf465d4'): v=e.get('Value',0.); return (v,v,v,'const')
    if t=='#0caa5178': o,m=e.get('Offset',0.) or 0.,e.get('#3b035342',1.); m=m if isinstance(m,(int,float)) else 1.; return (o,o-m,o+m,'noise')
    if t=='#664b926a':
        a,b=ev(e.get('A')),ev(e.get('B'))
        if a and b and isinstance(a[0],(int,float)) and isinstance(b[0],(int,float)) and e.get('Operator')=='#fa0f333e': return (a[0]*b[0],a[1]*b[1],a[2]*b[2],'const x noise')
    if t=='#ec611f6d': return ev(e.get('Input'))
    if t=='#24132263':
        c,k=ev(e.get('#e169559a')),ev(e.get('Scale')) or (1.,1.,1.,'const')
        if c and isinstance(c[0],list): return ([v*k[0] for v in c[0][:3]]+[1.],[v*k[1] for v in c[0][:3]]+[1.],[v*k[2] for v in c[0][:3]]+[1.],'colour x '+k[3])
    return None
def rows(lev):
    R=[]
    import os
    for p in L.files(G[lev]):
        T=L.B.tree(p)
        for x in T:
            for c in x.c:
                a=L.comp(c)
                if a[0]!='Light' or a[1] not in('Point','Spot'): continue
                q=x; ch=[]
                while 1:
                    ch.append(q)
                    if q.p<0: break
                    q=T[q.p]
                d=a[2]; t,s=L.B.xform(x); C=d.get('#fd4b7b3d') or {}; E=d.get('#fda8fc66') or {}; on=d.get('#6735484c')==1
                r=dict(name=x.n,room=os.path.basename(p)[:-5],kind=a[1].lower(),path='/'.join(y.n for y in ch[::-1][:-1]),t=t,disabled=any(y.fl&1 for y in ch),cut=any(re.match(r'cut_|cam_|cs_',y.n) for y in ch),fl=x.fl,uses_evaluators=on,E=E,d=d)
                col=C.get('Color',[1.,1.,1.,1.]); b=d.get('Brightness',1.); rad=d.get('Radius',50.); cone=d.get('ConeAngle'); pen=d.get('PenumbraAngle'); bv=(b,b,b,'const')
                if on:
                    e=ev(E.get('ColorEvaluator')); col=e[0] if e and isinstance(e[0],list) else None
                    bv=ev(E.get('BrightnessEvaluator')); e=ev(d.get('RadiusEval')); rad=e[0] if e else None
                    if a[1]=='Spot':
                        e=ev(d.get('#d44da0bb')); cone=e[0] if e else None; e=ev(d.get('#f9f7656a')); pen=e[0] if e else None
                un=d.get('BrightnessUnits'); u=UN.get(un,('raw',None))
                div=math.pi if a[1]=='Spot' else 4*math.pi
                f=None if not bv else [ (v*u[1]/div if u[1] else v) if isinstance(v,(int,float)) else None for v in bv[:3]]
                r.update(color=col[:3] if col else None,units=u[0],brightness=bv[0] if bv else None,bri_min=bv[1] if bv else None,bri_max=bv[2] if bv else None,bri_kind=bv[3] if bv else 'curve',candela=f[0] if f else None,range_m=rad,cone=cone,penumbra=pen,shadow=d.get('CastShadow',0),flags=d.get('LightFlags'),gi=C.get('GlobalIllumination'),fog=C.get('#884f5fb8',1),excl=[k for k in('ExcludeEnv','ExcludeCharacter','ExcludeBoss','ExcludeEnemy','ExcludeWater') if C.get(k)],gobo=d.get('GoboTexture'),evadj=d.get('EVAdjustment') or {},att=d.get('Attenuation'))
                R.append(r)
    return R
if __name__=='__main__':
    import collections,json
    for lev in ('m08_00','m08_01','m02_00'):
        R=rows(lev); A=[r for r in R if not r['disabled'] and not r['cut']]
        print(lev,len(R),'active',len(A),'evaluators',sum(r['uses_evaluators'] for r in A),'noColour',sum(r['color'] is None for r in A),'noBri',sum(r['candela'] is None for r in A),collections.Counter((r['kind'],r['units']) for r in A),collections.Counter(r['bri_kind'] for r in A),'evadj',sum(bool(r['evadj'].get('Enable')) for r in A),collections.Counter(str(r['att']) for r in A),collections.Counter(str(r['gi']) for r in A),'shadow',sum(bool(r['shadow']) for r in A))
        n=0
        for r in A:
            if r['candela'] is None or r['bri_kind'].startswith('math') or r['bri_kind']=='noise':
                n+=1
                if n<5: print('  ',r['name'],r['room'],r['bri_kind'],json.dumps(r['E'].get('BrightnessEvaluator'))[:600],r['brightness'],r['candela'])
