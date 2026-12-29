import sys,os,re,pickle,collections,io,contextlib; R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out/next/clips',R+'out',R+'tools']; a0=sys.argv[1:]; os.chdir(R+'out')
import doubles as DB
sys.argv=['x']
with contextlib.redirect_stdout(io.StringIO()): import fx2_eff as EF
base=lambda p:re.sub(r'\.\w+$','',p.replace('\\','/').split('/')[-1]).lower()
def one(n):
    n=n.lower(); m=re.match(r'^nr (\d+)$',n)
    i=int(m[1]) if m else None
    if i is not None and EF.E.get(i): n=base(EF.E[i])
    n=re.sub(r'^(amore_|wmore_|a?more_)','',n); m=re.search(r'(?:_|^|_f)0*(\d{4,6})$',n)
    if m and EF.E.get(int(m[1])) and base(EF.E[int(m[1])])!=n: return base(EF.E[int(m[1])])
    return n
D=pickle.load(open(R+'out/next/clips/right.pkl','rb')); who={}
for n in D: who.setdefault(n.split('_')[0],n)
who['knight']=who.get('c0000')
EV={}
def events(c):
    if c not in EV:
        q=collections.defaultdict(collections.Counter); n=who.get(c)
        if n:
            for (cl,st),v in D[n]['M'].items():
                m=re.match(r'^a(\d\d)_(\d{4})$',cl)
                if not m: continue
                k=int(m[1])*10000+int(m[2]); seen=collections.defaultdict(collections.Counter)
                for t,name,A,ex in v:
                    for a,b in A:
                        x=one('nr '+a[3:]) if a.startswith('id:') else one(base(a)) if '/' in a else None
                        if x: seen[round(t,3)][x]+=1
                for t,z in seen.items():
                    for x,m_ in z.items(): q[k,t][x]=max(q[k,t][x],m_)
        EV[c]=q
    return EV[c]
def near(q,k,t,x): return max([z.get(x,0) for (k2,t2),z in q[k] if abs(t2-t)<.0021] or [0])
if __name__=='__main__':
    G=collections.defaultdict(list)
    for r in DB.rows:
        for h in {one(x) for x in DB.hold(r[4]) if not re.match(r'^[LPI] ',x)} or {one(DB.nr(r[4]))}: G[r[1],r[2],round(r[3],3),h].append(r)
    ix={}; more=collections.defaultdict(list); none=collections.defaultdict(list)
    for (c,k,t,h),v in sorted(G.items()):
        if c not in ix:
            q=collections.defaultdict(list)
            for (k2,t2),z in events(c).items(): q[k2].append(((k2,t2),z))
            ix[c]=q
        e=near(ix[c],k,t,h)
        if not e: none[c].append((k,t,h,v))
        elif len(v)>e: more[c].append((k,t,h,v,e))
    f=lambda r:'%s %s %s (%s:%d)'%(r[0],r[4],r[5],r[6],r[7])
    print('MORE rows than events:',sum(map(len,more.values())))
    for c,L in more.items():
        for k,t,h,v,e in L: print('  ',c,k,t,h,'rows',len(v),'events',e,'|',' + '.join(f(r) for r in v)[:260])
    print('rows of an effect no event of that clip names at that second:',sum(map(len,none.values())),{c:len(L) for c,L in none.items()})
    for c,L in none.items():
        for k,t,h,v in L[:6]: print('  ',c,k,t,h,'|',' + '.join(f(r) for r in v)[:200])
