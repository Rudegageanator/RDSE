import re,json,glob,os,struct,sys,math
from collections import Counter,defaultdict
B='E:/DemonsSouls/source/nexus_ue/'; O=B+'out/'; D=B+'NexusUE/Content/Ds/Data/'; os.chdir(O); sys.path[:0]=[O,B+'tools']
import fx2_run as RR

def lines(p):
    f='fx2_hlsl/%s_2.hlsl'%p
    return open(f,encoding='utf8',errors='replace').read().split('\n') if os.path.exists(f) else None
def requests(L):
    R=[]
    for i,l in enumerate(L):
        m=re.search(r'if \(act\) \{ uint64_t a = ptr\(s\[(\d+)\], s\[\d+\] & 0xffff\) \+ \(uint64_t\)v\[(\d+)\] .*\+ 0u \+ 0u \+ (\d+)u; uint4 vs',l)
        if m: R.append((i,m[1],m[2],int(m[3]),{int(a):int(b) for a,b in re.findall(r'mb\.Store\(o \+ (\d+), v\[(\d+)\]\)',' '.join(L[i+1:i+5]))}))
    return R
def last(L,reg,i):
    pat=re.compile(re.escape(reg)+r' = ') if reg.startswith('vcc') else re.compile(r'(?<![\w])%s\[%s\] = '%(reg[0],reg[1:]))
    return next((j for j in range(i-1,0,-1) if pat.search(L[j])),None)
def source(L,reg,i,d=0):
    j=last(L,reg,i) if d<=12 else None
    if j is None: return None
    m=re.search(r'mb\.Load\(o \+ (\d+)\)',L[j])
    if m:
        for q in range(j,max(0,j-20),-1):
            a=re.search(r'uint64_t a = ptr\(s\[(\d+)\], s\[(\d+)\]\) \+ \(int64_t\)\((\d+)\)',L[q])
            if a: return int(a[3])+int(m[1])
        return None
    a=re.search(r'\{ uint a = ([^;]+);',L[j-1]) if re.search(r'= a;',L[j]) else None
    if a:
        e=a[1].strip()
        if re.fullmatch(r'[vs]\[\d+\]',e): return source(L,e[0]+e[2:-1],j-1,d+1)
        if e in('vcc.x','vcc.y'): return source(L,e,j-1,d+1)
    return None
_P={}
def place(p):
    if p in _P: return _P[p]
    L=lines(p); r=None
    if L:
        G=defaultdict(list)
        for i,b,ix,o,regs in requests(L): G[(b,ix)].append((i,o,regs))
        for v in G.values():
            if {0,16,32,48,64}<={o for _,o,_ in v} and any(o==64 and set(g)=={0} for _,o,g in v):
                for i,o,g in v:
                    if o==0 and 12 in g and r is None: r=source(L,'v%d'%g[12],i)
    else: r='no program'
    _P[p]=r; return r
_E={}
def emitters(f):
    f=f.strip('/')
    if f not in _E:
        if not any(x.endswith('/'+f) for x in RR.F): RR.F.append('./'+f)
        try: _E[f]=RR.emitters(f)
        except Exception: _E[f]=[]
    return _E[f]
def number(f,layer):
    one=lambda s:' '.join(s.split()); m=re.fullmatch(r'(.*) \((\d+)\)',layer); want,nth=(m[1],int(m[2])) if m and not any(one(e['name'])==one(layer) for e in emitters(f)) else (layer,1)
    for e in emitters(f):
        if one(e['name'])==one(want):
            if nth>1: nth-=1; continue
            q=place(e['prog'])
            if q=='no program': return None
            if q is None: return [0.0,4]
            k,=struct.unpack_from('<f',e['raw'],0x40+q); s,=struct.unpack_from('<I',e['raw'],0x40+q-4)
            return [round(k,4)+0.0,s] if abs(k)<=1 and s<=4 else None
    return None

def g3(x): return '%.4g'%float(x)
def bright(e):
    try: return max([max(k['rgb'][:3]) for k in e.get('curves') or [] if k.get('rgb')] or [0])
    except Exception: return 0
def rowbright(w):
    n=int(float(w[39])); return max([max(float(x) for x in w[40+10*k+4:40+10*k+7]) for k in range(n) if len(w)>=50+10*k] or [0])
def descriptions():
    Key=defaultdict(list); Pic=defaultdict(Counter); n=0
    for p in ('../export_fx2/gameplay_fx.json','../export_fx2/fx.json','../export_fx2/fogdoors.json','../export_fx2/scene_fx.json','../export_fx2/dragon_fx.json','../export_fx2/arena_fx.json','../export_fx2/magic_tint.json','fxaudit/all_fx.json','fxwire/fx_new.json','fxmiss/fx_mesh.json','fxmiss/fx_mesh_b.json','fxmiss/fx_extra.json','fxmiss/fogdoors2.json','fxtrig/place_lv.json',*sorted(glob.glob('../export_fx2/placements_m*.json'))):
        if not os.path.exists(p): continue
        d=json.load(open(p,encoding='utf8')); d=d.get('effects',d)
        for k,v in d.items():
            if not(isinstance(v,dict) and isinstance(v.get('emitters'),dict)): continue
            for l,e in v['emitters'].items():
                t=e.get('texture'); L=e.get('life_s') or {}
                if not t or not isinstance(L,dict): continue
                t=t.rsplit('.',1)[0]; s=e.get('start_cm') or {}; n+=1
                box=tuple(g3((s.get(a) or {}).get(b) or 0) for a in 'xyz' for b in('min','max')); life=(g3(L.get('min') or 0),g3(L.get('max') or 0)); f=v.get('file') or k
                x=(re.sub(r'\.cprt$','',f),l,k,bright(e))
                Key[(t,)+life+box].append(x); Key[(t,)+life].append(x); Key[(t,)].append(x)
    Fx={}
    for v in list(Key.values()): pass
    Lay={}
    for p in ('../export_fx2/fx.json','../export_fx2/gameplay_fx.json','../export_fx2/scene_fx.json','../export_fx2/dragon_fx.json','../export_fx2/fogdoors.json','fxmiss/fogdoors2.json','fxtrig/place_lv.json','fxaudit/all_fx.json','fxwire/fx_new.json',*sorted(glob.glob('../export_fx2/placements*.json'))):
        if os.path.exists(p):
            d=json.load(open(p,encoding='utf8')); d=d.get('effects',d)
            for k,v in d.items():
                if isinstance(v,dict) and isinstance(v.get('emitters'),dict): Lay.setdefault(k,(re.sub(r'\.cprt$','',v.get('file') or k),v['emitters']))
    m=0
    for p in ('fxtrig/place_lv.json',*sorted(glob.glob('../export_fx2/placements*.json'))):
        if not os.path.exists(p): continue
        for cid,c in (json.load(open(p,encoding='utf8')).get('configs') or {}).items():
            if not isinstance(c,dict) or c.get('fx') not in Lay: continue
            f,E=Lay[c['fx']]
            for l,b in E.items():
                e={**b,**((c.get('emitters') or {}).get(l) or {})}; t=e.get('texture'); life=e.get('life_s') or {}
                if not t or not isinstance(life,dict): continue
                Fx.setdefault(cid,[]).append((t.rsplit('.',1)[0],float(life.get('min') or 0),float(life.get('max') or 0),f,l,bright(e))); m+=1
    print(n,'layers in the descriptions,',m,'in',len(Fx),'configurations'); return Key,Fx
def fnv(s):
    h=0xcbf29ce484222325
    for c in s.encode('utf8'): h=((h^c)*0x100000001b3)&0xffffffffffffffff
    return h
def base(s): return re.sub(r'^g:','',s)
def alike(a,b):
    a=base(a).lower(); b=b.split('/')[-1].lower(); n=0
    for x,y in zip(a,b):
        if x!=y: break
        n+=1
    return n,-abs(len(a)-len(b))
RAIN={}
THICK={}
def thick(cur):
    n=base(cur)
    if n.startswith('fd_'):
        f='./fogdoors/_cmn/'+n
        if not os.path.exists(RR.P+f[2:]+'.cprt'): return 5.0
        if f not in RR.F: RR.F.append(f)
        for e in RR.emitters(n):
            if e['prog'].startswith('7d871db3'): return round(struct.unpack_from('<f',e['raw'],0x40+268)[0],4)
    return THICK.get(n,-.5)
def main():
    Key,Fx=descriptions(); Out={}; Pics=defaultdict(Counter); S=Counter(); Two=[]; Miss=[]; Need=set(); Rn=Counter(); Fog={}; Rows=set()
    Own=os.environ.get('DS_DATA',''); dat=lambda p: Own+p if Own and os.path.exists(Own+p) else D+p
    for p in ['fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt']+sorted(os.path.basename(x) for x in glob.glob(D+'fxp*.txt')):
        if not os.path.exists(dat(p)) or p.startswith('fxpath'): continue
        cur=''
        for ln in open(dat(p),encoding='utf8',errors='replace'):
            w=ln.split()
            if not w: continue
            if w[0]=='E' and len(w)>46: Rows.add(fnv('|'.join([cur,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])])))
            if w[0]=='C': cur=w[1]
            elif w[0]=='D' and len(w)>5: Need.add(w[1])
            elif w[0]=='R' and len(w)>24:
                n=Rn[w[1],w[3]]; Rn[w[1],w[3]]+=1; q=RAIN.get((w[3],n))
                if w[6]=='1' and q: Out[fnv('R|%s|%s|%d'%(w[1],w[3],n))]=q; S[p,'rain']+=1
                elif w[6]=='1': Need.add(w[3])
            elif w[0]=='E' and len(w)>46 and w[1][0]=='&': Fog[fnv('|'.join([cur,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))]=(thick(cur),cur); S[p,'fog']+=1
            elif w[0]=='E' and len(w)>16 and w[1][0] not in '&%@~' and float(w[4])>0:
                S[p,'lit']+=1; t=w[1]; M=[]; how=''
                for k,name in(((t,g3(w[8]),g3(w[9]))+tuple(g3(x) for x in w[10:16]),'box'),((t,g3(w[8]),g3(w[9])),'life'),((t,),'picture')):
                    C=Key.get(k) or []
                    if name!='box': C=[x for x in C if alike(cur,x[2])[0]>=min(12,len(base(cur)))]
                    if C: M=C; how=name; break
                if cur in Fx and how!='box' or cur in Fx and p.startswith('fxp'):
                    C=[x for x in Fx[cur] if x[0]==t]
                    if C: d=min(abs(x[1]-float(w[8]))+abs(x[2]-float(w[9])) for x in C); M=[(x[3],x[4],cur,x[5]) for x in C if abs(x[1]-float(w[8]))+abs(x[2]-float(w[9]))<=d+1e-4]; how='configuration'
                if M:
                    best=max(alike(cur,x[2]) for x in M); M=[x for x in M if alike(cur,x[2])==best]
                    if len(M)>1 and w[1]:
                        r=rowbright(w); far=lambda b:abs(math.log(max(b,1e-9)/max(r,1e-9))); M.sort(key=lambda x:far(x[3])); M=[x for x in M if far(x[3])<=far(M[0][3])+.02]
                    N=[]
                    for f,l,*_ in M:
                        q=number(f,l)
                        if q and q not in N: N.append(q)
                    if N:
                        if len({q[0] for q in N})>1: Two.append((p,cur,t,N,[x[1] for x in M][:4]))
                        Out[fnv('|'.join([cur,t,w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))]=N[0]; Pics[t][tuple(N[0])]+=1; S[p,how]+=1; continue
                    how='no program: '+M[0][0].split('/')[-1]+' / '+M[0][1]
                S[p,'none']+=1; Miss.append((p,cur,t,how)); Need.add(t)
    for f in [x for x in RR.F if 'dustmotes' in x]+['environment/water/_cmn/'+x for x in('camera_rain_level1','camera_rain_level2','camera_rain_level3','camera_rain_valley','vfx_rain_sim')]:
        if f:
            for e in emitters(f.strip('./')):
                q=number(f.strip('./'),e['name'])
                if 'camera_rain' in f and '-v' in sys.argv: print(f,e['name'],e['tex'],q)
                for t in e['tex']:
                    if q: Pics[t.rsplit('.',1)[0]][tuple(q)]+=1
    L=['# made by tools/fxlit.py: how each lit layer takes its light (k, size of its light map); see there']
    L+=['L %016x %g %d'%(h,k,s) for h,(k,s) in sorted(Out.items())]
    if os.path.exists(dat('fxlit.txt')):
        own=[l for l in open(dat('fxlit.txt'),encoding='utf8').read().split('\n') if l.startswith('L ') and l.endswith(' .')]; own=[l for l in own if int(l.split()[1],16) in Rows and int(l.split()[1],16) not in Out]; L+=own; print(len(own),'lines of other tools kept')
    L+=['F %016x %g'%(h,v) for h,(v,_) in sorted(Fog.items())]
    if '-v' in sys.argv: [print('fog',c,v) for v,c in sorted(Fog.values(),key=lambda x:x[1])]
    for t in sorted(Need|set(Pics)):
        if Pics.get(t): (k,s),_=Pics[t].most_common(1)[0]; L.append('T %s %g %d'%(t,k,s))
    P=(Own or D)+'fxlit.txt' if '--live' in sys.argv else O+'fxlit.txt'
    open(P,'w',newline='\n',encoding='utf8').write('\n'.join(L)+'\n'); print(P,len(L),'lines')
    for q in sorted({a for a,_ in S}): print(q,{b:n for (a,b),n in S.items() if a==q})
    print(len(Two),'rows fit layers with different numbers:'); [print('  ',x) for x in Two[:12]]
    print(len(Miss),'rows fit none:',Counter((a,h) for a,_,_,h in Miss)); [print('  ',x) for x in Miss[:12]]
    print('motes and rain without a number:',[t for t in Need if not Pics.get(t)]); print('numbers of the rows:',Counter(tuple(v) for v in Out.values()).most_common(12))
if __name__=='__main__': main()
