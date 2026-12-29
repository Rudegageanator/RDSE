import sys,json,os,re,collections,glob; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); sys.setrecursionlimit(200000)
import lyr_all as A, sh_trace as S
LVN=json.load(open(R+'tools/lv_names.json')); PL=[('export','Nexus'),('export_bol','Boletaria'),('export_tut','Tutorial'),('export_b12','Boletaria12'),('export_nexusdeep','NexusDeep'),('export_void/tut/m08_02','TutorialDragon')]+[('export_'+k,v) for k,v in LVN.items()]
rule={}
def has_pic(e,cb,seen=None):
    seen={} if seen is None else seen; r=[False,False]
    def w(x):
        if isinstance(x,S.P2): x=x.x
        if not isinstance(x,S.E) or x.id in seen: return
        seen[x.id]=1
        if x.op.startswith('tex') and x.a and isinstance(x.a[0],S.E):
            t=S.label(x.a[0],cb)
            if t and re.match(r'T\d+$',t): r[0]=True
            else: r[1]=True
        l=S.label(x,cb)
        if l in('FRM+1716','FRM+2560'): r[1]=True
        for y in x.a: w(y)
    w(e); return r[0] and not r[1]
def limit(e,cb):
    l=S.label(e,cb)
    if l and l.startswith('MAT+'): return int(l[4:]),1.0,False
    if e.op=='*' and len(e.a)==2:
        for i in(0,1):
            m=e.a[i]; o=e.a[1-i]; l=S.label(m,cb) if isinstance(m,S.E) else None
            if l and l.startswith('MAT+'):
                if S.num(o): return int(l[4:]),float(o),False
                if isinstance(o,S.E) and o.op in('fract_f32','frac'): return int(l[4:]),1.0,True
    return None
def tests(h,cb):
    S.run(h,collapse=True); r=[]
    for c in S.CONDS:
        if not(isinstance(c,S.E) and c.op in('>=','>','<=','<') and len(c.a)==2 and all(isinstance(y,S.E) for y in c.a)): continue
        a,b=c.a if c.op in('>=','>') else c.a[::-1]
        if limit(a,cb) and has_pic(b,cb) and c.id not in[x.id for x in r]: r.append(c)
    return r
def cutof(h,cb):
    if (h,cb) in rule: return rule[h,cb]
    r=[]
    if os.path.exists(S.H+h+'.hlsl'):
        S.run(h,collapse=True)
        for c in S.CONDS:
            if not(isinstance(c,S.E) and c.op in('>=','>','<=','<') and len(c.a)==2 and all(isinstance(y,S.E) for y in c.a)): continue
            a,b=c.a if c.op in('>=','>') else c.a[::-1]
            la=S.label(a,cb); k=1.0
            if not la and a.op=='*':
                for i in(0,1):
                    if S.num(a.a[i]) and isinstance(a.a[1-i],S.E) and S.label(a.a[1-i],cb): k=float(a.a[i]); la=S.label(a.a[1-i],cb)
            if la and la.startswith('MAT+') and b.op in('.x','.y','.z','.w') and isinstance(b.a[0],S.E) and b.a[0].op.startswith('tex') and isinstance(b.a[0].a[0],S.E):
                t=S.label(b.a[0].a[0],cb)
                if t and re.match(r'T\d+$',t): r.append((int(t[1:]),int(la[4:]),k,b.op[1]))
        if not r:
            for c in tests(h,cb): a=c.a[0] if c.op in('>=','>') else c.a[1]; n,k,z=limit(a,cb); r.append((-1,n,k,'noise' if z else 'mix'))
    rule[h,cb]=sorted(set(r)); return rule[h,cb]
def of(cmat):
    cm,pg=A.program(cmat); h=pg.get(1)
    if not isinstance(h,str): return 'no program',None
    r=cutof(h,cm['block'])
    return None if not r else [[('*' if k<0 else cm['tex'][k] if k<len(cm['tex']) else None),round(cm['const'][n//4]*f,5) if n//4<len(cm['const']) else None,k,ch] for k,n,f,ch in r], h
if __name__=='__main__':
    C=R+'NexusUE/Content/'
    def parent(f):
        b=open(f,'rb').read(); own=os.path.basename(f)[:-7]; p=[x.decode() for x in re.findall(rb'/Game/[\w/]+',b)]
        p=[x for x in p if re.search(r'/(M|lyr|lv6|w2|sky)/[^/]+$',x) and not x.endswith('C_look') and not x.endswith('/'+own)]; return p[0] if p else None
    out={}; holes=[]; solid=[]; st=collections.Counter()
    for ex,mp in PL:
        if not os.path.exists(R+ex+'/scene.json'): continue
        J=json.load(open(R+ex+'/scene.json',encoding='utf8')); use=collections.Counter()
        SL=json.load(open(R+ex+'/slots.json')) if os.path.exists(R+ex+'/slots.json') else {}
        for i in J['inst']:
            if 'x' not in i:
                for q in SL.get(i['m'],[]): use[q]+=1
        for q,d in J['mats'].items():
            if q not in out:
                try: out[q]=of(d['cmat'])[0]
                except Exception as x: st['no program']+=1; continue
            f=C+mp+'/MI/'+q+'.uasset'
            if not os.path.exists(f): continue
            p=parent(f)
            if not p: st['no parent']+=1; continue
            n=p.split('/')[-1]; ours='cut' in n.lower() or 'veg' in n.lower() or 'leaf' in n.lower(); r=out[q]
            if r=='no program': st[r]+=1; continue
            st['ours '+('cut' if ours else 'solid')+', original '+('cut' if r else 'solid')]+=1
            if ours and not r: holes.append((mp,q,n,use[q]))
            if r and not ours: solid.append((mp,q,n,use[q],r))
    json.dump(out,open(R+'out/cuttrue.json','w'),indent=0); print(dict(st)); print('WE CUT HOLES, ORIGINAL SOLID',len(holes)); [print('  ',x) for x in sorted(holes,key=lambda x:-x[3])]
    print('WE DRAW SOLID, ORIGINAL CUTS',len(solid)); [print('  ',x) for x in sorted(solid,key=lambda x:-x[3])]
