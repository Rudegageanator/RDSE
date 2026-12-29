import sys,os,json,re,glob
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'
OUT=R+'export_nexusdeep/game/obj/'; os.makedirs(OUT,exist_ok=True)
s=open(T+'obj_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/m01_00_00_00/'"); sub('m02_00_00_00_legacy','m01_00_00_00_legacy')
sub("'m02_00_sec*/_cmn/*.cgpr'","'m01_00_sec*/_cmn/*.cgpr'"); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/m01_00_sec*.cgpr'")
i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:i],'obj_export(nexusdeep)','exec'),g)
p=g['p']
KINDS={'o1100':dict(m=p('props/organic/o1100_old_one')),'o1101':dict(m=p('props/organic/o1101_old_one_birds')),'o1450':dict(m=p('props/deco/o1450_symbols')),
 'o1450_portal':dict(m=p('props/deco/o1450_nx_portal'),rigid=True),'o1460':dict(m=p('props/statue/o1460_sword')),'o1700':dict(m=p('weapons/wp_a_0251_soulbrandt'),rigid=True),
 'o1400':dict(m=p('props/foliage/o1400_tree_stump'),rigid=True),'o1401':dict(m=p('props/foliage/o1401_tree_branch'),rigid=True)}
def fogsize(f):
    import struct; b=open(f,'rb').read(); F=lambda i:struct.unpack_from('<f',b,i)[0]
    for q in range(300,700,4):
        if b[q+4:q+12]==struct.pack('<2f',.25,.25) and F(q)>0 and F(q-40)>0 and F(q-32)>0: return [round(F(q-40),3),round(F(q-32),3)]
if __name__=='__main__':
    g['O'].update(KINDS); have=set(os.listdir(R+'NexusUE/Content/Ds/obj')); L=sys.argv[1:] or list(KINDS); assert not set(L)&have,set(L)&have
    J=json.load(open(OUT+'objects.json')) if os.path.exists(OUT+'objects.json') else {'objects':{}}; bad=[]
    for o in L:
        try: J['objects'][o]=g['run'](o)
        except Exception: import traceback; bad.append(o); print(o,'FAILED',traceback.format_exc()[-900:],flush=True)
    J['note']='obj_export.py format (metres, Y up; Unreal place = (x,z,y)*100). Placements: map m01_00_00_00 (the Nexus stands 480 m lower in Unreal: z - 48000 cm).'
    J['fog']=[dict(name='o1500',kind='o1500',ent=1999,effect='fd_m01_00_oldone_entry',effect_file='effects/particles/fogdoors/_cmn/fd_m01_00_oldone_entry.cprt',card_width_height_m=fogsize(D+'effects/particles/fogdoors/_cmn/fd_m01_00_oldone_entry.cprt'),
        note='READ: entity 1999 = part o1500_0000 (the light wall, ラスボス_光の壁 point beside it); SetColiEnable(1999) in OnEvent_61_2 / 81_1_1 lets the walker through. Size READ from the effect by tools/gw_m04_obj.py fogsize rule')]
    J['corpses']=[]; json.dump(J,open(OUT+'objects.json','w'),indent=1); print('objects',sorted(J['objects']),'failed',bad,'ND_OBJ FINISHED')
