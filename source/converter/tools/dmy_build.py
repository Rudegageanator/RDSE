import json,struct,os,sys,numpy as np; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import flver_dmy
R='E:/DemonsSouls/source/nexus_ue/'; O=R+'NexusUE/Content/Ds/Data/'; G=json.load(open(O+'game.json',encoding='utf8'))
def rest(c):
    p=R+'export_bol/enemy/%s/%s_moves.glb'%(c,c)
    if not os.path.exists(p): return None
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); N=j['nodes']; par={k:i for i,x in enumerate(N) for k in x.get('children',[])}; s=j['skins'][0]; a=j['accessors'][s['inverseBindMatrices']]; v=j['bufferViews'][a['bufferView']]
    M=np.frombuffer(b,'<f4',a['count']*16,20+n+8+v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,4,4).transpose(0,2,1); return {N[k]['name'].lower():np.linalg.inv(m)[:3,3] for k,m in zip(s['joints'],M)}
D={}
for c in sorted({e['n'][:5] for m in G['maps'].values() for e in m['enemies']}-{'c0000'}):
    r=rest(c)
    if r is None: print(c,'no body'); continue
    d,old=flver_dmy.load(c); used={b.lower():old[b] for _,_,b,_ in d if b}; f=[(b,(r[b]-p).round(2).tolist()) for b,p in used.items() if b in r]; worst=max(f,key=lambda x:np.abs(x[1]).max()) if f else None
    D[c]={}; miss=set()
    for i,_,b,p in d:
        if i>=200 or not b: continue
        q=b.lower().replace(c+' ','').replace(' ','_'); q=q if q in r else b.lower()
        if q not in r: miss.add(b); continue
        D[c][i]=[q,round(-float(p[0])*100,1),round(float(p[2])*100,1),round(float(p[1])*100,1)]
    print(c,len(D[c]),'worst offset',worst,'missing',miss, 'R_hand',(r.get('r_hand'),old.get('R_Hand')))
if len(sys.argv)>1:
    t=open(R+'tools/game_build.py',encoding='utf8').read(); t=t[:t.index("G={'classes'")]; g={'__file__':R+'tools/game_build.py'}; exec(t,g); A=g['I']('AtkParam_Npc')
    k=next(iter(A.values())); print([x for x in k if x.startswith('hit')])
    for i,a in G['atk'].items():
        q=A.get(int(i)); 
        if q: a['h']=[[q['hit%d_Radius'%n],q['hit%d_DmyPoly1'%n],q['hit%d_DmyPoly2'%n]] for n in range(4) if q['hit%d_Radius'%n]>0 and q['hit%d_DmyPoly1'%n]>=0]
    json.dump(G,open(O+'game.json','w',encoding='utf-8'),ensure_ascii=False,separators=(',',':')); json.dump(D,open(O+'dmy.json','w')); print(sorted({len(a.get('h',[])) for a in G['atk'].values()}),G['atk']['103000'])
for n in sorted({(x['var'],x['nm']) for x in G['npc'].values()}): 
    print(n,[(k,G['atk'].get(str(v[0]),{}).get('rad'),G['atk'].get(str(v[0]),{}).get('d1'),G['atk'].get(str(v[0]),{}).get('d2')) for k,v in G['nbeh'][str(n[0])].items() if v[2]==0][:12])
