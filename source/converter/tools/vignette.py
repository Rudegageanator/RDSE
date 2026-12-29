import json,glob,re,sys
R='E:/DemonsSouls/source/nexus_ue/'; W={'m08_00':'Tutorial','m08_01':'Tutorial','m08_02':'TutorialDragon','m02_00':'Boletaria','m02_01':'Boletaria','m02_02':'Boletaria','m02_03':'Boletaria'}
for a,b in (('m03','Storms'),('m04','Latria'),('m05','Valley'),('m06','Stonefang')):
    for i in range(4): W['%s_%02d'%(a,i)]=b
KEEP={'Storms':['V 1000 1000 -40500 10700 6000 6400 2400 1 0 0 0 1 0 800 800 800 | vi 0']}
X={}
for p in ['light.json']+sorted(q.replace('\\','/').split('/')[-1] for q in glob.glob(R+'export_light/light_*.json')):
    D=json.load(open(R+'export_light/'+p,encoding='utf8')); L=D.get('levels') if isinstance(D,dict) else None
    for k,v in (L or {}).items(): X.setdefault(k,v)
for w in sorted(set(W.values())):
    p=R+'NexusUE/Content/Ds/Data/look_%s.txt'%w; t=open(p,encoding='utf8',newline='').read(); nl='\r\n' if '\r\n' in t else '\n'; L=t.split(nl); was=list(L)
    L=[re.sub(r' \| (vs|ve|vk|vi) [^|]*?(?= \||$)','',re.sub(r'(?<! )\| part ',' | part ',l)).rstrip() if l.startswith('V ') else l for l in L if not l.startswith('V 1000 ')]; n=0
    for lv,D in X.items():
        if W.get(lv)!=w: continue
        for r in D.get('render_volumes',[]):
            v=r['settings'].get('VignetteProperties')
            if not v or not v.get('EnableOverride') or not r.get('used_in_play',True): continue
            hit=[i for i,l in enumerate(L) if l.startswith('V ') and all(abs(float(a)-b)<=max(1,abs(b)*1e-4) for a,b in zip(l.split()[2:8],r['center_cm']+r['size_cm']))]; assert len(hit)>=1,(lv,r['name'],r['center_cm'])
            for i in hit[:1]:
                add=' | vs %g | ve %g | vk %g | vi %g'%(v.get('FadeStart',.2),v.get('FadeEnd',.6),v.get('Scale',.7),v.get('Intensity',1.)); q=L[i].split(' | part '); L[i]=q[0]+add+(' | part '+q[1] if len(q)>1 else ''); n+=1; print(w,lv,r['name'],len(hit),'->',add)
    for k in KEEP.get(w,[]): j=min(i for i,l in enumerate(L) if l.startswith('V ')); L.insert(j,k); print(w,'kept as approved:',k)
    ch=sum(a!=b for a,b in zip(L,was))+abs(len(L)-len(was)); print(w,n,'volumes,',ch,'rows differ')
    if ch and '--live' in sys.argv: open(p,'w',encoding='utf8',newline='').write(nl.join(L))
