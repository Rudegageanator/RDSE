import sys,os,struct,json,math; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from map_data import sections,nm
R='E:/DemonsSouls/source/nexus_ue/'; O=os.environ.get('OUT',R+'NexusUE/Content/Ds/Data/').rstrip('/')+'/'; L=lambda n:{x['id']:x for x in json.load(open(R+'export_bol/data/%s.json'%n,encoding='utf8'))}
NP,TH,CH=L('NpcParam'),L('NpcThinkParam'),L('CharaInitParam'); out=[]
W={'Boletaria':('m02',4,0),'Latria':('m04',3,0),'Nexus':('m01',1,480),'Stonefang':('m06',3,0),'Storms':('m03',4,0),'Tutorial':('m08',2,0),'Valley':('m05',3,0)}
for w,(m0,n,off) in W.items():
    X=lambda p:(-p[0]*100,p[2]*100,(p[1]-off)*100)
    for i in range(n):
        b,S=sections('%s_%02d_00_00'%(m0,i)); P=[X(struct.unpack_from('<3f',b,e+20)) for e in S['POINT_PARAM_ST']]
        for e in S['PARTS_PARAM_ST']:
            q,t=struct.unpack_from('<QI',b,e)
            if t!=2: continue
            o1,o2=struct.unpack_from('<QQ',b,e+0x68); d=struct.unpack_from('<12i',b,e+o2); mp=[x for x in struct.unpack_from('<8h',b,e+o2+32) if x>=0]; ent=struct.unpack_from('<i',b,e+o1)[0]; kind=d[5]&255; name=nm(b,e,q); at=X(struct.unpack_from('<3f',b,e+0x20))
            if not mp or not any(mp): continue
            ch=CH.get(d[6]) if d[6]>0 else None; th=TH.get(ch['npcPlayerThinkId'] if ch else NP.get(d[3],{}).get('aiThinkId'),{})
            if kind==5 and name[:5] in('c0000','c2005','c2070','c2090','c7110','c7130','c7230'): print('  left out',w,i,name,ent,'%.1f m'%(math.dist(at,P[mp[0]])/100)); continue
            out.append('%s %.0f %.0f %.0f %d %s %s'%(w,*at,kind,'-' if th.get('disablePathMove') else '+',' '.join('%.0f %.0f %.0f'%P[x] for x in mp))); print(w,i,name,ent,'kind',kind,'points',len(mp),'by itself' if not th.get('disablePathMove') else 'only when asked')
open(O+'route.txt','w',newline='\n').write('\n'.join(out)+'\n'); print(len(out),'routes')
