import sys,os,json,struct; T=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,T)
from map_data import sections,nm
O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/gen.json'
NM=json.load(open(os.path.join(T,'lv_names.json'))); NM.update({'m02_00':'Boletaria','m01_00':'Nexus','m08_00':'Tutorial','m08_01':'Tutorial'})
X=lambda p:[round(-p[0]*100,1),round(p[2]*100,1),round(p[1]*100,1)]; Y=lambda a:round((a-90+180)%360-180,1)
out={}; n=0
for lv,key in sorted(NM.items()):
    b,S=sections(lv+'_00_00'); E=S.get('EVENT_PARAM_ST',[])
    if not any(struct.unpack_from('<QIII',b,e)[2]==5 for e in E): continue
    P=[]
    for e in S['PARTS_PARAM_ST']:
        q,t=struct.unpack_from('<QI',b,e); o1=struct.unpack_from('<Q',b,e+0x68)[0]; P.append((nm(b,e,q),t,struct.unpack_from('<i',b,e+o1)[0]))
    Q=[]
    for e in S['POINT_PARAM_ST']:
        q=struct.unpack_from('<Q',b,e)[0]; v=struct.unpack_from('<6f',b,e+20); Q.append((nm(b,e,q),X(v)+[Y(v[4])]))
    for e in E:
        h=struct.unpack_from('<QIII',b,e)
        if h[2]!=5: continue
        o=struct.unpack_from('<QQ',b,e+0x18); ent=struct.unpack_from('<i',b,e+o[0]+8)[0]; d=e+o[1]
        mx,kind,lim,g0,g1=struct.unpack_from('<BBhhh',b,d); t0,t1=struct.unpack_from('<2f',b,d+8); init=b[d+16]
        pts=[i for i in struct.unpack_from('<4i',b,d+20) if 0<=i<len(Q)]; parts=[i for i in struct.unpack_from('<32i',b,d+36) if 0<=i<len(P)]
        assert all(P[i][1]==2 for i in parts),(lv,ent)
        out.setdefault(key,[]).append(dict(id=ent,name=nm(b,e,h[0]),max=mx,kind=kind,limit=lim,min=g0,maxw=g1,t0=round(t0,3),t1=round(t1,3),init=init,
            points=[Q[i][1] for i in pts],parts=[P[i][2] for i in parts],models=sorted({P[i][0][:5] for i in parts}))); n+=1
json.dump(out,open(O,'w',encoding='utf-8',newline='\n'),ensure_ascii=False,indent=0)
print('gen.json',n,'generators',{k:len(v) for k,v in out.items()})
for k,v in out.items():
    for g in v: print(' ',k,g['id'],g['models'],'max',g['max'],'kind',g['kind'],'limit',g['limit'],'wave',g['min'],g['maxw'],'every',g['t0'],g['t1'],'start',g['init'],'points',len(g['points']),'parts',g['parts'])
