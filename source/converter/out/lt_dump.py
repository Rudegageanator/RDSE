CUT=200
import sys,struct,glob,collections,os
sys.path[:0]=['E:/DemonsSouls/source/nexus_ue/tools','E:/DemonsSouls/source/nexus_ue/out']
import brk_props as B, cgpr, lt_names
N=lt_names.names(); D='E:/DemonsSouls/data/other/scripts/'
ENUM={0x0689a28d,0xb6168ccd}
N.update({lt_names.fnv(w):w for w in 'BrightnessUnits SunShadowProperties ColorEvaluator EVAdjustment ReferenceEV GoboAlpha GoboTexture RainProperties GIMultiplier ParticleMultiplier WeightEvaluator Absorption GlobalIlluminationProperties BlendAlpha FadeInRange ProbeData ParticleSystemProperties BrightnessEval ExcludeEnemy SSRProperties WindIntensity Intensity FogSettingProperties Midtone RadiusEval TessellationProperties ScatterDirectionality PenumbraAngle BlendDistance BloomProperties DepthBias BrightnessEvaluator AmbientTint EditorSize Gamma MaxDistance MaxIterations NoiseAmount FadeFalloff WindDirection BakeVisibility EnableSun ActiveGroup HistoryAmount CastShadow WindProperties EnableGamma WindSpeed ExcludeEnv RadialAttenuation GustSpeed LocalCubemapOffset AutoGenerate DebugColor AmbientProperties TonemapSettingProperties FogDensity SkyProperties GustIntensity ExcludeCharacter BurnOverall SunProperties ExposureBias ExtinctionModifier OperationMode LensDebris AmbientLight BurnDistance ExcludeBoss FogMultiplier CameraProperties ScatterColor CutoffDistance FarStart ProbeTree ColorEval ExcludeWater ColorFilter FogDirectionality EnableColorFilter VignetteProperties DOFProperties LightingGroup BlendPriority ProbeSpacing ETonemapMode::Auto Contrast'.split()})
def nm(h): return N.get(h,'#%08x'%h)
def val(x):
    if len(x)==1: return x[0]
    if len(x) in(4,8,12,16,48):
        f=struct.unpack('<%df'%(len(x)//4),x)
        if all(v==0 or 1e-6<abs(v)<1e9 for v in f): return [float('%.6g'%v) for v in f] if len(f)>1 else float('%.6g'%f[0])
        if len(x)==4: i=struct.unpack('<i',x)[0]; return i if abs(i)<65536 else nm(i&0xffffffff)
    if x and x[0]==len(x)-1 and all(32<=c<127 for c in x[1:]): return x[1:].decode()
    return None
def struct_(b,o,e,depth=0):
    f=B.fields(b,o,e)
    if f is None: return None
    return {nm(h):(nm(struct.unpack_from('<I',b,p)[0]) if h in ENUM else value(b,p,p+z,depth+1)) for h,(p,z) in f.items()}
def value(b,o,e,depth=0):
    n=e-o
    if n>=7 and depth<12:
        try:
            z,p=cgpr.varint(b,o+4)
            if p+z==e:
                s=struct_(b,p,e,depth)
                if s is not None: s={'_t':nm(struct.unpack_from('<I',b,o)[0]),**s}; return s
        except Exception: pass
    if n>=2:
        s=struct_(b,o,e,depth)
        if s: return s
        if n==2 and s=={}: return {}
    if n>6:
        s=struct_(b,o+4,e,depth)
        if s: return {'_t':nm(struct.unpack_from('<I',b,o)[0]),**s}
    if n>=4:
        c,=struct.unpack_from('<I',b,o); q=o+4; L=[]
        if 0<c<5000:
            try:
                for _ in range(c):
                    z,p=cgpr.varint(b,q)
                    if p+z>e: raise ValueError
                    L.append(value(b,p,p+z,depth+1)); q=p+z
                if q==e: return L
            except Exception: pass
    v=val(b[o:e]); return v if v is not None else 'hex:'+b[o:e].hex()[:CUT]
class Row:
    __slots__=('c','a','b','d')
    def __init__(s,c): s.c=c; s.a=nm(c.cls); s.b=nm(c.sub); s.d=Row
    def __len__(s): return 3
    def __iter__(s): yield s.a; yield s.b; yield s[2]
    def __eq__(s,o): return tuple(s)==tuple(o)
    __hash__=None
    def __getitem__(s,i):
        if i==0: return s.a
        if i==1: return s.b
        if i in(2,-1):
            if s.d is Row: s.d=struct_(s.c.b,s.c.o,s.c.e)
            return s.d
        return tuple(s)[i]
def comp(c): return nm(c.cls),nm(c.sub),struct_(c.b,c.o,c.e)
def late(c): return Row(c)
def files(*w):
    L=[]
    for x in w: L+=glob.glob(D+x,recursive=True)
    return sorted(L)
if __name__=='__main__':
    C=collections.Counter(); ex={}
    for p in files('worlds/m08*/**/*.cgpr','worlds/m02*/**/*.cgpr','sky/**/*.cgpr'):
        try: T=B.tree(p)
        except Exception as e: print('FAIL',p,e); continue
        for x in T:
            for c in x.c: k=(nm(c.cls),nm(c.sub)); C[k]+=1; ex.setdefault(k,(os.path.basename(p),x.n))
    for k,n in C.most_common(): print(n,*k,ex[k])
