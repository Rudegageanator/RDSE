import sys,os,re,glob,struct
R='E:/DemonsSouls/source/nexus_ue/'; W='E:/DemonsSouls/data/other/scripts/worlds/'; D=R+'NexusUE/Content/Ds/Data/'
WORLD={'m02':('Boletaria',),'m03':('Storms',),'m04':('Latria',),'m05':('Valley',),'m06':('Stonefang',),'m08':('Tutorial','TutorialDragon'),'m01':('Nexus',)}
AIR=re.compile(r'^(m06_fallingdust_.*|rocks_small_falling_with_impacts.*|lavasmoke001|crow_swarm|crows_swarm|souls_executioner_pit_01|flock_of_souls_01|sharp_grass01|water_dripping_very_tall02_scale|blood_waterfall_large0\d_detail|adjudicator_ground_blood_persist)$')
def one(f):
    H=os.path.dirname(os.path.abspath(__file__))
    for q in(H,os.path.join(H,'..','out'),os.path.join(H,'..','tools')):
        if q not in sys.path: sys.path.append(q)
    import lt_dump as L; L.CUT=300; o=[]
    try: T=L.B.tree(f)
    except Exception: return o
    N=getattr(T,'nodes',T); G={}
    for x in N:
        G[x.g]=x
        for c in x.c: G[c.g]=x
    hit=set()
    for x in N:
        for c in x.c:
            try:
                for part,ev,g,m,pay in c.links():
                    t=G.get(g)
                    if t is not None and t.i!=x.i: hit.add(t.i)
            except Exception: pass
    if os.path.basename(f)=='m06_02_sec02_main.cgpr':
        def fnv(t):
            h=0x811c9dc5
            for q in t.encode(): h=((h^q)*0x01000193)&0xffffffff
            return h
        M={fnv(('vfx_dragongod_punch_%d%s'%(i,r)).upper()):(k,t) for i,(k,t) in enumerate(((3000,2.633),(3010,2.6),(3020,2.6),(3030,2.667)),1) for r in('','_recoil')}
        for x in N:
            for c in x.c:
                try: l=list(c.links())
                except Exception: continue
                for part,ev,g,m,pay in l:
                    y=G.get(g)
                    if ev not in M or y is None: continue
                    for q in y.c:
                        e=re.search(rb'([A-Za-z0-9_]{3,90})\.cprt',q.b[q.o:q.e])
                        if e: t=L.B.xform(y)[0]; o.append('C %s '+e[1].decode().lower()+' %.0f %.0f %.0f '%(t[9]*100,t[11]*100,t[10]*100)+' '.join('%.3g'%(z+0.) for z in(t[0],t[2],t[1],t[6],t[8],t[7]))+' c6050 %d %g'%M[ev])
    kind={}
    def comps(x):
        if x.i not in kind: kind[x.i]={L.comp(c)[1] for c in x.c}
        return kind[x.i]
    for x in N:
        for c in x.c:
            b=c.b[c.o:c.e]
            if b'.cprt' not in b or L.comp(c)[1]!='Basic': continue
            m=re.search(rb'([A-Za-z0-9_]{3,90})\.cprt',b); n=m[1].decode().lower() if m else ''
            if not n: continue
            q=x; trig=False; brk=False
            while q is not None:
                trig=trig or q.i in hit; brk=brk or 'Destructible' in comps(q); p=getattr(q,'p',None); q=N[p] if isinstance(p,int) and p>0 else None
            if brk and 'burn_controller' not in n: k='B'
            elif not trig and not brk and AIR.match(n): k='A'
            else: continue
            t=L.B.xform(x)[0]; v=[t[9]*100,t[11]*100,t[10]*100,t[0],t[2],t[1],t[6],t[8],t[7]]; o.append(k+' %s '+n+' %.0f %.0f %.0f '%tuple(v[:3])+' '.join('%.3g'%(q+0.) for q in v[3:]))
    return [os.path.basename(f)[:3]]+o
def air(f):
    b=open(f,'rb').read(); o=[]
    if struct.pack('<I',0x304b2eaa) not in b and struct.pack('<I',0x2f4b2d17) not in b: return [os.path.basename(f)[:3]]
    H=os.path.dirname(os.path.abspath(__file__))
    for q in(H,os.path.join(H,'..','out'),os.path.join(H,'..','tools')):
        if q not in sys.path: sys.path.append(q)
    import lt_dump as L; L.CUT=20000
    try: T=L.B.tree(f)
    except Exception: return [os.path.basename(f)[:3]]
    for x in T:
        for c in x.c:
            a=L.comp(c)
            if a[0]!='RenderSetting': continue
            S=a[2].get('#cf0a6147') or a[2].get('Settings') or {}; Q=S.get('#8ed4b6eb') or {}
            if not Q.get('EnableOverride'): continue
            t,z=L.B.xform(x); e=[S.get(k) or 0. for k in('#2c16105b','#2b160ec8','#2e161381')]; v=lambda i:'%.4g %.4g %.4g'%(t[i],t[i+2],t[i+1])
            for n,k in enumerate(('#304b2eaa','#2f4b2d17')):
                if Q.get(k,[1.])[0]<.5: o.append('W %s '+'slot%d %.0f %.0f %.0f '%(n,t[9]*100,t[11]*100,t[10]*100)+' '.join(map(v,(0,3,6)))+' %.0f %.0f %.0f'%tuple(abs(q)*100 for q in z)+' %.0f %.0f %.0f'%tuple(q*100 for q in e))
    return [os.path.basename(f)[:3]]+o
def main():
    import ds_fx as F, collections
    L=sorted(f.replace('\\','/') for f in glob.glob(W+'*/*/_cmn/*.cgpr') if not re.search('legacy_instances|everywhere|testroom|cutscene',f)); O=set(); C=collections.Counter()
    A=sorted({f.replace('\\','/') for q in('*/*/_cmn/*.cgpr','*/_cmn/*everywhere.cgpr','*/*/*/_cmn/*everywhere.cgpr') for f in glob.glob(W+q) if not re.search('legacy_instances|testroom|cutscene',f)})
    for r in list(F.pool(one,L,'rooms'))+list(F.pool(air,A,'air')):
        if not r or r[0] not in WORLD: continue
        for l in r[1:]:
            for w in WORLD[r[0]]:
                if l[0]=='A' and w in('Nexus','TutorialDragon'): continue
                O.add(l.replace('%s',w,1)); C[l[0],w]+=1
    os.makedirs(D,exist_ok=True); open(D+'fxplaces.txt','w',encoding='utf8',newline='\n').write('\n'.join(sorted(O))+'\n'); print('places',dict(C)); assert sum(v for k,v in C.items() if k[0]=='B')>4000 and sum(v for k,v in C.items() if k[0]=='A')>60 and sum(v for k,v in C.items() if k[0]=='C')>20 and C['W','Storms']>0 and C['W','Valley']>0,'the places of the effects are missing'
if __name__=='__main__':
    H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H,os.path.join(H,'..','tools')]; import ds_places; ds_places.main()
