import sys,os,json,re; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
OUT='E:/DemonsSouls/source/nexus_ue/export_b12/game/obj/'; s=open(T+'obj_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/m02_01_00_00/'"); sub('m02_00_00_00_legacy','m02_01_00_00_legacy')
sub("'m02_00_sec*/_cmn/*.cgpr'","'m02_01_sec*/_cmn/*.cgpr'"); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/m02_01_sec*.cgpr'"); sub('o2120|o2290|o2291|o0140','o0140'); sub("fd_m02_00_%s","fd_m02_01_%s",3); sub('fd_m02_00_[a-z0-9_]+:','fd_m02_01_[a-z0-9_]+:')
s=re.sub(r"(?m)^FOG=.*$","FOG={'o2521':'tower_knight_entry','o2523':'tower_knight_exit','o2554':'bridge_second_tower'}",s)
sub("if o.startswith('o0500')","if o.startswith('o050')"); sub("placements()['o0500'] if","[q for k in('o0500','o0502','o0503') for q in placements()[k]] if")
i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:i],'obj_export','exec'),g)
D='props/arch/doors/'; DB=g['DB']; CC='E:/DemonsSouls/data/animations/cinematics/scn020101_archdemondooropen/animation/_cmn/'; g['CS']=CC
g['O'].clear(); g['O'].update({'o2600':dict(m=g['p'](D+'o2600_gate_wood')),'o2602':dict(m=g['p'](D+'o2602_door_green')),'o2900':dict(m=g['p'](D+'o2900_door_strong'),cs=['a0020_o2900_1000','a0025_o2900_1000','a0030_o2900_1000'])})
P=g['placements'](); body={}
for k in('o0500','o0502','o0503'):
    for x in P[k]: body.setdefault(x['model'][:-5],set()).add(x['clip'][:-5])
for b,c in body.items(): g['O']['o0500_'+re.sub('^o0500_','',b)]=dict(m=DB+b,s=DB+'generic_dead_body',only=sorted(c))
if __name__=='__main__':
    print({k:v for k,v in body.items()}); g['__name__']='__main__'; exec(compile(s[i:],'obj_export_main','exec'),g)
    t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
