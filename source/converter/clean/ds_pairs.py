import sys,os,re,glob,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; OUT=R+'NexusUE/Content/Clean/'; AN='E:/DemonsSouls/data/animations/characters/'
for q in(R+'tools',R+'clean'):
    if q not in sys.path: sys.path.append(q)
import numpy as np
KEY=re.compile(r'bp(\d\d)_(3201|4201|3400|4400|2020|2021|2420|2421|2601|2606|2201|2206|6010|6011)(_|$)')
BY={2021:3201,2206:3201,6011:3201,2421:4201,2606:4201,2020:3400,2201:3400,6010:3400,2420:4400,2601:4400}
MINE=(3201,4201,3400,4400)
def clips(folder):
    L={}; me=folder.startswith('c0000')
    for f in sorted(glob.glob(AN+folder+('/animation/a??/_cmn/bp??_*.cani' if me else '/animation/_cmn/bp??_*.cani'))):
        f=f.replace('\\','/'); m=KEY.match(os.path.basename(f)[:-5])
        if m and int(m[1]) and (me or int(m[2]) not in MINE+(6010,6011)): L.setdefault(int(m[1])*10000+int(m[2]),f)
    return L
def start(sk,a):
    t=a['trans'][0,0]; t=np.where(np.isfinite(t),t,sk.t[0]); q=a['quat'][0,0]; n=np.linalg.norm(q); q=q/n if abs(n-1)<.01 else sk.q[0]
    f=2*np.array([q[0]*q[2]+q[1]*q[3],0,.5-q[0]*q[0]-q[1]*q[1]]); return t,float(np.arctan2(f[0],f[2]))
def level(sk,a):
    import cani
    t0,y=start(sk,a); t=np.where(np.isfinite(a['trans'][:,0]),a['trans'][:,0],sk.t[0])-[t0[0],0,t0[2]]; c,s=np.cos(-y),np.sin(-y); T=a['trans'].copy(); Q=a['quat'].copy()
    T[:,0]=np.stack([c*t[:,0]+s*t[:,2],t[:,1],-s*t[:,0]+c*t[:,2]],-1); b=~(np.abs(np.linalg.norm(Q[:,0],axis=-1)-1)<.01); Q[b,0]=sk.q[0]; r=np.broadcast_to([0,np.sin(-y/2),0,np.cos(y/2)],Q[:,0].shape); Q[:,0]=cani.qmul(r,Q[:,0]); return dict(a,trans=T,quat=Q)
def times(E,name,flag,which=0):
    r=[(e[0],e[0]+float(e[3].get('2d49c7d4',0) or 0)) for e in E if e[1].replace('Flagt','Flag')==flag or e[1].endswith('Type_'+flag)]; return r[which] if r else (-1,-1)
def bones(name,sk):
    b=open(OUT+name+'.dsb','rb').read(1<<20); n=struct.unpack_from('<I',b,4)[0]; o=24; L=[]
    for _ in range(n):
        k=struct.unpack_from('<H',b,o)[0]; x=b[o+2:o+2+k].decode(); o+=2+k+44
        if x!='ds_root' and x in sk.ix: L.append(sk.ix[x])
    return sk.close(L)
def sounds(w,want):
    O=collections.defaultdict(list)
    for i in range(len(w.o)):
        if w.ob(i)[0]!='94f3662a': continue
        r=collections.defaultdict(list); [r[h].append(w.G.get(g)) for h,g in w.ref[i]]; cl=[x for x in r['bd96a5a8'] if x is not None]
        if not cl: continue
        m=re.search(rb'([a-z0-9_]+)\.cani',w.ob(cl[0])[1].get('726eaa19',b'')); k=m[1].decode() if m else ''
        if k not in want: continue
        for x in r['bdb6a3ab']:
            if x is None: continue
            q=w.ob(x)[1].get('04e4e4df',b''); t=struct.unpack('<f',q)[0] if len(q)==4 else 0.
            for h,g in w.ref[x]:
                if h=='d71b3a34':
                    for s,b in w.own(g):
                        z=(round(t,4),s,b or '-')
                        if z not in O[k]: O[k].append(z)
    return O
def one(folder):
    import cani,conv_body as B,caws_events as CE,snd_build as S
    me=folder.startswith('c0000'); who='knight' if me else folder[:5]; L=clips(folder); sk=B.Skel(glob.glob('E:/DemonsSouls/data/models/characters/'+folder+'/_cmn/*.cskl')[0])
    raw={k:cani.load(f) for k,f in L.items()}; at={k:start(sk,a) for k,a in raw.items()}; real=cani.load; B.O=OUT; name={os.path.basename(f)[:-5]:k for k,f in L.items()}; done={f:level(sk,raw[k]) for k,f in L.items()}
    cani.load=lambda f:done.get(f) or real(f); r=B.write(who+'__pairs',sk,[],[('pair_a%02d_%04d'%(k//10000,k%10000),L[k]) for k in sorted(L)],own=bones(who,sk)); cani.load=real
    w,_,E=CE.events(folder); ev=collections.defaultdict(list)
    for (c,st),v in E.items():
        if c in name: ev[name[c]]+=v
    O=[]
    for k in sorted(L):
        e=ev[k]; n=k%10000; ln=(raw[k]['n']-1)/raw[k]['fps']; f=lambda x:'%g %g'%tuple(round(min(v,ln) if v>=0 else v,3) for v in times(e,k,x))
        if n in MINE: O.append('A %d %s %s %s %s %s'%(k,f('NoDamage'),f('StepMoveAnimCancel'),f('AttackAnimCancel'),f('MoveCancel'),f('DisableTurn')))
        else: O.append((who,k,at[k],times(e,k,'ApplyDelayThrowDamage')[0],times(e,k,'IgnoreChrHit')[1],times(e,k,'DeadRagdoll')[0],times(e,k,'Dead')[0],f('MoveCancel'),f('AiComboAttack')))
    s=sounds(w,name); O+=['S %s %d %g %s %s'%(who,name[c],t,x,b) for c in sorted(s) for t,x,b in sorted(s[c])]
    return who,O,{k:v for k,v in at.items() if k%10000 in MINE},r
def main():
    import conv_body as B
    game=os.environ.get('DS_GAME')
    F=['c0000_main']+sorted({os.path.basename(os.path.dirname(os.path.dirname(os.path.dirname(p.replace('\\','/'))))) for p in glob.glob(AN+'c[1-9]???_*/animation/_cmn/bp??_2020_*.cani')}); F=[f for f in F if os.path.exists(OUT+('knight' if f[:5]=='c0000' else f[:5])+'.dsb')]
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(int(os.environ.get('DS_NP') or max(1,min(8,(os.cpu_count() or 4)//2)))) as p: got=list(p.map(one,F))
    mine=got[0][2]; O=[]
    for who,rows,_,r in got:
        for x in rows:
            if isinstance(x,str): O.append(x); continue
            w,k,(t,y),hurt,free,limp,dead,mv,ai=x; b=k//10000*10000+BY[k%10000]; m=mine.get(b)
            if m is None: continue
            O.append('V %s %d %d %.2f %.2f %.1f %g %g %g %g %s %s'%(w,k,b,100*(t[0]-m[0][0]),100*(t[2]-m[0][2]),-np.degrees(y-m[1]),round(hurt,3),round(free,3),round(limp,3),round(dead,3),mv,ai))
        assert r['moves']>20 and not r['faults'],(who,r)
    assert sum(x[0]=='V' for x in O)>300,'too few pairs'
    open(D+'pairs.txt','w',encoding='ascii',newline='\n').write('\n'.join(O)+'\n'); print(len(got),'bodies',sum(r['moves'] for *_,r in got),'moves',round(sum(r['mb'] for *_,r in got),1),'MB; rows',collections.Counter(x[0] for x in O))
if __name__=='__main__': main()
