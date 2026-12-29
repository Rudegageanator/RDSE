import sys,os,re,json,struct,collections,numpy as np
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out'); os.chdir('E:/DemonsSouls/source/nexus_ue/out')
import lt_dump as L
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; O='E:/DemonsSouls/data/other/levels/'
W={'Nexus':('m01_nexus','nexus',['export']),'Boletaria':('m02_boletarian_palace','boletaria',['export_bol','export_b12','export_m02_02','export_m02_03']),'Storms':('m03_shrine_of_storms','shrineofstorms',['export_m03_00','export_m03_01','export_m03_02','export_m03_03']),
   'Latria':('m04_tower_of_latria','toweroflatria',['export_m04_00','export_m04_01','export_m04_02']),'Valley':('m05_valley_of_defilement','valleyofdefilement',['export_m05_00','export_m05_01','export_m05_02']),
   'Stonefang':('m06_stonefang_tunnel','stonefang',['export_m06_00','export_m06_01','export_m06_02']),'Tutorial':('m08_tutorial','tutorial',['export_tut'])}
def cctx(tex):
    f='E:/DemonsSouls/data/textures/'+tex.replace('$/','').replace('****','_cmn'); b=open(f,'rb').read(); w,h,n=struct.unpack_from('<3I',b); return w,h,struct.unpack_from('<%dI'%n,b,12),np.frombuffer(b,'u1',w*h,12+4*n).reshape(h,w)
def world(w):
    d,n,ex=W[w]; T=L.B.tree(O+'%s/_cmn/%s.cgpr'%(d,n)); area={}; maps=[]
    for x in T:
        P=[]; C=None
        for k in x.c:
            a=L.comp(k)
            if a[0]=='ScriptPackage': P.append(os.path.basename(a[2].get('ScriptPackage'))[:-5])
            if a[0]=='AreaLoader' and a[1]=='Controller': C=a[2].get('#b35bfe7f')
            if a[0]=='AreaLoader' and a[1]=='Map': t,s=L.B.xform(x); maps.append(dict(n=x.n,t=[float(v) for v in t],s=[float(v) for v in np.array(s)*np.ones(3)],d=a[2],fl=x.fl))
        if C and P:
            q=area.setdefault(C,dict(high=[],low=[],shared=[]))
            for p in P: q['low' if p.endswith('_low') else 'shared' if p.endswith('_shared') else 'high'].append(p)
    s=open(O+'%s/_cmn/%szones.cxml'%(d,n),encoding='utf8').read(); Z={}
    for m in re.finditer(r'<Zone ([^>]*?)(/?)>',s):
        h=dict(re.findall(r'(\w+)="([^"]*)"',m[1])); body='' if m[2] else s[m.end():s.index('</Zone>',m.end())]; Z[h['name']]=dict(id=int(h['zoneId'][1:],16),up=h.get('inherit'),areas={a['name']:a for a in (dict(re.findall(r'(\w+)="([^"]*)"',q)) for q in re.findall(r'<Area ([^>]*)/>',body))},h=h)
    return area,maps,Z,ex
def states(Z,z):
    r=dict(states(Z,Z[z]['up'])) if Z[z]['up'] else {}
    for a,v in Z[z]['areas'].items(): o=r.get(a,(None,None)); r[a]=(v.get('low',o[0]),v.get('high',o[1]))
    return r
def drawn(area,Z,z):
    r=set()
    for a,(l,h) in states(Z,z).items():
        q=area.get(a)
        if not q: continue
        if h=='created': r|=set(q['high'])|set(q['shared'])
        if l=='created': r|=set(q['low'] or q['high'])|set(q['shared'])
    return r
def mapper(w,maps,Z,flip='11',group=None):
    ID={z['id']:n for n,z in Z.items()}; M=[]
    for m in maps:
        t=np.array(m['t'],float); d=m['d']; pic=None
        if '#c1d26091' in d or '#db73c927' in d: W_,H_,pal,I=cctx(d.get('#db73c927') or d['#c1d26091']); pic=(W_,H_,[ID.get(c) for c in pal],I)
        M.append((float(d.get('Priority',0)),t[:9].reshape(3,3),t[9:12],np.array(m['s'],float)/2,d.get('#31a78644'),pic,d.get('#1592f72f'),d.get('#75482547'),m['n']))
    M.sort(key=lambda m:-m[0])
    def at(p,group=group):
        for pr,A,c,h,z,pic,g1,g2,n in M:
            if group is not None and g2 is not None and g2!=group: continue
            q=A@(np.asarray(p,float)-c)
            if (abs(q)>h).any(): continue
            if pic:
                u,v=(q[0]/h[0]+1)/2,(q[2]/h[2]+1)/2
                if flip[0]=='1': u=1-u
                if flip[1]=='1': v=1-v
                r=pic[2][pic[3][min(int(v*pic[1]),pic[1]-1),min(int(u*pic[0]),pic[0]-1)]]
                if r: return r
                continue
            return z
        return None
    return at
if __name__=='__main__':
    LOWN=json.load(open(R+'out/lown.json')) if os.path.exists(R+'out/lown.json') else {}
    for w in W:
        area,maps,Z,ex=world(w); rooms=collections.Counter()
        for e in ex:
            for i in json.load(open(R+e+'/scene.json',encoding='utf8'))['inst']:
                if 'x' not in i: rooms[i['r']]+=1
        P={p for q in area.values() for k in q.values() for p in k}; rooms.update({k:v for k,v in LOWN.items() if k in P}); all_=sum(rooms.values())
        print('==',w,'areas',len(area),'zones',len(Z),'maps',len(maps),'| rooms of ours without an area:',{r:c for r,c in rooms.items() if r not in P},'| rooms without pieces of ours:',[p for p in P if p not in rooms and 'collision' not in p and '_shared' not in p],'pieces',all_)
        for z in Z:
            v=drawn(area,Z,z); n=sum(rooms[r] for r in v); lo=sum(rooms[r] for r in v if r.endswith('_low')); print('   %-36s rooms drawn %3d pieces %6d (rough %4d)'%(z,len(v),n,lo))
