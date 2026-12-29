import sys,os,json,re,struct,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
R='E:/DemonsSouls/source/nexus_ue/'; DD='E:/DemonsSouls/data/'
KINDS={'m03_01':{'o3102':'props/arch/doors/o3102_door','o3105':'props/ironworks/o3105_prison_cell','o3110':'props/furniture/o3110_ladder','o3201':'props/doors/o3201_door_stone','o3601':'props/lever/o3601_tile','o3602':'props/lever/o3602_arrowhead'},
 'm03_02':{'o3200':'props/arch/doors/o3200_door_stone','o3210':'props/arch/doors/o3210_door_old','o3211':'props/arch/walls/o3211_wall','o3220':'props/lever/o3220_block','o3250':'props/arch/doors/o3250_hatch','o3700':'props/characters/o3700_wisp'},
 'm03_03':{'o3800':'weapons/wp_a_0256_stormruler'}}
FOGLEFT={'o3522_2000':'m03_02_old_hero_exit','o3511_1000':'m03_01_adjudicator_entry','o3512_1000':'m03_01_adjudicator_exit','o3106_1000':'m03_01_sec02_courtyard'}
def cardsize(f):
    b=open(f,'rb').read()
    for o in range(360,404,4):
        a=struct.unpack_from('<f',b,o)[0]
        if a>0.5 and a==struct.unpack_from('<f',b,o+40)[0]: return [round(a,3),round(struct.unpack_from('<f',b,o+8)[0],3)]
    return None
def allposes(parts=('m03_01','m03_02','m03_03')):
    import obj_export as X; out={}
    for lv in parts:
        F=lv+'_00_00'; E=X.ents(X.SCR+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F))
        for i,(n,par,q) in enumerate(E):
            if par<0 and re.match(r'o050[023]',n):
                d=next((x for x in E if x[1]==i and x[0]=='generic_dead_body'),None)
                if d:
                    m=re.search(rb'\$/[ -~]+?\.cmdl',d[2]); c=re.search(rb'\$/[ -~]+?\.cani',d[2])
                    if m and c: out.setdefault(m[0].decode().split('/')[-1][:-5],set()).add(c[0].decode().split('/')[-1][:-5])
    return out
def make(lv):
    F=lv+'_00_00'; OUT=R+'export_%s/game/obj/'%lv; os.makedirs(OUT,exist_ok=True); s=open(T+'obj_export.py',encoding='utf8').read()
    def sub(a,b,n=1):
        nonlocal s
        assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
    sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/%s/'"%F); sub('m02_00_00_00_legacy','%s_legacy'%F)
    sub("'m02_00_sec*/_cmn/*.cgpr'","'%s_sec*/_cmn/*.cgpr'"%lv); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/%s_sec*.cgpr'"%lv); sub('o2120|o2290|o2291|o0140','o3201')
    sub("if o.startswith('o0500')","if o.startswith('o050')"); sub("placements()['o0500'] if","[q for k in('o0500','o0502','o0503') for q in placements().get(k,[])] if")
    i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:i],'obj_export','exec'),g)
    DB=g['DB']; g['O'].clear(); g['O'].update({k:dict(m=g['p'](v)) for k,v in KINDS.get(lv,{}).items()})
    P=g['placements'](); body={}
    for k in('o0500','o0502','o0503'):
        for x in P.get(k,[]):
            if x.get('model'): body.setdefault(x['model'][:-5],set()).add(x['clip'][:-5])
    for b_,c_ in allposes().items():
        if b_ in body: body[b_]|=c_
    have=set(json.load(open(R+'NexusUE/Content/Ds/Data/objects.json')))
    for b,c in body.items():
        n='o0500_'+re.sub('^o0500_','',b)
        earlier=[q for q in ['m03_01','m03_02','m03_03'][:['m03_01','m03_02','m03_03'].index(lv)] if b in allposes([q])]
        lc=set(re.findall(r'_(a\d\d_\d{4})\.uasset',' '.join(os.listdir(R+'NexusUE/Content/Ds/obj/'+n)))) if os.path.isdir(R+'NexusUE/Content/Ds/obj/'+n) else set()
        if n in have and not earlier and not c<=lc: g['O'][n]=dict(m=DB+b,s=DB+'generic_dead_body',only=sorted(c|lc)); print('body',n,'is in the port with poses',sorted(lc),'- these parts need',sorted(c-lc),': exported again with all of them')
        elif n not in have and not earlier: g['O'][n]=dict(m=DB+b,s=DB+'generic_dead_body',only=sorted(c))
        elif earlier: print('body',n,'is in export_%s/game/obj already (clips there: the clips of that part)'%earlier[0])
    L=g['ents'](g['SCR']+'worlds/%s/_cmn/%s_legacy_instances.cgpr'%(F,F)); FOG={}
    for j,(n,par,q) in enumerate(L):
        if par<0 and re.match(r'o3(10[67]|5\d\d)_\d{4}$',n):
            kid={j}
            for q2,x in enumerate(L):
                if x[1] in kid: kid.add(q2)
            k=next((re.search(rb'fd_(m03[ -~]*?)\.cprt',L[q2][2]) for q2 in sorted(kid) if q2!=j and re.search(rb'fd_m03[ -~]*?\.cprt',L[q2][2])),None)
            FOG[n]=(k[1].decode(),'READ: FogDoor_Object child') if k else (FOGLEFT[n],'left over: '+('READ by elimination' if n=='o3522_2000' else 'ASSUMED'))
    def fog():
        F2=[]
        for n,(e,how) in FOG.items():
            with g['thing'](n):
             o=n[:5]; t=next(g['tr'](q) for m,par,q in L if m==n and par<0); _,mk,_=g['script'](o); cg=DD+'other/particles/fogdoors/_cmn/fd_%s.cgpr'%e; light=None
             if os.path.exists(cg):
                 E=g['ents'](cg); Lt=next((x for x in E if x[0].startswith('Point_fog')),None)
                 if Lt: gv=lambda h:g['bol_convert'].val(Lt[2],h); light=dict(pos=g['tr'](Lt[2])[9:12],colour=gv('f83cb4e5'),intensity=gv('4a3284f8'),range=gv('d311813a'),radius=gv('d6ab3c0b'))
             cp=DD+'effects/particles/fogdoors/_cmn/fd_%s.cprt'%e; b=open(cp,'rb').read(); tx=sorted({x.decode() for x in re.findall(rb'\$/[ -~]+?\.ctxr',b)})
             F2.append(dict(name=o,instance=n,effect='$/particles/fogdoors/****/fd_%s.cprt'%e,effect_from=how,mesh=None,placed=[dict(name=n,**g['place'](t))],markers=mk,light=light,
                 layers=sorted({x.decode() for x in re.findall(rb'fd_m03_[a-z0-9_ ]+:([0-9a-z_]+)',b)}),textures=tx,old_collision=[os.path.basename(x) for x in glob.glob(DD+'models/cp11demonssouls/model/obj/%s/hkx/_cmn/*_collision.cmsh'%o)],card_width_height_m=cardsize(cp)))
        return F2
    g['fog']=fog; return g,s[i:],OUT
if __name__=='__main__':
    for lv in sys.argv[1:] or ['m03_01','m03_02','m03_03']:
        g,main,OUT=make(lv); print('==',lv,list(g['O']),flush=True)
        a="for f in J['fog']: f['card_width_height_m']=list(fogsize.size(f['effect'].split('/')[-1][:-5]))"; assert a in main; main=main.replace(a,"pass")
        g['__name__']='__main__'; sys.argv=[sys.argv[0]]; exec(compile(main,'obj_export_main','exec'),g)
        J=json.load(open(OUT+'objects.json')); print('fog',[(f['instance'],f['effect'].split('/')[-1],f['card_width_height_m'],f['effect_from']) for f in J['fog']],'corpses',len(J['corpses']),flush=True)
        t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
