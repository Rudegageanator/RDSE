import sys,os,re,glob,struct,collections
import gen_delay as D
R=D.R; L=D.L; sys.path[:0]=[R+'out/next/clips2']
src=open(R+'tools/fxg_more.py',encoding='utf8').read(); i=src.index('SETS_=0'); j=src.index('def kit(fx,li,who'); M={'__file__':R+'tools/fxg_more.py','__name__':'more'}; exec(compile(src[:j],'fxg_more','exec'),M)
HOLD='2 0 1 1e+06 1'
def curve_of(pl):
    i=pl.find(bytes.fromhex('6af947d104')); sec=struct.unpack_from('<f',pl,i+5)[0] if i>=0 else None; j=pl.find(bytes.fromhex('a40dd9a6'))
    if j<0: return sec,[]
    z=pl[j+4]; o=j+5
    if z&0x80: z=(z&0x7f)|(pl[o]<<7); o+=1
    b=pl[o:o+z]; n,=struct.unpack_from('<I',b,3) if len(b)>=7 else (0,)
    if not n or len(b)!=7+24*n: return sec,[]
    K=[struct.unpack_from('<6f',b,7+24*k) for k in range(n)]; return sec,[(k[0],k[1],k[3]/k[2] if abs(k[2])>1e-4 else 0.,k[5]/k[4] if abs(k[4])>1e-4 else 0.) for k in K]
def told(p):
    T=L.B.tree(p); G={}; on={}; end={}
    for x in T:
        G[x.g]=x.i
        for c in x.c: G[c.g]=x.i
    for x in T:
        for c in x.c:
            if L.comp(c)[1]!='BaseGameProperties': continue
            for part,ev,g,a9,m,_,pl in D.LR.raw(c):
                if L.nm(ev)!='#a606db74' or g not in G: continue
                d=struct.unpack('<f',a9[:4])[0]
                if L.nm(m)=='#de11e23b': on[G[g]]=(curve_of(pl)[1],d)
                elif L.nm(m)=='DELETE': end[G[g]]=d
    return on,end
def lamps(P,root,on={},end={}):
    r=[]
    for n in D._below(P,root):
        for c in P.T[n][6]:
            if c[0]!='Light': continue
            r.append((n,c[2]))
    return r
def line(o,l,on,end):
    s=M['lamp'](o,l)
    if not s: return None
    w=s.split(); n=int(w[10]); K=[(float(w[11+2*i]),float(w[12+2*i])) for i in range(n)]; ev=l.get('#fda8fc66') or {}; cv=ev.get('#897341ee')
    C=on[0] if on and on[0] else D.key6(cv.get('#a6d90da4')) if ev.get('#91c6a00c')==1 and isinstance(cv,dict) else []
    lin=lambda K,t:K[0][1] if t<=K[0][0] else K[-1][1] if t>=K[-1][0] else next(a[1]+(b[1]-a[1])*(t-a[0])/max(1e-6,b[0]-a[0]) for a,b in zip(K,K[1:]) if t<b[0])
    if C:
        top=max(abs(k[1]) for k in C) or 1; ts=sorted({round(t,4) for t in D.times(C,.02*top)}|{t for t,_ in K}); K=[(t,(0 if abs(D.at(C,t))<2e-4*top else D.at(C,t))*(lin(K,t) if n else 1)) for t in ts]
    if end:
        K=K or [(0,1)]; v=lin(K,end); K=[k for k in K if k[0]<end]+([(end,v),(end+.001,0)] if v else [(end,0)] if K[-1][0]>end else []) if K[-1][0]>=end or v else K
    if len(K)==1: K=[]
    return ' '.join(w[:10])+' %d '%len(K)+' '.join('%.4g %.4g'%k for k in K)
def places(P,on,end):
    r=[]
    def walk(i,Mx):
        x=P.T[i]; o=None
        for c in x[6]:
            if c[1]=='BaseGameProperties':
                for v in c[2].values():
                    if isinstance(v,dict) and 'Transform' in v: o=M['floats'](v['Transform'])
        o=o or [1,0,0,0,1,0,0,0,1,0,0,0]; np=M['np']; N=(Mx[0]@np.array(o[:9],float).reshape(3,3).T,Mx[0]@np.array(o[9:],float)+Mx[1])
        for c in x[6]:
            if c[0]=='Light':
                s=line(N[1],c[2],on.get(i),end.get(i))
                if s: r.append(s)
        for j in P.kids[i]:
            if j not in P.zero: walk(j,N)
    np=M['np']
    for x in P.T:
        if x[3] is None or x[3]<0: walk(x[0],(np.eye(3),np.zeros(3)))
    return r
def fade():
    F={}
    for l in open(R+'NexusUE/Content/Ds/Data/bossfade.txt',encoding='utf8'):
        w=l.split()
        if len(w)<7: continue
        q=5; Ks=[]
        for _ in range(2):
            n=int(w[q]); q+=1; Ks.append([tuple(float(v) for v in w[q+4*k:q+4*k+2]) for k in range(n)]); q+=4*n
        F[w[0]]=Ks[1]
    def when(c,rad):
        K=F.get(c)
        if not K: return None
        for a,b in zip(K,K[1:]):
            if a[1]<=rad<=b[1]: return a[0]+(b[0]-a[0])*(rad-a[1])/(b[1]-a[1])
        return None
    return when
def fades(e):
    if isinstance(e,dict):
        if e.get('_t')=='#92a21dc1' and isinstance(e.get('Input'),dict) and e['Input'].get('Name')=='fade_radius': return D.key6(e.get('#a6d90da4'))[0][0]
        for v in e.values():
            r=fades(v)
            if r is not None: return r
    return None
def driven(e):
    if isinstance(e,dict):
        if e.get('_t')=='#92a21dc1' and isinstance(e.get('Input'),dict) and e['Input'].get('_t') in('#4b3181f7','#2e49d23c'): return {'_t':'#1f865589','Value':1.0}
        return {k:driven(v) for k,v in e.items()}
    return e
ALSO={'c3131_bugbear_death_explosion_v03':'c3131_bugbear_explosion_01','fools_idol_projectile_impact_15060_15061':'fools_idol_projectile_impact_15061_01','maiden_astraea_demon_soul_ball_016040':'c6040_maiden_astraea_demon_soul_ball_016040',
      'false_fools_idol_projectile_impact_15063':'fools_idol_projectile_impact_15063_01'}
SOLO=('reaper_projectile_impact_14013','false_fools_idol_projectile_impact_15063')
def short(T):
    C={}; K={}; n=0; L=R+'NexusUE/Content/Ds/Data/'
    for f in sorted(os.listdir(L)):
        if not re.match(r'(fxg.*|fxmore)\.txt$',f): continue
        cur=None
        for l in T.get(f) or open(L+f,encoding='utf8',errors='replace').read().split('\n'):
            w=l.split()
            if not w: continue
            if w[0] in 'CK': cur=(C if w[0]=='C' else K).setdefault(w[1],[])
            elif w[0] in('E','F','L') and cur is not None: cur.append(w)
    for f in T:
        for i,l in enumerate(T[f]):
            w=l.split()
            if w[:1]!=['clip'] or len(w)<7 or float(w[6])<=0 or w[4] not in K: continue
            k=K[w[4]]; Lm=[x for x in k if x[0]=='L']; Em=[e for x in k if x[0]=='F' for e in C.get(x[1],[])]
            if Lm and all(int(x[10])>1 and float(x[-1])==0 for x in Lm) and not any(e[5]=='1' for e in Em) and max(float(x[-2]) for x in Lm)>float(w[6]): T[f][i]=' '.join(w[:6]+['0']); n+=1; print('  no end for',l,'| its lamp takes',max(float(x[-2]) for x in Lm))
    return n
def main(who,show):
    S=R+'out/next/%s/src/Content/Ds/Data/'%who; part={os.path.basename(p)[:-5]:p for p in glob.glob('E:/DemonsSouls/data/other/particles/**/*.cgpr',recursive=True)}; n=collections.Counter(); wear={}; have=collections.defaultdict(list); names=set()
    T={f:open(S+f,encoding='utf8',newline='').read().split('\n') for f in('fxg_all.txt','fxmore.txt')}
    for f in T:
        for l in T[f]:
            w=l.split()
            if w[:1]==['wear']: wear[w[1]]=(w[2],f)
            if w[:1]==['gen']: have[w[1]].append(w)
            if w[:1]==['K']: names.add(w[1])
    a='# >>> kits for sets that were played without their lamp (tools/lamp_time.py)'; t=T['fxg_all.txt']; new=[l for k in SOLO if k not in names for l in('K '+k,'F g:%s 0 0 0'%k)]; names|=set(SOLO)
    if new:
        while t and not t[-1].strip(): t.pop()
        t+=[a]+new+['']
    for f in T:
        out=[]; q=T[f]; i=0
        while i<len(q):
            w=q[i].split()
            if w[:1]!=['K']: out.append(q[i]); i+=1; continue
            e=i+1
            while e<len(q) and q[e].split()[:1] and q[e].split()[0] in('F','L','LO','LM','M','I','A','S','Z'): e+=1
            blk=q[i:e]; i=e; b=re.sub(r'^(wmore_|amore_|more_)','',w[1]); p=ALSO.get(b) or (b if b in part else re.sub(r'_\d+$','',b))
            if p not in part: out+=blk; continue
            P=D.Pre(part[p]); M['VARS'].clear(); M['VARS'].update(P.vars); on,end=told(part[p]); new=places(P,on,end)
            if not new: out+=blk; continue
            Ls=[k for k,l in enumerate(blk) if l.split()[0]=='L']; ch=False
            if Ls:
                for k in Ls:
                    a=blk[k].split(); m=[s for s in new if s.split()[4:10]==a[4:10]]
                    if m and (a[10]=='0' or ' '.join(a[10:])==HOLD) and int(m[0].split()[10])>0:
                        r=' '.join(a[:10]+m[0].split()[10:])
                        if r!=blk[k].strip(): n['lamp with its curve']+=1; ch=True; blk[k]=r
            else: blk+=new; n['lamp added to a kit']+=len(new); ch=True
            if ch and show: print(f[:-4],blk[0],'|',' / '.join(l for l in blk if l[:2]=='L ')[:230])
            out+=blk
        T[f]=out
    when=fade(); add=collections.defaultdict(list)
    for c,(g,f) in sorted(wear.items()):
        if not re.match(r'c\d{4}$',c) or c in('c0000','c1030','c5001','c2020','c2100','c2110'): continue
        seen=set()
        for p in sorted(glob.glob(D.CH+c+'_*.cgpr')):
            if '_soul_ball' in p: continue
            P=D.Pre(p); SS,E=D.linked(p); made={t for v in SS.values() for t,_ in v}; M['VARS'].clear(); M['VARS'].update(P.vars)
            for x in P.T:
                k=x[0]; q=k; ok=True
                while q is not None and q>=0:
                    if q in P.zero or q in made: ok=False
                    q=P.up.get(q,-1)
                ls=[cc[2] for cc in x[6] if cc[0]=='Light']
                if not ok or not ls or re.match(r'mainEntity|light_vfx|Embody|Point_character|point_env',x[1]): continue
                bone=next((cc[2].get('#497eeaf4') for cc in x[6] if cc[0]=='TransformConstraint' and cc[2].get('#497eeaf4')),None)
                if not bone: n['own lamp without a bone: '+c+' '+x[1]]+=1; continue
                of=M['far'](next((cc[2].get('#0faed9f7') for cc in x[6] if cc[0]=='TransformConstraint'),None)); l=dict(ls[0]); ev=dict(l.get('#fda8fc66') or {}); fr=fades(ev.get('BrightnessEvaluator')); ev['BrightnessEvaluator']=driven(ev.get('BrightnessEvaluator')); l['#fda8fc66']=ev
                s=line((0,0,0),l,None,None)
                if not s: n['own lamp the program drives: '+c+' '+x[1]]+=1; continue
                if s.endswith(' 0 '): s=s[:-2]+HOLD
                key=(bone,s,tuple(round(float(v),2) for v in of))
                if key in seen or any(h[2]=='always' and h[4]==bone and any(z.strip()==s for z in _kit(T,h[13])) for h in have[g]): continue
                seen.add(key); death={m for m,v in E.items() if any(t==k for t,_ in v)}; T_=L.B.tree(p); off=[struct.unpack('<f',a9[:4])[0] for y in T_ for cc in y.c for _,evn,gg,a9,m,_,_ in D.LR.raw(cc) if L.nm(evn)=='#2ae9ba16' and gg in {u.g for u in T_[k].c}|{T_[k].g}]
                to='-'; late=''
                if fr is not None and when(c,fr) is not None:
                    dv=next((h[2] for h in have[g] if h[2].endswith('_death_vfx')),None)
                    if dv: to=dv; late=' 0 %.4g'%when(c,fr)
                elif off or 'DeathBegin' in death:
                    to='DeathBegin'; dim=[curve_of(pl)[1] for y in T_ for cc in y.c for _,evn,gg,a9,m,_,pl in D.LR.raw(cc) if L.nm(evn)=='#2ae9ba16' and L.nm(m)=='#de11e23b' and gg in {u.g for u in T_[k].c}]
                    if dim and dim[0] and dim[0][-1][1]==0 and dim[0][-1][0]>.5: late=' 0 %.4g'%((dim[0][-1][0]-.5)/2)
                nm='own_%s_%s'%(c,re.sub(r'\W','',x[1])); kn=nm; z=2
                while kn in names: kn='%s_%d'%(nm,z); z+=1
                names.add(kn); add[f]+=['K '+kn,s,'gen %s always %s %s %.4g %.4g %.4g 0 0 0 1 0 %s%s'%(g,to,bone,100*of[0],100*of[2],100*of[1],kn,late)]; n['own lamp of a creature']+=1
                if show: print(' ',add[f][-1],'|',s)
    for f,r in add.items():
        t=T[f]; a='# >>> lamps the creatures carry (tools/lamp_time.py)'; b='# <<< lamps the creatures carry'
        if a in t: t[t.index(a):t.index(b)+1]=[]
        while t and not t[-1].strip(): t.pop()
        t+=[a]+r+[b,'']
    n['clip row whose lamp goes out by itself']=short(T)
    print(dict(n))
    if not show:
        for f in T: open(S+f,'w',encoding='utf8',newline='').write('\n'.join(T[f]))
def _kit(T,k):
    for t in T.values():
        if 'K '+k in t:
            i=t.index('K '+k)+1; r=[]
            while i<len(t) and t[i][:2] in('L ','F '): r.append(t[i]); i+=1
            return r
    return []
if __name__=='__main__': main(sys.argv[1],'show' in sys.argv[2:])
