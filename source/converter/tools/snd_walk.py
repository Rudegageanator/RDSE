import json,os,sys,shutil,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/'; S=json.load(open(D+'Data/snd.json',encoding='utf8')); O=json.load(open(R+'out/next/links/boxsnd.json'))
CAT=[]
for d in('export_bol/snd/','export_b12/game/snd/','export_m02_02/game/snd/','export_m02_03/game/snd/'):
    if os.path.exists(R+d+'snd.json'): CAT.append((R+d,json.load(open(R+d+'snd.json',encoding='utf8'))))
C={}; W={}; none=collections.Counter()
def add(n):
    if n in C or n in S['c'] or n in S['alias']: return True
    for d,J in CAT:
        e=J.get(n)
        if not e or not e.get('files'): continue
        c=dict(f=[x[:-4] for x in e['files']],v=e.get('vols') or e['vol'],x=e['bus'])
        for a,b in(('near','n'),('far','r'),('every','e'),('vol_db','d'),('max','m'),('chance','c'),('start','t')):
            if e.get(a): c[b]=e[a]
        if e['pitch']!=[1.,1.]: c['p']=e['pitch']
        if e.get('loop'): c['l']=1
        C[n]=c; w=[q for q in e.get('with',[])+e.get('layers',[])[1:] if add(q)]
        if w: c['w']=w
        for f in e['files']: W[f]=d+f
        return True
    none[n]+=1; return False
def tr(t):
    if isinstance(t,str): t=struct.unpack('<12f',bytes.fromhex(t[4:])) if t.startswith('hex:') else None
    return t
ue=lambda p:[round(p[0]*100,1),round(p[2]*100,1),round(p[1]*100,1)]
P={'Boletaria':[],'Tutorial':[]}; seen=set(); IN=('#1c4847a9','#97b23ad7'); GO=('#fc7a1b11','#0239ff21')
for b in O:
    m='Boletaria' if b['file'].startswith('m02') else 'Tutorial' if b['file'].startswith(('m08_00','m08_01')) else None; bx=b['comps'].get('Box'); sp=b['comps'].get('Sphere')
    if not m: continue
    rows=[r for r in b['rows'] if r.get('snd') and r['by'] in('Box','Sphere') and r['snd'].startswith(('bg_','amb_','lvl_'))]
    on=[r for r in rows if r['msg']=='#bcb6bbb1' and r['ev'] in IN]; off=[r for r in rows if r['msg']=='#bcb6bbb1' and r['ev'] in GO]; stop=any(r['msg']=='#7938fddf' for r in rows)
    if not on: continue
    T=b['base']['#f7642d1d']; t=tr(T['Transform']); sc=T.get('Scale') or [1,1,1]
    if bx: z=bx.get('Size') or [1,1,1]; half=[round(sc[i]*z[i]*50,1) for i in range(3)]
    else: half=[round((sp.get('Radius') or 1)*max(sc)*100,1),0,0]
    def nam(n): v=n+'@obj_bg_tut'; return v if m=='Tutorial' and any(v in J for _,J in CAT) else n
    def L(q): return [[nam(r['snd']),*ue(tr(r['at'])[9:]),round(r['t'],3)] for r in q if add(nam(r['snd']))]
    a=b['comps'].get('BasicTimer',{}).get('Time',-1); row=[*ue(t[9:]),*half,*[round(v,4)+0. for i in(0,3,6) for v in(t[i],t[i+2],t[i+1])],a,int(stop),L(on),L(off)]
    k=json.dumps(row)
    if row[17-0+0] is None or k in seen: continue
    seen.add(k)
    if row[17]: P[m].append(row)
add('obj_banner_burning')
out=dict(c=C,**P); s=json.dumps(out,separators=(',',':')); miss=[f for f in W if not os.path.exists(D+'snd2/'+f)]
print({m:(len(v),sum(1 for r in v if r[4]),'boxes') for m,v in P.items()},'new sounds',len(C),'no such sound',dict(none),'waves',len(W),'to copy',len(miss),round(sum(os.path.getsize(W[f]) for f in miss)/1e6),'MB','json',len(s)//1000,'kB')
p=R+'out/next/links/src/Content/Ds/Data/snd_walk.json'; os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'w',encoding='utf8',newline='').write(s)
if '--live' in sys.argv:
    for f in miss: q=D+'snd2/'+f; os.makedirs(os.path.dirname(q),exist_ok=True); shutil.copyfile(W[f],q)
    print('waves copied')
