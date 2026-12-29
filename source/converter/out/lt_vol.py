import lt_dump as L,json,os
WORLD={'m08_00':['worlds/m08_00_00_00/**/*.cgpr'],'m08_01':['worlds/m08_01_00_00/**/*.cgpr'],'m02':['worlds/m02/**/*.cgpr'],'m01_00':['worlds/m01_00_00_00/**/*.cgpr'],'sky':['sky/**/*.cgpr']}
REN={'#cf0a6147':'Settings','#bc80a34d':'ColorGrading','#b8b6a43e':'EnableSaturation','#934fae4e':'EnableExposureBias','#fd5bf09c':'EnableContrast','#f2e90bf7':'EnableShadowMidtoneHighlight',
 '#2c16105b':'FadeX_m','#2b160ec8':'FadeY_m','#2e161381':'FadeZ_m','#8f857527':'VolumetricFogSettings','#cbe25f75':'Wind','#cc0461bf':'Burn','#4ad21749':'EnableScatterColor2','#bb359346':'DirectionalScatterColor'}
def clean(o):
    if isinstance(o,dict):
        r={REN.get(k,k):clean(v) for k,v in o.items()}; return {k:v for k,v in r.items() if v!={}}
    return o
def volumes(w):
    R=[]
    for p in L.files(*WORLD[w]):
        T=L.B.tree(p)
        for x in T:
            for c in x.c:
                a=L.comp(c)
                if a[0]!='RenderSetting': continue
                s=clean(a[2]); t,sc=L.B.xform(x); S=s.get('Settings',{})
                g=lambda k:S.pop(k,0) or 0
                q=x;cut=False
                while q.p>=0: q=T[q.p]; cut|=q.n.startswith('cut_') or 'Cinematic' in q.n
                R.append(dict(cutscene=cut or x.n=='CinematicCamera',name=x.n,file=os.path.basename(p),fl=x.fl,priority=g('Priority'),pos=t[9:],rot=t[:9],size=sc,fade=[g('FadeX_m'),g('FadeY_m'),g('FadeZ_m')],weight=s.get('WeightEvaluator',0),set=S))
    return R
DEF={'SunProperties':dict(Intensity=1.,GoboAlpha=1.,EnableSun=1),'SkyProperties':dict(Intensity=1.),'ColorGrading':dict(ColorFilter=[1,1,1,1],Saturation=1.,ExposureBias=0.,Contrast=1.,Gamma=1.,Shadow=[0,0,0,1],Midtone=[.5,.5,.5,1],Highlight=[1,1,1,1]),
 'CameraProperties':dict(EV=0.),'TonemapSettingProperties':dict(OperationMode='Auto',MinEV=0.,MaxEV=32.),'FogSettingProperties':{'#56f9e48c':.01,'ScatterColor':[1,1,1,1],'Absorption':.1,'Density':.01,'AmbientLight':[0,0,0,0],'GIMultiplier':1.},
 'FogDirectionality':{'ScatterDirectionality':.4,'EnableScatterColor2':0,'DirectionalScatterColor':[1,.644,.451,1]},'BloomProperties':dict(Threshold=1.,Strength=1.),'VolumetricFogSettings':dict(Range=3000.,DepthBias=.5,HistoryAmount=.75)}
EN={'ColorFilter':'EnableColorFilter','Saturation':'EnableSaturation','ExposureBias':'EnableExposureBias','Contrast':'EnableContrast','Gamma':'EnableGamma','Shadow':'EnableShadowMidtoneHighlight','Midtone':'EnableShadowMidtoneHighlight','Highlight':'EnableShadowMidtoneHighlight'}
def weight(v,p):
    d=[a-b for a,b in zip(p,v['pos'])]; m=0
    for k in range(3):
        ax=v['rot'][3*k:3*k+3]; s=abs(v['size'][k]) or 1e-6; q=abs(sum(a*b for a,b in zip(d,ax)))/s; f=max(v['fade'][k],.01)/s
        m=max(m,min(1,max(0,(q-.5+f)/f)))
    return 1-m
def mix(a,b,w):
    if isinstance(a,list): return [x+(y-x)*w for x,y in zip(a,b)]
    if isinstance(a,(int,float)) and isinstance(b,(int,float)): return a+(b-a)*w
    return b if w>=.5 else a
def resolve(V,p):
    import copy
    S=copy.deepcopy(DEF); used=[]
    for v in sorted((v for v in V if not v['fl']&1 and not v['fl']&4 and not v['cutscene']),key=lambda v:v['priority']):
        w=weight(v,p)
        if w<=0: continue
        used.append((v['name'],round(w,3)))
        for b,d in v['set'].items():
            if b not in S: continue
            if b!='ColorGrading' and not d.get('EnableOverride'): continue
            for k in S[b]:
                if b=='ColorGrading':
                    if not d.get(EN[k]): continue
                S[b][k]=mix(S[b][k],d.get(k,DEF[b][k]),w)
    return S,used
if __name__=='__main__':
    import sys
    for w in WORLD:
        V=volumes(w); print(w,len(V),'fl',{f:sum(v['fl']==f for v in V) for f in {v['fl'] for v in V}},'weights',{json.dumps(v['weight'])[:80] for v in V})
        print({json.dumps(v['set'].get('TonemapSettingProperties',{}).get('OperationMode')) for v in V})
        print({k for v in V for b,d in v['set'].items() if isinstance(d,dict) for k in d if k[0]=='#'},{b for v in V for b in v['set'] if b[0]=='#'})
