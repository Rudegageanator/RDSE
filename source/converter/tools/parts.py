import sys,os,json,struct,re,collections,numpy as np; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; sys.argv=sys.argv[:1]
src=open(R+'tools/lv_nav.py').read().split("for w in sys.argv[1:]")[0]; exec(src)
PART={'Boletaria':['Boletaria','Boletaria12','Boletaria13','Boletaria14'],'Stonefang':['Stonefang21','Stonefang22','Stonefang23'],'Latria':['Latria31','Latria32','Latria33'],'Storms':['Storms40','Storms41','Storms42','Storms43'],'Valley':['Valley51','Valley52','Valley53']}
EXP={'Boletaria':'export_bol','Boletaria12':'export_b12',**{v:'export_'+k for k,v in json.load(open(R+'tools/lv_names.json')).items()}}
def near(A,B):
    A=A.astype('f4'); B=B.astype('f4'); r=np.empty(len(A),'f4')
    for i in range(0,len(A),400): q=((A[i:i+400,None]-B[None])**2).sum(2); r[i:i+400]=np.sqrt(q.min(1))
    return r
out=[]
for w in PART:
    nt=0; C=[]
    for i,p in enumerate(PART[w]):
        r=load('%s_%02d_00_00'%(W[w][0],i),1.0)
        if not r: continue
        X=r[0][r[1][:,:3]].mean(1); out.append('N %s %s %d %d'%(w,p,nt,nt+len(X))); nt+=len(X); C.append((p,X,r[0]))
    b=open(D+'nav_%s.bin'%w,'rb').read(); print(w,'triangles here',nt,'in the file',struct.unpack('<ii',b[:8])[1])
    for a in range(len(C)):
        for c in range(a+1,len(C)):
            d=near(C[a][2],C[c][2]); P=C[a][2][d<150]
            if len(P)<1: d2=d.min(); print('  ',C[a][0],C[c][0],'nearest',round(float(d2)),'cm at',C[a][2][d.argmin()].round()); P=C[a][2][d<d2+100] if d2<3000 else P[:0]
            seen=set(); L=[]
            for q in P:
                k=tuple((q//800).astype(int))
                if k not in seen: seen.add(k); L.append(q)
            print('  ',C[a][0],C[c][0],'meeting places',len(L),[l.round().tolist() for l in L[:6]])
            out+=['B %s %s %s %.0f %.0f %.0f'%(w,C[a][0],C[c][0],*q) for q in L]
AREA={'m02':['export_bol','export_b12','export_m02_02','export_m02_03'],'m03':['export_m03_00','export_m03_01','export_m03_02','export_m03_03'],'m04':['export_m04_00','export_m04_01','export_m04_02'],'m05':['export_m05_00','export_m05_01','export_m05_02'],'m06':['export_m06_00','export_m06_01','export_m06_02']}
NM={v:k for k,v in EXP.items()}; base=lambda m:re.sub(r'\d+$','',re.sub(r'(_[0-9a-f]{8})+$','',m)).rstrip('_'); n=collections.Counter()
for area,L in AREA.items():
    seen=collections.defaultdict(list)
    for e in L:
        I=json.load(open(R+e+'/scene.json',encoding='utf8'))['inst']
        for i in I:
            if 'x' in i: continue
            k=(base(i['m']),tuple(np.round(np.array(i['t'][9:])*50).astype(int)))
            if i.get('in11'):
                for e2,j in seen.get(k,[]):
                    if np.abs(np.array(i['t'])-np.array(j['t'])).max()<.02 and np.abs(np.array(i['s'])-np.array(j['s'])).max()<.01: t=j['t']; out.append('S %s %s %.2f %.2f %.2f %s'%(NM[e2],j['m'],t[9]*100,t[11]*100,t[10]*100,NM[e])); n[NM[e2],NM[e]]+=1; break
                else: n['no twin',NM[e]]+=1
            else: seen[k].append((e,i))
ALSO=[('Boletaria12','m02_01_sec06_towerknight','Boletaria13')]+[('Boletaria',r,'Boletaria12') for r in('m02_00_sec07_balls','m02_00_sec12_cliffvista','m02_00_sec08_resting','m02_00_sec07_alley','m02_00_sec12_restingtowers')]
ALSO+=[('Boletaria12',r,'Boletaria') for r in sorted({i['r'] for i in json.load(open(R+EXP['Boletaria12']+'/scene.json',encoding='utf8'))['inst']})]
ONE=[('Boletaria13','m02_02_vista_bolsurroundings','gen_cliff_02_curve_vista_da66f487','Boletaria12')]
for p,room,to in ALSO:
    k=0
    for i in json.load(open(R+EXP[p]+'/scene.json',encoding='utf8'))['inst']:
        if 'x' in i or i.get('in11') or i['r']!=room: continue
        t=i['t']; out.append('S %s %s %.2f %.2f %.2f %s'%(p,i['m'],t[9]*100,t[11]*100,t[10]*100,to)); k+=1
    print('room',room,'of',p,'is drawn in',to,'too:',k,'pieces')
for p,room,m,to in ONE:
    k=0
    for i in json.load(open(R+EXP[p]+'/scene.json',encoding='utf8'))['inst']:
        if 'x' in i or i.get('in11') or i['r']!=room or i['m']!=m: continue
        t=i['t']; out.append('S %s %s %.2f %.2f %.2f %s'%(p,i['m'],t[9]*100,t[11]*100,t[10]*100,to)); k+=1
    print('model',m,'of',p,'is drawn in',to,'too:',k,'pieces')
print(n); nv=0
for i in json.load(open(R+EXP['Boletaria']+'/scene.json',encoding='utf8'))['inst']:
    if 'x' not in i and not i.get('in11') and 'vista' in i['r']: t=i['t']; out.append('V Boletaria %s %.2f %.2f %.2f'%(i['m'],t[9]*100,t[11]*100,t[10]*100)); nv+=1
print('far pieces of 1-1',nv)
if os.environ.get('LIVE')=='1': open(D+'parts.txt','w',newline='\n').write('# tools/parts.py: N = triangles of a part, B = where two parts meet, S = pieces two parts share, V = far scenery inside the own map of a part\n'+'\n'.join(out)+'\n'); print('written',len(out))
