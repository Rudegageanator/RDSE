import sys,os,re,shutil
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'out'); os.chdir(R+'out')
import lt_dump as L
WORLDS={'Storms':'m03','Latria':'m04','Valley':'m05','Stonefang':'m06'}
FADE=0.5
def lines(wid):
    o=[]; skip=[]
    for p in L.files('worlds/%s_*/**/*.cgpr'%wid):
        try: T=L.B.tree(p)
        except Exception: continue
        for x in T:
            for c in x.c:
                a=L.comp(c)
                if a[0]!='Light' or a[1]!='DirectionalBoxLight': continue
                q=x; off=False; cut=False
                while 1:
                    off|=bool(q.fl&1); cut|=bool(re.match(r'cut_|cam_|cs_',q.n))
                    if q.p<0: break
                    q=T[q.p]
                if off or cut: skip.append((os.path.basename(p),x.n,'off' if off else 'cutscene')); continue
                d=dict(a[2]); d.update(d.get('#cf2f8634',{})); C=(d.get('#fd4b7b3d') or {}).get('Color',[1.,1.,1.,1.])
                t,s=L.B.xform(x); u=lambda i:[t[i],t[i+2],t[i+1]]
                v=[100*q for q in u(9)]+u(0)+u(3)+u(6)+[100*abs(z) for z in s]+C[:3]+[d.get('Brightness',1.),d.get('#462b11a6',FADE),d.get('#472b1339',FADE),d.get('#442b0e80',FADE)]
                o.append('X '+' '.join('%g'%round(float(q),4) for q in v)+' '+x.n.replace(' ','_')+('' if 'GoboTexture' in d else ' -'))
    return sorted(set(o)),skip
for WN in (WORLDS if sys.argv[1]=='all' else [sys.argv[1]]):
    o,skip=lines(WORLDS[WN]); f=R+'NexusUE/Content/Ds/Data/look_%s.txt'%WN; bk=R+'out/bak_fight/look_%s_pre_boxlights.txt'%WN
    os.makedirs(os.path.dirname(bk),exist_ok=True)
    if not os.path.exists(bk): shutil.copyfile(f,bk)
    b=open(f,newline='').read(); nl='\r\n' if '\r\n' in b else '\n'
    b=nl.join(l for l in b.split(nl) if not l.startswith('X ')).rstrip()+nl+(nl.join(o)+nl if o else ''); open(f,'w',newline='').write(b)
    print(WN,'box lights',len(o),'(pattern %d, even %d)'%(sum(not l.endswith(' -') for l in o),sum(l.endswith(' -') for l in o)),'left out',skip)
