import sys,os,re,json,math,collections; H_=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H_,os.path.join(H_,'..','tools')]
import numpy as np, conv_level as CL
R='E:/DemonsSouls/source/nexus_ue/'; J=lambda f:json.load(open(R+f,encoding='utf8')); off=CL.off; V=CL.V
OWN=re.compile(r'(character_|enemy_weapon|c5030_stormking|c0000$|augite_of_souls$|obj_skin$)')
MARK={'vfx_impact_decal_glow_01':'mark_glow_01'}
def folder(lv): return {'m02_01':'export_b12','m01_00':'export_nexusdeep'}.get(lv,'export_'+lv)
def part(lv,game,out):
    w=dict(J('tools/lv_names.json'),m02_01='Boletaria12',m01_00='NexusDeep')[lv]; E=folder(lv)+'/'; I=J(E+'scene.json')['inst']; one=lv=='m02_01'
    d=game+'scripts/worlds/'+lv+'_00_00/'; al=sorted({f[:-5] for a,_,L in os.walk(d) if a.replace('\\','/').endswith('/_cmn') for f in L if f.endswith('.cgpr')}); rooms=[r for r in al if not re.search('_low$|_legacy_instances$',r)]
    col=[r for r in rooms if r.endswith('_collision')]; rooms=[r for r in rooms if r not in col]
    if one: import b12_scene as B; rooms=B.ROOMS; col=[B.COL]
    deep=lv=='m01_00'; OFF=480. if deep else 0.
    if deep: import nd_scene as ND; rooms=[r for r in ND.DEEP if r in al]; col=[]
    path=lambda r: next(p for p in(d+r+'/_cmn/'+r+'.cgpr',d+'_cmn/'+r+'.cgpr',d+lv+'_collision/_cmn/'+r+'.cgpr') if os.path.exists(p))
    CL.G=game; CL.W[w]=dict(hash=8,OFF=OFF,alone=deep,sets=[lv],list=rooms+col)
    if not one: CL.W[w]['skip']=lambda n,m,fl: bool(re.search('enemywall|fogdoor',n,re.I) or re.match(r'^l\d{4}B',n) or off(fl))
    files0=CL.files; CL.files=lambda x: [(r,path(r)) for r in rooms+col] if x==w else files0(x); told=[]
    B=collections.defaultdict(list); W=re.sub(r'\d+$','',w); f=R+'out/merged_worlds_brk/brk_tag_%s.json'%W
    if os.path.exists(f):
        for x in json.load(open(f)):
            if x[6]=='/Game/%s/%s'%(w,w): B[x[5]].append(x)
    f=R+'export_b12/game/brk/brk_tag_joined.json'
    if one and os.path.exists(f):
        for x in json.load(open(f)): B[x[1]].append(x)
    used=set(); nb=0
    O=J(E+'others.json')['decals']; P=J(E+'decal_placements.json') if os.path.exists(R+E+'decal_placements.json') else [None]*len(O)
    for name,far in((w,False),(w+'_Vista',True)):
        o=CL.Out(); lp=name if one else '/Game/%s/%s'%(w,name); lp='b12' if one else lp; no=collections.Counter()
        for i in I:
            if 'x' in i or ('vista' in i['r'])!=far: continue
            if i.get('in11'): no['stands in a part before it']+=1; continue
            n=str(i.get('n')); m=i['m']; t=i['t']
            if OWN.match(n) and (n!='obj_skin' or 'legacy' in i['r']): no['own of a creature']+=1; continue
            at=CL.place(t,OFF); tg=[lp,i['r']]; q=[x for x in B.get(m,()) if x[0] not in used and sum(abs(a-b) for a,b in zip(x[2],at))<3]
            if q: q=min(q,key=lambda x:sum(abs(a-b) for a,b in zip(x[2],at))); used.add(q[0]); tg.append('brk_%d'%q[0]); nb+=1; o.whole[CL.standing(i['r'],t)].append((m,q[0]))
            P_=['CollisionEnabled=NoCollision']
            o.add('StaticMeshActor',m,at,CL.turn(V(t[0:3]),V(t[6:9]),V(t[3:6])),V(i['s']),i['r'],' '.join(tg),'/Game/%s/SM/%s/clean.%s'%(w,m,m),'\n'.join(P_))
        for a,p in zip(O,P):
            if not p or ('vista' in a['room'])!=far or off(a.get('fl',0)): continue
            t,s,c,f_=a['t'],a['s'],p['centre'],p['fade']; K=[min(60000,round(s[k]*100))*128+round(min(1,max(0,f_[k]))*127) for k in range(3)]
            o.add('DecalActor',a['n'],(c[0]*100,c[2]*100,(c[1]-OFF)*100),CL.turn(V(t[6:9]),V(t[3:6]),V(t[0:3])),folder='decals',tags='/Game/%s/%s %s'%(w,name,a['room']),asset='/Game/Ds/dcl/MI_'+MARK.get(p['m'],p['m']),
                props='DecalSize=(X=%f,Y=%f,Z=%f)\nSortOrder=%d\nDecalColor=(R=%f,G=%f,B=%f,A=%f)'%(s[2]*50*4/3,s[1]*50,s[0]*50,int(p['layer'])*8+int(p['level']),*K,min(1,p['alpha'])))
        bad={}
        if not far:
            if deep: L=[x for r in rooms for x in CL.room(r,path(r))[1]]; CL.nexus_lamps(L,o)
            n0=len(o.a); rows,bad=CL.collision(w,o)
            for k in range(n0,len(o.a)): x=list(o.a[k]); x[3]=('' if one else lp+' ')+x[3]; o.a[k]=tuple(x)
        os.makedirs(out,exist_ok=True); o.write(out+name+'.dsl.part'); os.replace(out+name+'.dsl.part',out+name+'.dsl')
        told.append('%s: %s | breakables with a body of their own %d | shapes %d, filter rows %d | %.1f MB | left out %s %s'%(name,dict(collections.Counter(a[0] for a in o.a)),getattr(o,'stand',0),len(o.sh),len(o.cut),os.path.getsize(out+name+'.dsl')/1e6,dict(no),dict(list(dict(bad).items())[:3])))
    CL.files=files0; return '\n'.join(told)+'\n  breakables marked %d of %d'%(nb,sum(map(len,B.values())))
def sky(W):
    J_=J('export_light/sky_%s/sky.json'%W); d=J_['dome']; out=[]
    for q in J_['parts']:
        cm=q['cmat'].split('/')[-1][:-5]; kind='dome' if q['cmat']==d['cmat'] and q['ent']==d['ent'] else 'ground' if q['ent']=='ground_base' else None
        if kind: out.append((kind,re.sub(r'[^a-z0-9_]','_',q['ent']+'_'+cm.lower()),q['mesh'],'MI_'+cm+('_background' if kind=='ground' and 'background' not in cm else ''),q['tex'][0]))
    return out
def shell(W,out):
    o=CL.Out()
    for kind,k,_,_,_ in sky(W): o.add('StaticMeshActor','Sky_'+kind,(0,0,0),asset='/Game/%s/SM/%s/clean.%s'%(W,k,k),props='CollisionEnabled=NoCollision\nCastShadow=False\nbVisibleInRayTracing=False\nbAffectDynamicIndirectLighting=False\nbAffectDistanceFieldLighting=False')
    import ds_sky
    for q in ds_sky.sky_extra(W): o.add('StaticMeshActor','SkyExtra_'+q['name'],q['at'],q['turn'],q['scale'],tags='sky_round' if q['round'] else 'sky_extra',asset='/Game/%s/SM/%s/clean.%s'%(W,q['name'],q['name']),props='CollisionEnabled=NoCollision\nMobility=Movable\nCastShadow=False\nbVisibleInRayTracing=False\nbAffectDynamicIndirectLighting=False\nbAffectDistanceFieldLighting=False\nTranslucencySortPriority=%d'%q['sort'])
    o.add('SkyLight','SkyLight',(0,0,6000),props='bRealTimeCapture=True\nbLowerHemisphereIsBlack=False\nMobility=Movable\nIntensity=5'); o.add('DirectionalLight','Sun',(0,0,6000),props='Mobility=Movable\nIntensity=0.22\nLightSourceAngle=12')
    o.add('ExponentialHeightFog','HeightFog',(0,0,1800),props='FogDensity=0.02\nFogHeightFalloff=0.02\nbEnableVolumetricFog=True\nVolumetricFogDistance=12000'); os.makedirs(out,exist_ok=True); o.write(out+W+'.dsl'); return '%s: the map of the world, %d things'%(W,len(o.a))
def check(w,out,lvl='F:/DsWork/lvl/'):
    import t3d,struct
    b=open(out+w+'.dsl','rb').read(); o=4; u=lambda: struct.unpack_from('<I',b,o)[0]
    def word():
        nonlocal o; n,=struct.unpack_from('<H',b,o); x=b[o+2:o+2+n].decode(); o+=2+n; return x
    def num():
        nonlocal o; n=u(); o+=4; return n
    for _ in range(num()): word(); v=num(); i=num(); o+=v*12+i*4
    for _ in range(num()): word(); word()
    W=[word() for _ in range(num())]; N=[]
    for _ in range(num()): a=struct.unpack_from('<6I9d',b,o); o+=96; N.append(a)
    def mat(r): p,y,z=[math.radians(v) for v in r]; cp,sp,cy,sy,cr,sr=math.cos(p),math.sin(p),math.cos(y),math.sin(y),math.cos(z),math.sin(z); return np.array([[cp*cy,cp*sy,sp],[sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp],[-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp]])
    key=lambda s: re.split(r"[/.']",s.rstrip("'\""))[-1]; new=collections.defaultdict(list); old=collections.defaultdict(list)
    for a in N: new[W[a[0]]].append((W[a[4]].split('/')[-2 if W[a[0]]!='DecalActor' else -1] if W[a[4]] else '',a[6:9],a[9:12],a[12:15],set(W[a[3]].split()),W[a[5]]))
    for a in t3d.read(w,lvl):
        c={}; [c.update(x['p']) for x in a['c'].values()]; tg={v.strip('"') for k,v in a['p'].items() if k.startswith('Tags(')}; cls='tut_col' if {'tut_col','b12_col'}&tg else a['cls']; g=t3d.vec
        old[cls].append((key(c.get('StaticMesh',c.get('DecalMaterial',''))),g(c.get('RelativeLocation')),g(c.get('RelativeRotation')),g(c.get('RelativeScale3D'),(1,1,1)),tg,c))
    for k in sorted(set(old)|set(new)):
        x,y=old.get(k,[]),new.get(k,[]); G=collections.defaultdict(list); [G[tuple(int(v//20) for v in a[1])].append(i) for i,a in enumerate(x)]; got=set(); s=collections.Counter(); lost=collections.Counter(); tags=collections.Counter(); ex=None
        for a in y:
            c=[int(v//20) for v in a[1]]; q=[i for p in(-1,0,1) for r in(-1,0,1) for t in(-1,0,1) for i in G.get((c[0]+p,c[1]+r,c[2]+t),()) if i not in got and x[i][0].lower()[:60]==a[0].lower()[:60] and math.dist(x[i][1],a[1])<3]
            if not q: lost[a[0]]+=1; continue
            i=min(q,key=lambda i:(len(x[i][4]^a[4]),math.dist(x[i][1],a[1]))); got.add(i); z=x[i]; s['found']+=1; s['scale']+=max(abs(u-v) for u,v in zip(z[3],a[3]))<.002; same=z[4]==a[4]; s['tags']+=same
            s['turn']+=np.abs(mat(z[2])-mat(a[2])).max()<.002
            if not same: [tags.update([('today ' if t in z[4] else 'ours ')+re.sub(r'\d+','#',t)[:40]]) for t in z[4]^a[4]]
        un=collections.Counter(a[0] for i,a in enumerate(x) if i not in got); print('  %-18s today %5d ours %5d | found %5d turn %5d scale %5d tags %5d'%(k,len(x),len(y),s['found'],s['turn'],s['scale'],s['tags']),'| only ours',sum(lost.values()),lost.most_common(4),'| only today',sum(un.values()),un.most_common(4),'| tags',tags.most_common(3))
if __name__=='__main__':
    a=sys.argv[1:]
    if a[0]=='--check': [print(w) or check(w,'F:/DsWork/clean/zero/Ds/_work/NexusUE/Content/Clean/') for w in a[1:]]
    else:
        g=os.environ.get('DS_GAME','F:/Demonssouls').replace('\\','/').rstrip('/')+'/'
        for lv in a: print(part(lv,g,R+'NexusUE/Content/Clean/') if re.match(r'm\d',lv) else shell(lv,R+'NexusUE/Content/Clean/'),flush=True)
