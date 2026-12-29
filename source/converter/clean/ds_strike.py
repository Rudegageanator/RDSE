import sys,os,re,json,struct,glob
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; WO='E:/DemonsSouls/data/other/scripts/worlds/'
sys.path+=[q for q in(R+'tools',R+'out') if q not in sys.path]
import brk_props as BP
ENTER,LIT,PLAY,WAKE,PARAM,MOVE=0x97b23ad7,0xcadc1ba2,0x74f49552,0x75e259ad,0xd2000346,0xcb0f01df
SENSOR,FX,LIGHT,SOUND=0xae8061e6,0x688044bc,0x8ad2f8cf,0x4bf42e9c
FEEL='bg_shr_anim_lightning bg_shr_anim_lightning_far bg_shr_anim_tree_crack'.split()
f6=lambda v:' '.join('%.6g'%x for x in v)
def place(x):
    t,s=BP.xform(x); X,Y,Z,P=t[0:3],t[3:6],t[6:9],t[9:12]; u=lambda a:(a[0],a[2],a[1]); return [100*q for q in u(P)],u(X),u(Z),u(Y),s
def words(b): return [w.decode() for w in re.findall(rb'[\w/\.]{4,}',b)]
def dark(level,room):
    import lt_lights as Q
    Q.G['strike']='worlds/%s/%s/**/*.cgpr'%(level,room); O={}
    for r in Q.rows('strike'):
        if not r['disabled'] or r['cut'] or not r['t'] or not r['color'] or not r['candela']: continue
        t=r['t']; u=lambda a:(a[0],a[2],a[1]); m=max(r['color']); spot=r['kind']=='spot'; cone=r['cone'] or 90; pen=10 if r['penumbra'] is None else r['penumbra']; low=0 if r['bri_kind']=='const' else r['bri_min']/r['brightness']
        e=r['evadj'] if r['evadj'].get('Enable') else {}; at=[100*q for q in u(t[9:12])]; n=re.sub(r'\W','_',r['name'])
        O[n,tuple(round(q) for q in at)]='N L %d %d %d %d %d %s %s - %s %s'%(spot,{'#58e3fbf7':1,'#59afed54':2}.get(r['att'],0),bool(r['shadow']),bool(r['fog']),bool(re.search('fire|torch|brazier',n,re.I)),f6([*at,*([-q for q in u(t[6:9])] if spot else (0,0,-1)),*[q/m for q in r['color']],r['candela']*m,100*(r['range_m'] or 0),cone/2,max(0,(cone-pen)/2),low,*[e.get(k) or 0 for k in('ReferenceEV','MinEV','MaxEV')]]),n,f6(u(t[0:3])),f6(u(t[3:6])))
    return O
def keys(world):
    p=D+'fxp_%s.txt'%world; L=[q.split() for q in open(p,encoding='utf8') if q[:2]=='P '] if os.path.exists(p) else []
    return lambda P,n: next((q[2] for q in L if max(abs(float(a)-b) for a,b in zip(q[3:6],P))<1),n)
def rows(level,room,world):
    off=dark(level,room); key=keys(world); T=BP.tree(WO+level+'/'+room+'/_cmn/'+room+'.cgpr'); G={}; O=[]
    for x in T:
        G[x.g]=x
        for c in x.c: G[c.g]=x
    kid=lambda x:[x]+[y for c in x.ch for y in kid(T[c])]
    for x in T:
        if not any(c.cls==SENSOR for c in x.c): continue
        L=[(ev,G.get(g),m,pay) for c in x.c for part,ev,g,m,pay in c.links() if not part]
        if not any(m==PARAM for _,_,m,_ in L) or not any(m==MOVE and ev==ENTER for ev,_,m,_ in L): continue
        P,X,Y,Z,s=place(x); O.append('B %s %s %s %s %s %s'%(re.sub(r'\W','_',x.n),f6(P),f6(X),f6(Y),f6(Z),f6([50*s[0],50*s[2],50*s[1]])))
        for ev,t,m,pay in L:
            if t is None or t is x: continue
            for y in kid(t) if m in(PLAY,WAKE) else [t]:
                P,X,Y,Z,s=place(y); fx=[w.split('/')[-1][:-5] for c in y.c if c.cls==FX for w in words(c.b[c.o:c.e]) if w.endswith('.cprt')]; when={ENTER:'hit',LIT:'lit'}.get(ev)
                if not when: continue
                if fx: O.append('E %s %s %s %s %s %s %g'%(when,fx[0] if when=='hit' else key(P,fx[0]),f6(P),f6(X),f6(Y),f6(Z),s[0]))
                elif when=='lit' and (re.sub(r'\W','_',y.n),tuple(round(q) for q in P)) in off: O.append(off[re.sub(r'\W','_',y.n),tuple(round(q) for q in P)])
                elif any(c.cls==LIGHT for c in y.c): O.append('L %s %s %s %s %s %s'%(when,re.sub(r'\W','_',y.n),f6(P),f6(X),f6(Y),f6(Z)))
                elif m==PARAM: 
                    w=[re.sub(r'.*/','',q)[:-5] for c in y.c for q in words(c.b[c.o:c.e]) if q.endswith('.cmdl')]; O.append('G %s %s %s'%(when,w[0] if w else '-',f6(P)))
                elif m==MOVE: O.append('A %s %s %s'%(when,re.search(rb'treeBreaking|brokenIdle',pay)[0].decode(),f6(P)))
    return list(dict.fromkeys(O))
def sounds():
    import snd_build as S
    j=json.load(open(D+'snd.json',encoding='utf8')); C=j['c']; want=[n for n in FEEL if n not in C]; made=[]
    if not want: return made
    S.OUT=R+'out/strike/'; os.makedirs(S.OUT,exist_ok=True); S.O=S.Out()
    for b in sorted(glob.glob(S.B+'**/*.bnk',recursive=True)):
        if not want or 'shr' not in os.path.basename(b): continue
        try: bk=S.Bank(b)
        except Exception: continue
        for n in list(want):
            try: e=S.entry(bk,n,'shr')
            except Exception: e=None
            if not e or not e.get('files'): continue
            c=dict(f=[f[:-4] for f in e['files']],v=e['vol'],x=e['bus'])
            if e.get('near') is not None: c['n']=e['near']
            if e.get('far') is not None: c['r']=e['far']
            if e.get('pitch') and e['pitch']!=[1.,1.]: c['p']=e['pitch']
            C[n]=c; want.remove(n); made.append(n); os.makedirs(R+'NexusUE/Content/Ds/snd2',exist_ok=True)
            for f in e['files']:
                q=R+'NexusUE/Content/Ds/snd2/'+f
                if not os.path.exists(q): open(q,'wb').write(open(S.OUT+f,'rb').read())
    with open(D+'snd.json','w',encoding='utf8') as h: json.dump(j,h,ensure_ascii=False,separators=(',',':'))
    if want: print('LEFT OUT sounds',want)
    return made
def moves():
    p=D+'prop_anim.json'; j=json.load(open(p,encoding='utf8')); t=j['props'].get('tree_sos_top')
    if not t: print('LEFT OUT the tree that breaks'); return
    for n in('tree_broken','tree_breaking'):
        s='$/props/foliage/trees/tree_sos_01/animation/****/%s.cani'%n; b=open('E:/DemonsSouls/data/animations/'+s[2:].replace('/****/','/_cmn/'),'rb').read()
        t['clips'].setdefault('A_'+n,dict(path='/Game/Ds/prop/tree_sos_top/A_%s.A_%s'%(n,n),src=s))
    with open(p,'w',encoding='utf8') as h: json.dump(j,h,ensure_ascii=False,indent=0)
def main():
    o=rows('m03_01_00_00','m03_01_sec01_gates','Storms'); assert sum(r[0]=='B' for r in o)==1 and any(r[:5]=='A hit' for r in o),'the strike could not be read'
    with open(D+'strike_Storms.txt','w',encoding='ascii',newline='\n') as h: h.write('\n'.join(o)+'\n')
    moves(); print(len(o),'rows; sounds',sounds())
if __name__=='__main__': main()
