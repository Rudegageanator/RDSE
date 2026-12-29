import sys,os,json,re; T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,T)
NM=json.load(open(T+'lv_names.json')); PARTS=list(NM); OUTD=R+'export_corpse_worlds/'
W=lambda p:'E:/DemonsSouls/data/other/scripts/worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(p,p)
HAVE=[p for p in PARTS if os.path.exists(W(p))]; NOFILE=[p for p in PARTS if p not in HAVE]
s=open(T+'corpse_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT=R+'export_bol/corpse/'","OUT=%r"%OUTD)
sub('''s=s.replace(a,"if 0: I['placed']")''','''s=s.replace(a,"if 0: I['placed']"); s=s.replace("assert abs(k['scale']-1).max()<1e-3,'bind scale'; ",'')''')
s,k=re.subn(r"(?m)^WORLD=\[.*$","WORLD=[(NM[p],p+'_00_00',0) for p in HAVE]",s); assert k==1
i=s.index('def pose(c):'); j=s.index('GJ=json.load'); s=s[:i]+'''BODY={}; SKS={}; MOVES=[]
def reg(b,F):
    md=next(z for z in F if z.endswith('.cmdl')); sk=next((z for z in F if z.endswith('.cskl')),'$/props/dead_bodies/generic_dead_body/****/generic_dead_body.cskl'); cl=next((z for z in F if z.endswith('.cani')),None)
    rel=lambda z:z[2:].replace('/****/','/_cmn/'); q=dict(model=MR+'models/'+rel(md),m=rel(md)[:-5],s=rel(sk)[:-5],sk=AN+rel(sk),cl=AN+os.path.dirname(rel(cl))+'/' if cl else CL)
    o=BODY.setdefault(b,q); assert (o['model'],o['sk'])==(q['model'],q['sk']),(b,o,q)
def skof(b):
    p=BODY[b]['sk']
    if p not in SKS: SKS[p]=g['skel'](p)
    return SKS[p]
def pose(c,b=None):
    k=(b,c)
    if k not in POSE:
        S_=skof(b)
        if c=='a00_bind': POSE[k]=np.tile(np.eye(4),(len(S_['parent']),1,1))
        else:
            q=A.load(BODY[b]['cl']+c.replace('end','')+'.cani'); Wm=K.world(K.mats(q['scale'],q['quat'],q['trans']),S_['parent']); end=c.endswith('end'); mv=not(end or abs(Wm-Wm[0]).max()<1e-4)
            if mv: MOVES.append(dict(body=b,clip=c,frames=len(Wm)))
            POSE[k]=Wm[-1 if end or mv else 0]@S_['IB']
    return POSE[k]
'''+s[j:]
sub("GJ=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['maps']",
    "GA=lambda p:R+'export_%s/game/'%p; GJ={NM[p]:dict(treasure=json.load(open(GA(p)+'game_add.json',encoding='utf8'))['maps'][NM[p]].get('treasure',[])+(json.load(open(GA(p)+'treasure_add.json')) if os.path.exists(GA(p)+'treasure_add.json') else [])) for p in PARTS}")
i=s.index("T12=json.load"); j=s.index("J={}; OT={}"); s=s[:i]+"WK={NM[p]:json.load(open(GA(p)+'corpses.json')) for p in PARTS if os.path.exists(GA(p)+'corpses.json')}; E12={k:{c['n']:c['ent'] for c in v} for k,v in WK.items()}; G12={}\n"+s[j:]
sub("f=[z.decode().split('/')[-1] for z in re.findall(rb'\\$/[ -~]+?\\.(?:cmdl|cani)',raw)]","F=[z.decode() for z in re.findall(rb'\\$/[ -~]+?\\.(?:cmdl|cani|cskl)',raw)]; f=[z.split('/')[-1] for z in F]")
sub("c=next(z for z in f if z.endswith('.cani'))[:-5]; n=E[x.p].n; M=pose(c)","c=next((z for z in f if z.endswith('.cani')),'a00_bind.cani')[:-5]; reg(b,F); n=E[x.p].n; M=pose(c,b)")
sub("k=SK['name'].index(bn) if bn in SK['name'] else 0","k=skof(b)['name'].index(bn) if bn in skof(b)['name'] else 0")
sub("ent=E12.get(n,0) if key=='Boletaria12' else 0","ent=E12.get(key,{}).get(n,0)")
sub("if c=='a00_1001':","if c=='a00_1001' and key=='Boletaria':")
sub("(R+'export_b12/game/obj/'+k+'/',R+'export_bol/obj/'+k+'/',SRC+k+'/')","(*[R+'export_%s/game/obj/'%p+k+'/' for p in PARTS],R+'export_b12/game/obj/'+k+'/',R+'export_bol/obj/'+k+'/',SRC+k+'/')")
sub("O[k]=dict(m=DB+b,s=DB+'generic_dead_body',only=[])","O[k]=dict(m=BODY[b]['m'],s=BODY[b]['s'],only=[])")
sub("f=MR+'models/'+DB+b+'.cmdl'","f=BODY[b]['model']")
sub("B=sum(POSE[c][m['bi'][:,k]]","B=sum(POSE[(b,c)][m['bi'][:,k]]")
print('parts with a legacy_instances file',HAVE,'without',NOFILE,flush=True)
g0={'__name__':'lvc','NM':NM,'PARTS':PARTS,'HAVE':HAVE}; exec(compile(s,'corpse_export(lvc)','exec'),g0)
WORLD_OF={NM[p]:re.sub(r'\d+$','',NM[p]) for p in PARTS}; C=json.load(open(OUTD+'corpses.json')); C['worlds']=WORLD_OF; json.dump(C,open(OUTD+'corpses.json','w'),indent=1)
rep=dict(moves=g0['MOVES'],no_legacy_file=NOFILE,bodies={b:{k:v for k,v in q.items() if k in('model','sk','cl')} for b,q in g0['BODY'].items()},per_key={},far=g0['far'])
for p in PARTS:
    k=NM[p]; mine=[q for q in C.get(k,[])+C['others'].get(k,[]) if q.get('body')]; wk=WK_=g0['WK'].get(k,[])
    pm={q['part'] for q in mine}; pw={q['n'] for q in wk}
    tr=g0['GJ'][k]['treasure']; got={q['ent'] for q in C.get(k,[]) if q.get('mesh')}
    rep['per_key'][k]=dict(corpses=len(mine),with_treasure=sum(1 for q in C.get(k,[]) if q.get('mesh')),no_treasure=len(C['others'].get(k,[])),treasure=len(tr),
        treasure_without_body=[(t['ent'],t['part']) for t in tr if t['ent'] not in got],only_here=sorted(pm-pw),only_worker=sorted(pw-pm),
        meshes=sorted({q['mesh'].split('/')[-1] for q in mine}))
json.dump(rep,open(OUTD+'report.json','w'),indent=1)
for k,v in rep['per_key'].items(): print(k,{a:(b if isinstance(b,int) else len(b)) for a,b in v.items()},flush=True)
print('moving clips (last frame used)',[(m['body'],m['clip']) for m in rep['moves']])
