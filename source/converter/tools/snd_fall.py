import json,sys
R='E:/DemonsSouls/source/nexus_ue/'; p=sys.argv[1]; D=json.load(open(p,encoding='utf8')); M=json.load(open(R+'export_bol/snd/moves.json',encoding='utf8'))['clips']['player']; S=json.load(open(R+'NexusUE/Content/Ds/Data/snd.json',encoding='utf8'))
nm,bn,K=D['names'],D['bones'],D['m']['knight']; ix={n:i for i,n in enumerate(nm)}; bx={n:i for i,n in enumerate(bn)}; known=set(S['c'])|set(S.get('alias',{})); no=[]
for i in (1510,1520,1770,1780,6020,6030,6041,6042):
    L=M.get('a00_%04d'%i); row=[]
    if not L or str(i) in K: print(i,'no sounds' if not L else 'is there'); continue
    for t,a,b in L:
        if not a.startswith('@') and a not in known: no.append((i,a)); continue
        if a not in ix: ix[a]=len(nm); nm.append(a)
        if b not in bx: bx[b]=len(bn); bn.append(b)
        row+=[t,ix[a],bx[b]]
    if row: K[str(i)]=row; print(i,[(row[k],nm[row[k+1]],bn[row[k+2]]) for k in range(0,len(row),3)])
raw=open(p,encoding='utf8').read(); open(p,'w',encoding='utf8',newline='\n').write(json.dumps(D,separators=(',',':'),ensure_ascii='\\u' in raw)); print('left out, no such sound:',no)
