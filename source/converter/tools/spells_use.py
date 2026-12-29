import os,re,struct,collections,json
os.chdir('E:/DemonsSouls/source/nexus_ue'); D='NexusUE/Content/Ds/Data/'
src=open('tools/spells_build.py',encoding='utf8').read()
g={'__file__':'E:/DemonsSouls/source/nexus_ue/tools/spells_build.py','__name__':'x'}
exec(compile(src[:src.index('TL=collections.defaultdict(list)')],'sb','exec'),g)
w=g['w'];O=g['O'];GR=g['GR'];SB=g['SB']
U=collections.defaultdict(list)
for i in range(len(O)):
    ty,d=w.ob(i)
    if ty!='94f3662a': continue
    r=collections.defaultdict(list)
    for h,gg in w.ref[i]: r[h].append(w.G.get(gg))
    cl=[x for x in r['bd96a5a8'] if x is not None]
    if not cl: continue
    _,c=w.ob(cl[0]); m=re.search(rb'([a-z0-9_]+)\.cani',c.get('726eaa19',b'')); k=m[1].decode() if m else ''
    if not re.match(r'bp00_|a00_6[2-7]',k): continue
    for x in r['bdb6a3ab']:
        if x is None: continue
        _,q=w.ob(x)
        for h,gg in w.ref[x]:
            if h!='d71b3a34': continue
            comp=[j for j in (GR.get(gg) or [w.G.get(gg)]) if j is not None]
            if not comp: continue
            _,P=w.ob(comp[0])
            if (SB.st(P.get('1cb7c72f',b'')) or '')!='MagicGoodsUseEffect': continue
            pr={}
            for j in comp[1:]:
                _,Pj=w.ob(j); pr.update({a:struct.unpack('<i',b)[0] for a,b in Pj.items() if len(b)==4})
            f=lambda h: round(struct.unpack('<f',q[h])[0],3) if h in q else 0.
            U[k].append((f('04e4e4df'),f('2d49c7d4'),pr.get('f97ca3fe',0),pr.get('46729c96',1),pr.get('199c4055',-1)))
exec(compile(src[:src.index('full={}')],'sb2','exec'),g)
MAG,NAME,BEH,OLD,A0,KIND=(g[k] for k in('MAG','NAME','BEH','OLD','A0','KIND'))
names=set()
for f in os.listdir(D):
    if f.startswith('fx') and f.endswith('.txt'):
        for l in open(D+f,encoding='utf8',errors='replace'):
            if l.startswith('C g:'): names.add(l[4:].strip())
            elif l.startswith('K '): names.add(l.split()[1])
def kit(code):
    c=[n for n in names if re.search(r'_%06d(_v2)?$'%code,n)]
    return sorted(c,key=lambda n:('preorder' not in n,len(n)))[0] if c else None
J=json.load(open(D+'spells.json',encoding='utf8')); TAG='/use'; added=[]; none=set()
for i,m in sorted(MAG.items()):
    if i not in NAME or str(i) not in J['spell']: continue
    ref=m['refType']; n=NAME[i]; var=BEH[m['behaviorId']]['sfxVariationId']; mir=i>=2000
    for hand,h2 in(('rh','R'),('lh','L')):
        P=['into','loop','outof'] if ref in(3,4) else ['into','outof'] if ref in(0,1,2,5,6) else ['']
        old=OLD[ref][hand=='lh']; parts=J['spell'][str(i)][h2]
        for k,p in enumerate(P):
            if k>=len(parts): break
            q=[f'bp00_{n}_{hand}'+('_'+p if p else ''),f'bp00_{n}'+('_'+p if p else ''),f'bp00_{n}_lh'+('_'+p if p else '')]; s=next((x for x in q if os.path.exists(A0+x+'.cani')),None)
            ev=U.get(s) if s else None; ev=ev if ev else U.get('a00_%04d'%old[k],[])
            fx=[x for x in parts[k]['fx'] if not (len(x)>4 and x[4]==TAG)]
            for t,d,kind,where,pt in ev:
                e=kit(kind*100+var)
                if not e: none.add((n,kind*100+var)); continue
                if any(x[2]==e for x in fx if len(x)<5): continue
                bone='wp:%d'%pt if where==2 else {23:'l_shield',24:'r_weapon'}.get(pt,'')
                fx.append([t,d,e,bone,TAG]); added.append((n,h2,p,t,e,bone))
            parts[k]['fx']=fx
json.dump(J,open(D+'spells.json','w',encoding='utf8',newline='\n'),ensure_ascii=False,separators=(',',':'))
for a in added: print(*a)
print('no file for:',sorted(none))
