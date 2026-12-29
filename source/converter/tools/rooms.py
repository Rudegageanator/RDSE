import sys,os,json,struct,collections,numpy as np
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); A=[a for a in sys.argv[1:] if not a.startswith('--')]; LIVE='--live' in sys.argv; sys.argv=['x']
import zones as Z, re
R=Z.R; D=Z.D; base=lambda m:re.sub(r'\d+$','',re.sub(r'(_[0-9a-f]{8})+$','',m)).rstrip('_')
PART={'m02_00':'Boletaria','m02_01':'Boletaria12',**json.load(open(R+'tools/lv_names.json')),'m01_00':'Nexus','m08_00':'Tutorial','m08_01':'Tutorial','m08_02':'TutorialDragon'}
LG={'Nexus':['m01_00'],'Boletaria':['m02_00','m02_01','m02_02','m02_03'],'Storms':['m03_00','m03_01','m03_02','m03_03'],'Latria':['m04_00','m04_01','m04_02'],'Valley':['m05_00','m05_01','m05_02'],'Stonefang':['m06_00','m06_01','m06_02'],'Tutorial':['m08_00','m08_01']}
def decals(w,room,dz):
    o=[]; PL={'export_tut':'tutorial','export_bol':'castle'}
    for e in Z.W[w][2]:
        f=R+e+'/decal_placements.json'
        if e in PL: P=json.load(open(R+'export_decal/placements.json',encoding='utf8'))[PL[e]]
        elif os.path.exists(f): P=json.load(open(f,encoding='utf8'))
        else: continue
        O=json.load(open(R+e+'/others.json',encoding='utf8'))['decals']; assert len(O)==len(P)
        for a,b in zip(O,P):
            if b: c=b['centre']; o.append(('-',(c[0]*100,c[2]*100,c[1]*100+dz),room(a['room'])))
    return o
SRCF={'Tutorial':[('light.json','m08_00'),('light.json','m08_01')],'Boletaria':[('light.json','m02_00'),('light_m02_01.json','m02_01'),('light_m02_02.json','m02_02'),('light_m02_03.json','m02_03')],
      'Stonefang':[('light_Stonefang.json',k) for k in('m06_00','m06_01','m06_02')],'Latria':[('light_Latria.json',k) for k in('m04_00','m04_01','m04_02')],'Storms':[('light_Storms.json',k) for k in('m03_01','m03_02','m03_03')],'Valley':[('light_Valley.json',k) for k in('m05_00','m05_01','m05_02')]}
def fogs(w,room,dz):
    o=[]
    for f,k in SRCF.get(w,()):
        for b in json.load(open(R+'export_light/'+f,encoding='utf8'))['levels'][k]['fog_boxes']: c=b['center_cm']; o.append((b['name'].replace(' ','_'),(c[0],c[1],c[2]+dz),room(b['room'])))
    return o
def effects(w,room,dz):
    if not FXP:
        import glob; OT={e:json.load(open(R+'export_%s/others.json'%e,encoding='utf8'))['fx'] for e in('tut','bol')}; FXC=FXP.setdefault('conf',{}); G=FXP.setdefault('at',collections.defaultdict(list))
        for f in sorted(glob.glob(R+'export_fx2/placements*.json'))+[R+'out/fxtrig/place_lv.json']:
            j=json.load(open(f,encoding='utf8')); FXC.update({k:v['fx'] for k,v in (j.get('configs') or {}).items()})
            for x in j.get('placements') or []:
                q=x.get('t') or OT[x['map']][x['i']]['t']; G[x['fx']].append((np.array(q[9:12])*100,x['room']))
    o=[]; lost=0
    for f in('fxp.txt','fxp_%s.txt'%w):
        if not os.path.exists(D+f): continue
        for l in open(D+f,encoding='utf8'):
            a=l.split()
            if len(a)<6 or a[0]!='P' or a[1]!=w: continue
            p=[float(v) for v in a[3:6]]; q=np.array((p[0],p[2],p[1])); L=FXP['at'].get(FXP['conf'].get(a[2]),[]); m={r for t,r in L if np.abs(t-q).max()<3} or {r for t,r in L if dz and np.abs(t-q+[0,dz,0]).max()<3}; lost+=not m
            for r in sorted(m): o.append((a[2],p,room(r)))
    if lost: print('   effects without a room',lost)
    return o
FXP={}
def st(s): b=s.encode('ascii','replace')[:255]; return struct.pack('B',len(b))+b
for w in A or list(Z.W):
    area,maps,zz,ex=Z.world(w); dz=-48000. if w=='Nexus' else 0.
    P=lambda t:(t[9]*100,t[11]*100,t[10]*100+dz)
    rooms=[]; ri={}
    def room(r):
        if r not in ri: ri[r]=len(rooms); rooms.append(r)
        return ri[r]
    for q in area.values():
        for k in ('high','low','shared'):
            for p in q[k]: room(p)
    pc=[]; seen=collections.defaultdict(list); n=collections.Counter()
    for e in ex:
        for i in json.load(open(R+e+'/scene.json',encoding='utf8'))['inst']:
            if 'x' in i: continue
            k=(base(i['m']),tuple(np.round(np.array(i['t'][9:])*50).astype(int)))
            if i.get('in11'):
                for e2,j in seen.get(k,[]):
                    if np.abs(np.array(i['t'])-np.array(j['t'])).max()<.02 and np.abs(np.array(i['s'])-np.array(j['s'])).max()<.01: pc.append((j['m'],P(j['t']),room(i['r']))); n['twins']+=1; break
                else: n['twin not found']+=1
            else: seen[k].append((e,i)); pc.append((i['m'],P(i['t']),room(i['r']))); n['pieces']+=1
    lp=[]
    for l in LG[w]:
        f=R+'export_light/lights_%s.json'%l
        if not os.path.exists(f): print('   no lamps of',l); continue
        for r in json.load(open(f,encoding='utf8')):
            if r.get('at_origin') or not r.get('pos_cm'): continue
            x=r['pos_cm']; lp.append((r['name'].replace(' ','_'),(x[0],x[1],x[2]+dz),room(r['room'])))
    dl=decals(w,room,dz); fl=fogs(w,room,dz); xl=effects(w,room,dz); names=list(zz); zi={z:k for k,z in enumerate(names)}; nw=(len(rooms)+31)//32; o=[b'DSR1',struct.pack('<I',len(rooms))]+[st(r)+st(PART.get(r[:6],'')) for r in rooms]+[struct.pack('<II',len(names),nw)]
    def bits(S):
        v=[0]*nw
        for r in S:
            if r in ri: v[ri[r]//32]|=1<<(ri[r]%32)
        return struct.pack('<%dI'%nw,*v)
    for z in names:
        full=set(); rough=set()
        for a,(l,h) in Z.states(zz,z).items():
            q=area.get(a)
            if not q: continue
            if h=='created': full|=set(q['high'])|set(q['shared'])
            if l=='created': (rough if q['low'] else full).update(q['low'] or q['high']); full|=set(q['shared'])
        o+=[st(z),bits(full),bits(rough)]
    lo=[(ri[l],ri[h]) for q in area.values() for l in q['low'] for h in q['high']]; o+=[struct.pack('<I',len(lo))]+[struct.pack('<HH',*x) for x in lo]
    pics=[]; mm=[]; ID={zz[z]['id']:k for k,z in enumerate(names)}
    for m in sorted(maps,key=lambda m:-float(m['d'].get('Priority',0))):
        d=m['d']; t=np.array(m['t'],float); X=t[:9].reshape(3,3); c=t[9:12]; pic=-1; tex=d.get('#db73c927') or d.get('#c1d26091')
        if tex: W_,H_,pal,I=Z.cctx(tex); lut=np.array([ID.get(c_,255) for c_ in pal]+[255]*(256-len(pal)),'u1'); pic=len(pics); pics.append((W_,H_,lut[I].tobytes())); n['pixels without a zone']+=int((lut[I]==255).sum())
        zn=zi.get(d.get('#31a78644'),-1)
        if not tex and zn<0: print('   map',m['n'],'names no zone'); continue
        v=lambda a:(float(a[0]),float(a[2]),float(a[1])); C=v(c*100); mm.append(st(m['n'])+st(str(d.get('#1592f72f') or ''))+st(str(d.get('#75482547') or ''))+struct.pack('<f',float(d.get('Priority',0)))+struct.pack('<15f',C[0],C[1],C[2]+dz,*v(X[0]),*v(X[1]),*v(X[2]),*(s*50 for s in m['s']))+struct.pack('<ii',-1 if pic>=0 else zn,pic))
    o+=[struct.pack('<I',len(mm))]+mm+[struct.pack('<I',len(pics))]
    for a,b,q in pics: o+=[struct.pack('<II',a,b),q]
    for L in (pc,lp,dl,fl,xl):
        nm=sorted({x[0] for x in L}); ni={x:k for k,x in enumerate(nm)}; o+=[struct.pack('<I',len(nm))]+[st(x) for x in nm]+[struct.pack('<I',len(L))]+[struct.pack('<I3fHH',ni[a],*p,r,0) for a,p,r in L]
    b=b''.join(o); print(w,'rooms',len(rooms),'zones',len(names),'maps',len(mm),'pieces',len(pc),dict(n),'lamps',len(lp),'decals',len(dl),'fog boxes',len(fl),'effects',len(xl),'%.1f MB'%(len(b)/1e6)); open((D if LIVE else R+'out/')+'rooms_%s.bin'%w,'wb').write(b)
