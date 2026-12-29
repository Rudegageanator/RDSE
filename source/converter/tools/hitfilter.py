import sys,os,re,json,glob,struct,collections,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; LIVE=os.environ.get('LIVE')=='1'; import msbhits
LV=json.load(open(R+'tools/lv_names.json')); EXP={'Tutorial':'export_tut','Nexus':'export','Boletaria':'export_bol','Boletaria12':'export_b12',**{v:'export_'+k for k,v in LV.items()}}
MSB={'Boletaria':'m02_00','Boletaria12':'m02_01','Tutorial':'m08_00','Nexus':'m01_00',**{v:(k if k.startswith('m') else 'm'+k) for k,v in LV.items()}}
WORLD={'Tutorial':'Tutorial','Nexus':'Nexus','Boletaria':'Boletaria','Boletaria12':'Boletaria','Boletaria13':'Boletaria','Boletaria14':'Boletaria',**{v:v[:-2] for v in LV.values() if v[:-2] in ('Stonefang','Latria','Storms','Valley')}}
KEY={9:'c',10:'c',11:'e',19:'e',12:'w',13:'n',14:'n',15:'n',16:'n',17:'n',18:'n',20:'n',29:'n'}
def glb(p):
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); B=28+n; ac=j['accessors']; bv=j['bufferViews']; L=[]
    def g(a,dt,c): v=bv[ac[a]['bufferView']]; return np.frombuffer(b,dt,ac[a]['count']*c,B+v.get('byteOffset',0)+ac[a].get('byteOffset',0)).reshape(-1,c)
    for me in j['meshes']:
        for q in me['primitives']: t={5125:'<u4',5123:'<u2'}[ac[q['indices']]['componentType']]; P=g(q['attributes']['POSITION'],'<f4',3).astype(float); L.append(P[g(q['indices'],t,1).reshape(-1,3).astype(int)])
    return np.concatenate(L)
rows=[]; fall=[]; cnt=collections.Counter(); bad=[]
for part in EXP:
    if part not in WORLD: continue
    f=R+EXP[part]+'/collision.json'
    if not os.path.exists(f): continue
    try: H={p['n']:p['typ'][0] for p in msbhits.parts(MSB[part]) if p['t']==5}
    except FileNotFoundError: print(part,'no map file'); continue
    want=collections.defaultdict(set)
    for i in json.load(open(f,encoding='utf8'))['inst']:
        if not re.match(r'h\d{4}',i['n']): continue
        k=H.get(i['n']); k=H.get(re.sub(r'_\d{4}$','',i['n'])) if k is None else k
        if k is None: bad.append((part,i['n'])); continue
        want[i['m']].add(k)
        if k in (13,15):
            t=np.array(i['t'],float); q=((glb(R+EXP[part]+'/col/'+i['m']+'.glb')*np.array(i['s'],float))@t[:9].reshape(3,3)+t[9:12])[:,:,[0,2,1]]*100-np.array([0,0,48000. if part=='Nexus' else 0.])
            for a in q: fall.append('%s %s %d '%(WORLD[part],part,k)+' '.join('%.0f'%v for v in a.reshape(-1)))
    for m,ks in sorted(want.items()):
        key={KEY.get(k,'wca') for k in ks}; assert len(key)==1,(part,m,ks); key=key.pop()
        if key=='wca': continue
        a=glob.glob(R+'NexusUE/Content/%s/COL/%s/**/*.uasset'%(part,m.lower()),recursive=True); a=[x for x in a if '/StaticMeshes/' in x.replace('\\','/')]
        if not a: bad.append((part,m,'no asset')); continue
        p='/Game/'+a[0].replace('\\','/').split('/Content/')[1][:-7]; rows.append('%s/%s %s'%(part,m.lower(),'n' if key=='n' else '%s=%s.%s'%(key,p,p.split('/')[-1]))); cnt[key]+=1
print('rows',len(rows),dict(cnt),'| triangles of the abyss planes',len(fall),collections.Counter(' '.join(x.split()[1:3]) for x in fall),'| not placed or unknown',bad)
if LIVE:
    p=R+'NexusUE/Content/Ds/Data/colsplit.txt'; L=[x for x in open(p,encoding='utf8').read().split('\n') if x and not re.match(r'[^/ ]+/h\d{4}b\d',x)]; open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L+rows)+'\n'); open(R+'NexusUE/Content/Ds/Data/fall.txt','w',encoding='utf8',newline='\n').write('\n'.join(fall)+'\n'); print('written: colsplit.txt',len(L)+len(rows),'rows, fall.txt',len(fall))
