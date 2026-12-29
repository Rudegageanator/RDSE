import sys,os,re,glob,json,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out')
import lamp_time as LT, ev_end as EE
D=LT.D; L=LT.L; M=LT.M
part={os.path.basename(p)[:-5]:p for p in glob.glob('E:/DemonsSouls/data/other/particles/**/*.cgpr',recursive=True)}
AS=json.load(open(R+'export_void/spells.json',encoding='utf8'))['calledAs']
def frames():
    import clip_frames as F; t=open(R+'tools/clip_frames.py',encoding='utf8').read(); t=t[t.index('def frames(c):'):t.index('@functools.lru_cache(64)')]
    for a,b in(("m=re.match(r'^a(\\d\\d)_(\\d{4})$|^bp(\\d\\d)_(\\d{4})',cl)","m=1"),("if not m: continue","pass"),("key=int(m[1] or m[3])*10000+int(m[2] or m[4])","key=cl")): assert t.count(a)==1,a; t=t.replace(a,b)
    g=dict(F.__dict__); exec(t,g); O=g['frames']('knight')
    w,_,Mv=F.CE.events('c0000_main')
    for (cl,st),v in Mv.items():
        for ti,en,As,z in v:
            f=next((x[0] for x in As if x[0].endswith(('.cprt','.cgpr'))),None); q=next((w.ob(o)[1] for o in z['objects'] if w.o[o][0]=='58d3eedc'),None)
            if not f or q is None: continue
            bn=F.SB.st(q.get('f4ea7e49',b'')) or ''; of,tu=F.vec(q.get('f7d9ae0f')),F.vec(q.get('24cc5387')); body=bn.lower() in('','0','root','bone_root'); i=None if body else F.joint('knight',bn)
            O[cl].append(dict(t=ti,fx=f.split('/')[-1].rsplit('.',1)[0],by='file',at=bn,mask=struct.unpack('<I',q['8338ab8d'])[0] if len(q.get('8338ab8d',b''))==4 else 63,note='',joint=None if body else F.skel('knight')[0]['name'][i] if i is not None else None,L=F.mat(F.rot(tu or (0,0,0)),of or (0,0,0)) if body or i is not None else None))
    return F,O
def msgs(p):
    T=L.B.tree(p); G={}; off={}; stop=[]
    for x in T:
        G[x.g]=x.i
        for c in x.c: G[c.g]=x.i
    for x in T:
        for c in x.c:
            for _,ev,g,a9,m,_,pl in D.LR.raw(c):
                if L.nm(ev)!='#a606db74' or g not in G: continue
                t=struct.unpack('<f',a9[:4])[0]
                if L.nm(m)=='#533747ff': off[G[g]]=t
                elif L.nm(m)=='#aec95899' and t>0: stop.append(t)
    return off,min(stop) if stop else 0
def pre(n):
    for x,s in AS.get(n) or [['cgpr',n]]:
        if x=='cgpr' and s in part: return s
    return n if n in part and n not in AS else None
at=lambda K,t:K[0][1] if t<=K[0][0] else K[-1][1] if t>=K[-1][0] else next(a[1]+(b[1]-a[1])*(t-a[0])/max(1e-6,b[0]-a[0]) for a,b in zip(K,K[1:]) if t<b[0])
def tail(K): return ' %d '%len(K)+' '.join('%.4g %.4g'%k for k in K)
def lampkeys(n,old,cut):
    p=part[pre(n)]; P=D.Pre(p); M['VARS'].clear(); M['VARS'].update(P.vars); on,end=LT.told(p); off,_=msgs(p); r=[]
    for x in P.T:
        for c in x[6]:
            if c[0]!='Light': continue
            i=x[0]; ev=c[2].get('#fda8fc66') or {}; s=LT.line((0,0,0),c[2],on.get(i),end.get(i)); w=s.split() if s else None
            col=M['colour'](ev.get('ColorEvaluator')) or ((c[2].get('#fd4b7b3d') or {}).get('Color') or [1,1,1])[:3]
            if any(abs(float(a)-b)>.002 for a,b in zip(old[5:8],col)): continue
            if w and int(w[10])>1: K=[(float(w[11+2*k]),float(w[12+2*k])) for k in range(int(w[10]))]
            elif on.get(i) and on[i][0]:
                C=on[i][0]; top=max(abs(k[1]) for k in C) or 1; K=[(round(t,4),0 if abs(D.at(C,t))<2e-4*top else D.at(C,t)) for t in sorted({round(t,4) for t in D.times(C,.02*top)})]
                if end.get(i): K=[k for k in K if k[0]<end[i]]+[(end[i],0)]
            else: K=[]
            fade=ev.get('#092c576f') or .05; go=[t for t in (off.get(i),cut) if t]
            if go and not K: K=[(0,1)]
            if not K: continue
            if go:
                g=min(go); ts=sorted({k[0] for k in K if k[0]<g+fade}|{g,g+fade}); K=[(t,at(K,t)*(1 if t<=g else max(0,1-(t-g)/fade))) for t in ts]
            elif K[-1][1]>0 and int(old[10])>2 and float(old[-1])==0: g,z=float(old[-4]),float(old[-2]); K=[k for k in K if k[0]<g]+[(g,at(K,g)),(z,0)]; print('  end kept from the old line',n,g,z)
            elif K[-1][1]>0: K.append((1e6,K[-1][1]))
            r.append((w,K))
    return r
def main(who,show):
    S=R+'out/next/%s/src/Content/Ds/Data/'%who; J=json.load(open(S+'spells.json',encoding='utf8')); own=set(J['own']); IX=collections.defaultdict(list); n=collections.Counter()
    import kits_of as Q
    for k,s,t,ln,ty,life,a,en in EE.ends('c0000_main'):
        if ty is None: continue
        for x in a:
            f=x[0].split('/')[-1]; IX[re.sub(r'\.(cgpr|cprt)$','',f).split(' ')[0]].append((k,t,ln,ty,life,f.endswith('.cgpr')))
    cuts=collections.defaultdict(set); F,FR=frames(); num=lambda v:round(float(v),4)+0.
    for sp in J['spell'].values():
        me=re.sub(r'[^a-z]','',sp['n'].lower())
        for h in 'RL':
            for q in sp[h]:
                for e in q['fx']:
                    del e[5:]; b=re.sub('_prefab$','',e[2]); c=[z for z in IX.get(b,()) if abs(z[1]-e[0])<.004 and abs(z[2]-e[1])<.004 and 'ladder' not in z[0]]; c=[z for z in c if me in z[0]] or c; c=[z for z in c if '_%sh'%h.lower() in z[0]] or [z for z in c if '_%sh'%'RL'[h=='R'].lower() not in z[0]] or c
                    while len(e)<5: e.append('')
                    if not c: e+=[0 if e[2] in own else 1,0]; n['no event of a clip: '+('own end' if e[2] in own else 'stopped')]+=1; continue
                    _,t,ln,ty,life,cg=sorted(c,key=lambda z:z[0])[0]; du=life.get('Duration',-1); mi=life.get('MinimumLifetime',0); lp=0
                    if ty==0:
                        mx=life.get('MaxLifeTime',-1); st=[x for x in (du if du>0 else 0, mx if mx>0 else 0, msgs(part[b])[1] if cg and b in part else 0) if x]; lp=min(st) if st else 0
                        if not lp:
                            q_=Q.loops(e[2])
                            if any(x[0]!='lamp' for x in q_): lp=Q.last(e[2]) or max(e[1],.1); print('  ASSUMED end of',e[2],lp)
                    elif ty==1 and mi and mi>ln: ty=0; lp=mi
                    elif ty==1 and 0<du<e[1]: e[1]=round(du,3)
                    e+=[ty,round(lp,3)]; ds=[d for cl in sorted({z[0] for z in c}) for d in FR.get(cl,()) if abs(d['t']-t)<.0021 and d['fx'].split(' ')[0]==b and d['L'] is not None and d['by']!='point']
                    d=next((d for d in ds if (d['at'] or '').lower()==(e[3] or '').lower()),None) or (ds[0] if len(ds)==1 else next((d for d in ds if h.lower()+'_' in (d['at'] or '')),None))
                    if d:
                        if (d['at'] or '').lower()!=e[3].lower() and not(e[3] in('','root') and not d['joint']): print('  other body point:',sp['n'],h,e[0],e[2],e[3] or '-','->',d['at'])
                        Pl,Tu=F.port(d['L']); e+=[d['joint'] or '-']+[num(x) for x in Pl]+[num(x) for x in Tu]+[0 if d['mask']&56 else 1]; n['placed']+=1
                        if max(abs(x) for x in Pl)>1 or abs(Tu[3])<.999: n['of these off the bone or turned']+=1
                        if show and h=='R': print('  at',sp['n'],round(e[0],3),e[2],e[-9:])
                    else: n['no frame']+=1; print('  no frame:',sp['n'],h,e[0],e[2],e[3],[x['at'] for x in ds])
                    n[('free','stopped','deleted')[ty]+(' with a life' if lp else '')]+=1
                    cuts[e[2]].add(round(e[1],3) if ty==1 else None)
    out=json.dumps(J,ensure_ascii=False,separators=(',',':'))
    X=open(S+'fxg_magic.txt',encoding='utf8',newline='').read().split('\n'); cur=None
    for i,l in enumerate(X):
        w=l.split()
        if w[:1]==['K']: cur=w[1]
        elif w[:1]==['C']: cur=None
        if w[:1]!=['L'] or not cur or not pre(cur): continue
        c=cuts.get(cur,set()); r=lampkeys(cur,w,next(iter(c)) if len(c)==1 and None not in c else None); r=[z for z in r if len(z[1])>1]
        if len(r)!=1: n['lamp left as it is']+=1; continue
        X[i]=' '.join(w[:10])+tail(r[0][1]); n['lamp of a spell with its own time']+=X[i]!=l
        if show and X[i]!=l: print(cur,'\n   ',l[:150],'\n   ',X[i][:260])
    Y=open(S+'fxg.txt',encoding='utf8',newline='').read().split('\n'); cur=None
    for i,l in enumerate(Y):
        w=l.split()
        if w[:1]==['K']: cur=w[1]
        elif w[:1]==['C']: cur=None
        if w[:1]!=['L'] or not cur or w[10]!='0' or cur not in part or cur.startswith(('loot_','sparkly_')): continue
        r=[z for z in lampkeys(cur,w,None) if len(z[1])>1]
        if len(r)!=1: continue
        if not r[0][0]: n['lamp of a hit left']+=1; print('  no brightness of its own:',cur); continue
        a=r[0][0]; Y[i]=' '.join(w[:4]+a[4:9]+w[9:10])+tail(r[0][1]); n['lamp of a hit with its own numbers']+=1
        if show: print(cur,'\n   ',l,'\n   ',Y[i][:200])
    print(dict(n))
    if not show: open(S+'spells.json','w',encoding='utf8',newline='\n').write(out); open(S+'fxg_magic.txt','w',encoding='utf8',newline='').write('\n'.join(X))
    if not show and 'hits' in sys.argv[2:]: open(S+'fxg.txt','w',encoding='utf8',newline='').write('\n'.join(Y))
if __name__=='__main__': main(sys.argv[1],'show' in sys.argv[2:])
