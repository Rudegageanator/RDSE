import sys,json,itertools,collections
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out'); import msbhits as M
R='E:/DemonsSouls/source/nexus_ue/'; G=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['maps']
W={'Tutorial':['m08_00','m08_01'],'Boletaria':['m02_00','m02_01','m02_02','m02_03']}
AX=[(p,s) for p in itertools.permutations(range(3)) for s in itertools.product((100,-100),repeat=3)]
L=[]
for w,ms in W.items():
    if w not in G: continue
    E=G[w]['enemies']; by=collections.defaultdict(list)
    for i,e in enumerate(E): by[e['n']].append(i)
    B={}; own=collections.Counter()
    for m in ms:
        try: P=[p for p in M.parts(m) if p['t']==2 and p['n'] in by]
        except FileNotFoundError: print(w,m,'no map file'); continue
        best=(0,)
        for ax,sg in AX:
            C=collections.Counter()
            for p in P:
                q=[p['pos'][ax[k]]*sg[k] for k in range(3)]
                for i in by[p['n']]: C[tuple(round((E[i]['pos'][k]-q[k])/40) for k in range(3))]+=1
            if C and C.most_common(1)[0][1]>best[0]: best=(C.most_common(1)[0][1],ax,sg,C.most_common(1)[0][0])
        if best[0]<2: print(w,m,'not matched'); continue
        n,ax,sg,of=best; k0=int(m[4:6])
        for p in P:
            q=[p['pos'][ax[k]]*sg[k]+of[k]*40 for k in range(3)]
            for i in by[p['n']]:
                if all(abs(E[i]['pos'][k]-q[k])<90 for k in range(3)): B[i]=k0; own[k0]+=1
        print('%-10s %s: %3d creatures in the file, %3d of them found by place (axes %s, offset %s m)'%(w,m,len(P),sum(1 for i in B if B[i]==k0),''.join('xyz'[a] for a in ax),[round(x*.4) for x in of]))
    print(w,len(E),'creatures, block known for',len(B),dict(own)); L+=['%s %d %d %d %d'%(w,*[round(x) for x in E[i]['pos']],b) for i,b in sorted(B.items())]
open(sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/blocks.txt','w',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'lines')
