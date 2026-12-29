import sys,os,re,glob,struct,collections,json
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']
src=open(R+'tools/fxg_more.py',encoding='utf8').read(); src=src[:src.index('SETS_=0')]; G_={'__name__':'more','__file__':R+'tools/fxg_more.py','VARS':{}}; a_=sys.argv; sys.argv=['x']; exec(compile(src,'fxg_more(head)','exec'),G_); sys.argv=a_
import linkraw as LR
L=G_['L']; low=G_['low']; words=G_['words']; Pre=G_['Pre']; CH='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'
LEAVE={'vanguard_death','phalanx_death'}
def linked(p):
    T=L.B.tree(p); G={}; Q=[]; S=collections.defaultdict(list); E=collections.defaultdict(list)
    for x in T:
        G[x.g]=(x.i,-1)
        for k,c in enumerate(x.c): G[c.g]=(x.i,k)
    for x in T:
        for k,c in enumerate(x.c):
            d=L.comp(c); H={low(m):m for m in words(d[2].get('#55d8118d'))} if isinstance(d[2],dict) else {}
            try: K=LR.raw(c)
            except Exception: continue
            for part,ev,t,a9,m,_,_ in K:
                if t in G: Q.append((x.i,k,H.get(L.nm(ev)),G[t],L.nm(m),struct.unpack('<f',a9[:4])[0]))
    def act(msg,t,m,dl,deep=0):
        if m=='#74f49552': S[msg].append((t[0],round(dl,4)))
        elif m in('#8aafe6fc','DELETE','#aec95899'): E[msg].append((t[0],round(dl,4)))
        elif m=='TRIGGER' and t[1]>=0 and deep<3 and L.comp(T[t[0]].c[t[1]])[1] in('Relay','Switch'):
            for i,k,h,t2,m2,d2 in Q:
                if (i,k)==t: act(msg,t2,m2,dl+d2,deep+1)
    for i,k,h,t,m,d in Q:
        if h: act(h,t,m,d)
    return S,E
def key6(v):
    if not isinstance(v,str) or not v.startswith('hex:'): return []
    b=bytes.fromhex(v.split(':')[-1]); n,=struct.unpack_from('<I',b,3) if len(b)>=7 else (0,)
    if not n or len(b)<7+24*n: return []
    K=[struct.unpack_from('<6f',b,7+24*i) for i in range(n)]; return [(k[0],k[1],k[3]/k[2] if abs(k[2])>1e-4 else 0.,k[5]/k[4] if abs(k[4])>1e-4 else 0.) for k in K]
def at(K,t):
    if t<=K[0][0]: return K[0][1]
    if t>=K[-1][0]: return K[-1][1]
    for a,b in zip(K,K[1:]):
        if t<b[0]:
            h=b[0]-a[0]; u=(t-a[0])/h; return (2*u**3-3*u*u+1)*a[1]+(u**3-2*u*u+u)*h*a[3]+(3*u*u-2*u**3)*b[1]+(u**3-u*u)*h*b[2]
    return K[-1][1]
def times(K,tol):
    r=[K[0][0]]
    for a,b in zip(K,K[1:]):
        for n in(1,2,3,4,6,8,12,16):
            q=[a[0]+(b[0]-a[0])*i/n for i in range(n+1)]
            if all(abs(at(K,u+(v-u)*w)-(at(K,u)+(at(K,v)-at(K,u))*w))<=tol for u,v in zip(q,q[1:]) for w in(.25,.5,.75)): break
        r+=q[1:]
    return r
def axis(v):
    if isinstance(v,(int,float)): return [(0.,float(v),0.,0.)]
    if isinstance(v,dict):
        if isinstance(v.get('Value'),(int,float)): return [(0.,float(v['Value']),0.,0.)]
        k=key6(v.get('#a6d90da4'))
        if k: return k
    return None
def way(P,node):
    for c in P.T[node][6]:
        if c[0]!='TransformConstraint': continue
        v=c[2].get('#0faed9f7')
        if isinstance(v,dict) and isinstance(v.get('Offset'),dict): v=v['Offset']
        if not(isinstance(v,dict) and 'X' in v): return None
        A=[axis(v.get(k,0.)) for k in 'XYZ']
        if None in A: return None
        if all(len(a)==1 for a in A): return None
        ts=sorted({round(t,4) for a in A if len(a)>1 for t in times(a,.01)}); return [(t,100*at(A[0],t),100*at(A[2],t),100*at(A[1],t)) for t in ts]
def main(who,show):
    D=R+'out/next/%s/src/Content/Ds/Data/'%who; files=[f for f in('fxmore.txt','fxg_all.txt','fxg_tk.txt') if os.path.exists(D+f)]; txt={f:open(D+f,encoding='utf8',newline='').read().split('\n') for f in files}
    models=collections.defaultdict(set); kits=collections.defaultdict(list)
    for f in files:
        cur=None
        for l in txt[f]:
            w=l.split()
            if not w: continue
            if w[0]=='wear': models[w[2]].add(w[1])
            elif w[0]=='K': cur=w[1]
            elif w[0]=='C': cur=None
            elif w[0] in 'LF' and cur and w[0] in('L','F'): kits[cur].append(l.strip())
    pre={}
    def of(c):
        if c not in pre: pre[c]=[(Pre(p),*linked(p)) for p in sorted(glob.glob(CH+c+'_*.cgpr')) if '_soul_ball' not in p]
        return pre[c]
    done=collections.Counter(); note=[]
    for f in files:
        out=[]
        for l in txt[f]:
            w=l.split()
            if w[:1]!=['gen'] or len(w)<14 or w[13] in LEAVE: out.append(l); continue
            grp,msg,ends,bone,kit=w[1],w[2],([] if w[3]=='-' else w[3].split('|')),w[4],w[13]; found=[]
            mine={q.split()[1][2:].replace('__full','') for q in kits.get(kit,[]) if q[0]=='F'} or ({kit} if not kits.get(kit) else set()); lamp=any(q[0]=='L' for q in kits.get(kit,[])) and not mine
            for c in sorted(models.get(grp,())):
                if not re.match(r'c\d{4}$',c): continue
                for P,S,E in of(c):
                    for t,d in S.get(msg,()):
                        A=P.parts(t)
                        for b,o,_,du,fx,li in A:
                            if (b or '-').lower()!=bone.lower() or not((lamp and li and not fx) or (mine & {q for q,_ in fx})): continue
                            if lamp and abs(du-float(w[12]))>.02 and not(du==0): continue
                            has=(lambda n:any(cc[0]=='Light' for cc in P.T[n][6])) if lamp else (lambda n:any(q in mine for q in _fx(P.T[n]))); node=next((n for n in _below(P,t) if has(n)),t)
                            anc=set(); q=node
                            while q is not None and q>=0: anc.add(q); q=P.up.get(q,-1)
                            e=[min((dd for v,dd in E.get(m,()) if v in anc),default=0) for m in ends]
                            own=min((dd for v,dd in E.get(msg,()) if v in anc and dd>d),default=0)
                            found.append((d,tuple(e),own,way(P,node) if lamp else None,P.T[node][1],_curve(P.T[node]) if lamp else None))
            found=list({(q[0],q[1],q[2],str(q[3])):q for q in found}.values())
            if not found:
                out.append(l); late=[(c,t,d) for c in sorted(models.get(grp,())) if re.match(r'c\d{4}$',c) for P,S,E in of(c) for t,d in S.get(msg,()) if d]+[(c,t,d) for c in sorted(models.get(grp,())) if re.match(r'c\d{4}$',c) for P,S,E in of(c) for m in [msg]+ends for t,d in E.get(m,()) if d]
                if late and msg!='always': note.append('not matched, but its message has a delay: '+l[:120]+' '+str(late[:3]))
                done['no thing of the prefab matches (creature rows)']+=any(re.match(r'c\d{4}$',c) for c in models.get(grp,())); continue
            if lamp and len(found)>1:
                P0=[float(x) for x in w[5:8]]; found=sorted(found,key=lambda q:sum(abs(a-b) for a,b in zip((q[3] or [(0,*P0)])[0][1:],P0)))[:1]
            if len({(q[0],q[1],q[2]) for q in found})>1: note.append('differs between variants: '+l[:110]+' '+str([q[:3] for q in found][:3]))
            d,e,own,mv,node,cv=found[0]; n=w[:14]; ch=False
            if own and (float(n[12])==0 or float(n[12])>own-d+.01): n[12]='%g'%round(own-d,4); ch=True; done['ends by itself later']+=1
            if mv:
                k2='way_%s_%s'%(sorted(models[grp])[0],re.sub(r'\W','',node)); Ln=next(q for q in kits[kit] if q[0]=='L')
                if k2 not in kits: Ln=_smooth(Ln,cv,note); kits[k2]=[Ln]; out+=['K '+k2,Ln,'LO %d '%len(mv)+' '.join('%.4g %s'%(q[0],' '.join('%.5g'%(0 if abs(a-b)<.005 else a-b) for a,b in zip(q[1:],mv[0][1:]))) for q in mv)]
                n[5:8]=['%.5g'%(0 if abs(v)<.005 else v) for v in mv[0][1:]]; n[13]=k2; ch=True; done['lamp with a way']+=1
            if d or any(e): n+=['%g'%d]+(['|'.join('%g'%x for x in e)] if any(e) else []); ch=True; done['start later' if d else 'end later']+=1
            elif len(w)>14: ch=True
            r=' '.join(n)
            if ch and show: print(f[:-4],'|',l[:150],'\n      ->',r[:190])
            out.append(r if ch else l)
        txt[f]=out
    print(dict(done)); print('\n'.join(note[:20]))
    if not show:
        for f in files: open(D+f,'w',encoding='utf8',newline='').write('\n'.join(txt[f]))
def _below(P,i):
    r=[i]
    for k in P.kids[i]: r+=_below(P,k)
    return r
def _fx(x): return [os.path.basename(v['ParticleSystem']).replace('.cprt','') for c in x[6] if c[0]=='ParticleInstance' for v in c[2].values() if isinstance(v,dict) and 'ParticleSystem' in v]
def _curve(x):
    def find(e):
        if isinstance(e,dict):
            if e.get('_t')=='#92a21dc1': return key6(e.get('#a6d90da4'))
            for v in e.values():
                r=find(v)
                if r: return r
        return None
    for c in x[6]:
        if c[0]=='Light': return find((c[2].get('#fda8fc66') or {}).get('BrightnessEvaluator'))
def _smooth(Ln,cv,note):
    w=Ln.split()
    if not cv or len(w)<11 or int(w[10])!=len(cv): return Ln
    f=float(w[12])/cv[0][1] if cv[0][1] else next((float(w[12+2*i])/k[1] for i,k in enumerate(cv) if k[1]),1.); top=max(abs(k[1]) for k in cv) or 1; ts=times(cv,.02*top)
    if len(ts)==len(cv): return Ln
    note.append('brightness follows its curve: %d keys instead of %d'%(len(ts),len(cv))); return ' '.join(w[:10])+' %d '%len(ts)+' '.join('%.4g %.4g'%(t,at(cv,t)*f) for t in ts)
if __name__=='__main__': main(sys.argv[1],'show' in sys.argv[2:])
