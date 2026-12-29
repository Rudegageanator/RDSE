import json,glob,os,sys
R='E:/DemonsSouls/source/nexus_ue/'; W={'02':'Boletaria','03':'Storms','04':'Latria','05':'Valley','06':'Stonefang'}
BIT={'ExcludeEnv':1,'ExcludeCharacter':2,'ExcludeEnemy':4,'ExcludeBoss':8}; o=[]; tot=0; lost=[]
A={}
for f in sorted(glob.glob(R+'export_light/lights_*.json')):
    p=os.path.basename(f)[7:-5].lstrip('m'); w=W.get(p[:2]) or ('TutorialDragon' if p=='08_02' else 'Tutorial' if p[:2]=='08' else None)
    if not w: continue
    J=json.load(open(f,encoding='utf8')); L=J if isinstance(J,list) else J.get('lights') or J.get('rows')
    for r in L:
        s=15
        for e in r.get('excludes') or []: s&=~BIT.get(e,0)
        if s!=15: A.setdefault(w,[]).append(dict(n=r['name'].replace(' ','_'),p=r['pos_cm'],R=r['radius_cm'],I=r['candela'],s=s,part=p))
for w,L in A.items():
    live={}
    for l in open(R+'NexusUE/Content/Ds/Data/look_%s.txt'%w,encoding='utf8'):
        if l.startswith('L '): a=l.split(); live.setdefault(a[23],[]).append([float(x) for x in a[6:9]])
    K=[]
    for m in L:
        if any(max(abs(q[i]-m['p'][i]) for i in range(3))<1.5 for q in live.get(m['n'],[])): K.append(m)
        else: lost.append((w,m['part'],m['n'],round(m['I'],2)))
    M=[m for m in K if m['s']]; M.sort(key=lambda m:-m['I']); bad=[]
    near=lambda a,b:sum((a['p'][i]-b['p'][i])**2 for i in range(3))<(a['R']+b['R'])**2
    for i,m in enumerate(M):
        c=[0,0,0]
        for q in M[:i]:
            if q['s']!=m['s'] and near(q,m): c[q['g']]+=min(q['I'],m['I'])
        same=[0,0,0]
        for q in M[:i]:
            if q['s']==m['s'] and near(q,m): same[q['g']]+=1
        m['g']=1 if (c[1],-same[1])<=(c[2],-same[2]) else 2
        if c[m['g']]>0: bad.append((m['part'],m['n'],m['s'],round(m['I']),round(c[m['g']])))
    for m in K: o.append('%s %s %.1f %.1f %.1f %d %d'%(w,m['n'],*m['p'],m['s'],m.get('g',0)))
    print(w,'marked',len(L),'in the port',len(K),'fog only',len(K)-len(M),'groups',[sum(m['g']==g for m in M) for g in(1,2)],'clashes',bad[:12],len(bad))
print('not in the port',len(lost),lost[:30])
open(R+'NexusUE/Content/Ds/Data/lampx.txt','w',newline='\n').write('\n'.join(sorted(set(o)))+'\n'); print(len(set(o)),'rows')
