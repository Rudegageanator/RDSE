import sys,os,json,re,struct,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
LV=sys.argv[1]; ONLY=sys.argv[2:]; OUT='E:/DemonsSouls/source/nexus_ue/export_%s/game/obj/'%LV; s=open(T+'obj_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/%s_00_00/'"%LV); sub('m02_00_00_00_legacy','%s_00_00_legacy'%LV)
sub("'m02_00_sec*/_cmn/*.cgpr'","'%s_sec*/_cmn/*.cgpr'"%LV); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/%s_sec*.cgpr'"%LV)
sub('o2120|o2290|o2291|o0140','o0140|o0141|o6244|o6245|o6460|o6461|o6462|o6440')
sub("if o.startswith('o0500')","if o.startswith('o050')"); sub("placements()['o0500'] if","[q for k in('o0500','o0501','o0502','o0503') for q in placements().get(k,[])] if")
i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:i],'obj_export','exec'),g)
p=g['p']; DB=g['DB']; X=g
def _model(path,_S=X['S']):
    b=open(path,'rb').read(); mats={}
    for m in re.finditer(rb'\$/[ -~]*?\.cmat',b):
        h=b.rfind(b'\x3b\x12\x9f\x82',0,m.start()+1)
        if h<0 or m.start()-h>8: continue
        ok=[ln for ln in range(1,200) if b[h-ln-1]==ln and b[h-ln-2]==ln+1 and all(32<=c<127 for c in b[h-ln:h])] or [ln for ln in range(1,100) if b[h-ln-1]==ln and all(32<=c<127 for c in b[h-ln:h])][:1]
        if ok: mats[b[h-ok[0]:h].decode()]=m.group(0).decode()
    meshes=[m.group(0).decode() for m in re.finditer(rb'\$/[ -~]*?\.cmsh',b)]
    gg=[x for x in meshes if not re.search('shadow|collision|occluder|proxy',x.split('/')[-1])]
    return (gg[0] if gg else None),mats,meshes
X['S'].model=_model
MOD={'m06_00':{'o2304':'transport/o2304_carriages','o6000':'lever/o6000_geardrive','o6010':'arch/doors/o6010_gate_spikes','o6020':'lever/o6020_lift_lever','o6040':'lever/o6040_lift_lever2',
        'o6050':'lever/o6050_water_spout','o6060':'lever/o6060_water_wheel','o6110':'lever/o6110_water_lift','o6130':'lever/o6130_official_lift','o6140':'lever/o6140_official_lift2',
        'o6150':'lever/o6150_coaltrain','o6181':'arch/scaff/o6181_plank','o6190':'rocks/o6190_rock','o6350':'organic/o6350_sft_forge_lava'},
     'm06_01':{'o6020':'lever/o6020_lift_lever','o6111':'lever/o6111_water_lift2','o6200':'architecture/scaffolding/o6200_ladder','o6201':'tools/o6201_minecart_full','o6202':'characters/o6202_wisp',
        'o6203':'tools/o6203_minecart_half_full','o6204':'tools/o6204_minecart_half_empty','o6210':'architecture/scaffolding/o6210_ladder2'},
     'm06_02':{'o6202':'characters/o6202_wisp','o6440':('debris/o6440_bricks','o6440_static'),'o6460':('destructibles/o6460_brokenpillar_01','o6460_brokenpillar_havok'),'o6461':'destructibles/o6461','o6462':'destructibles/o6462',
        'o6465':'debris/o6465_drag_swordpath_rubble','o6700':'siege/o6700_drag_ballista','o6702':'siege/o6702_drag_basebroke','o9985':'siege/o9985_ballistaarrow_large'}}[LV]
FOG={'m06_00':{'o6511':('armor_spider_entry','ASSUMED: o25x1 = boss entry, o25x3 = boss exit as in 1-1 / 1-2'),'o6512':('armor_spider_exit','ASSUMED as above'),'o6800':('first_lever_gate','READ: legacy o6800_0000 holds it'),
        'o6801':{1112:('sec08_forge_entry','READ: legacy o6801_0000 holds it; 1113 is o6801_0001 by place, so 1112 is o6801_0000'),1113:('sec13_scaffolding_quarters','READ: legacy o6801_0001 holds it, same place as entity 1113')}},
     'm06_01':{'o6521':('flameluker_entry','ASSUMED: entry / exit as in 1-1'),'o6522':('flameluker_exit','ASSUMED as above'),'o6602':('sec06_chasm_lower','READ: legacy o6602_1000 holds it, 0.5 m from entity 1241'),
        'o6601':('sec08_lavatubes','ASSUMED: the only fog effect of m06_01 left over')},
     'm06_02':{'o6531':('dragongod_entry','ASSUMED: the only fog effect of m06_02')}}[LV]
O=X['O']; O.clear()
for k,v in MOD.items(): O[k]=dict(m=p('props/'+v[0],v[1]) if isinstance(v,tuple) else p('props/'+v))
LO=set(json.load(open('E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/objects.json')))
P=X['placements'](); body={}
for k in('o0500','o0501','o0502','o0503'):
    for x in P.get(k,[]):
        if x.get('model'): body.setdefault(x['model'][:-5],set()).add(x['clip'][:-5])
for b,c in body.items():
    n='o0500_'+re.sub('^o0500_','',b)
    if n not in LO: O[n]=dict(m=DB+b,s=DB+'generic_dead_body',only=sorted(c))
def size(n): import fogsize; return list(fogsize.size('fd_%s_%s'%(LV,n)))
def fog():
    import events_build as E,math
    L=E.level(LV+'_00_00'); F=[]
    for o,v in FOG.items():
        per=v if isinstance(v,dict) else {e['id']:v for e in L['obj'] if e['n']==o}
        _,mk,_=X['script'](o); first=None
        for ent,(n,why) in per.items():
            with X['thing'](n):
             cg=X['R']+'other/particles/fogdoors/_cmn/fd_%s_%s.cgpr'%(LV,n); light=None
             if os.path.exists(cg):
                 En=X['ents'](cg); Lp=next(x for x in En if x[0].startswith('Point_fog')); gv=lambda h:X['bol_convert'].val(Lp[2],h); light=dict(pos=X['tr'](Lp[2])[9:12],colour=gv('f83cb4e5'),intensity=gv('4a3284f8'),range=gv('d311813a'),radius=gv('d6ab3c0b'))
             b=open(X['R']+'effects/particles/fogdoors/_cmn/fd_%s_%s.cprt'%(LV,n),'rb').read(); e=next((x for x in L['obj'] if x['id']==ent),None)
             d=dict(name=o,entity=ent,effect='$/particles/fogdoors/****/fd_%s_%s.cprt'%(LV,n),which=why,mesh=None,map_pos=e and e['pos'],placed=[q for q in P.get(o,[]) if e is None or math.dist(q['ue_pos_cm'],e['pos'])<300] or P.get(o,[]),markers=mk,light=light,
                    layers=sorted({x.decode() for x in re.findall(rb'fd_%s_[a-z0-9_]+:([0-9a-z_]+)'%LV.encode(),b)}),textures=sorted({x.decode() for x in re.findall(rb'\$/[ -~]+?\.ctxr',b)}),card_width_height_m=size(n),
                    old_collision=[os.path.basename(x) for x in glob.glob(X['R']+'models/cp11demonssouls/model/obj/%s/*/_cmn/*.cmsh'%o)])
             F.append(d)
    return F
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); J=json.load(open(OUT+'objects.json')) if os.path.exists(OUT+'objects.json') else {'objects':{}}; bad=[]
    print('kinds',list(O),flush=True)
    for o in ONLY or list(O):
        try: J['objects'][o]=X['run'](o)
        except Exception: import traceback; bad.append(o); print(o,'FAILED',traceback.format_exc()[-900:],flush=True)
    J['note']='metres, Y up, as in the original files and in the .glb; Unreal place = (x,z,y)*100 (ue_* fields). bone_local boxes are in the bind-pose space of the bone, original axes. fog: one entry per fog wall (entity), card size per entry.'
    J['fog']=fog(); J['corpses']=[x for k in('o0500','o0501','o0502','o0503') for x in P.get(k,[]) if x.get('model')]; J['failed']=bad
    json.dump(J,open(OUT+'objects.json','w'),indent=1); print('objects',len(J['objects']),'fog',[(f['name'],f['entity'],f['card_width_height_m']) for f in J['fog']],'failed',bad,flush=True)
    t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
