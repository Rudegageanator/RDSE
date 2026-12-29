import sys,os,json,re,glob,struct; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
R='E:/DemonsSouls/source/nexus_ue/'; FX='E:/DemonsSouls/data/effects/particles/fogdoors/_cmn/'
from fogsize import size as fogsize
D='props/arch/doors/'
CFG={'m02_02':dict(fog={'o2531':'penetrator_entry','o2533':'penetrator_exit','o2534':'sec10_archbridge_ext'},
       obj=lambda p:{'o2300':dict(m=p(D+'o2300_gate_largewood')),'o2303':dict(m=p('props/lever/o2303_conveyor')),'o2304':dict(m=p('props/transport/o2304_carriages')),
        'o2320':dict(m=p('props/foliage/o2320_hayballs')),'o2321':dict(m=p(D+'o2321_gate_cell')),'o2322':dict(m=p('props/transport/o2322_cart')),'o2324':dict(m=p('props/foliage/o2324_hayball')),
        'o2325':dict(m=p(D+'o2325_gate_2cell')),'o2326':dict(m=p('props/foliage/o2326_hayball')),'o2701':dict(m=p('props/architecture/stairs/o2701_sladder')),
        'o2195':dict(m='cp11demonssouls/model/obj/o2195/sib/_cmn/o2195',rigid=True)}),
     'm02_03':dict(fog={'o2541':'allant_entry'},
       obj=lambda p:{'o2455':dict(m=p('props/lever/o2455_dregling_elevator')),'o2480':dict(m=p('props/lever/o2480_elevator')),'o2471':dict(m='cp11demonssouls/model/obj/o2471/sib/_cmn/o2471')})}
def load(lv):
    OUT=R+'export_%s/game/obj/'%lv; os.makedirs(OUT,exist_ok=True); s=open(T+'obj_export.py',encoding='utf8').read(); W={k:fogsize('fd_%s_%s'%(lv,v)) for k,v in CFG[lv]['fog'].items()}
    def sub(a,b,n=1):
        nonlocal s
        assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
    sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/%s_00_00/'"%lv); sub('m02_00_00_00_legacy','%s_00_00_legacy'%lv)
    sub("'m02_00_sec*/_cmn/*.cgpr'","'%s_sec*/_cmn/*.cgpr'"%lv); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/%s_sec*.cgpr'"%lv); sub('o2120|o2290|o2291|o0140','o0140'); sub("fd_m02_00_%s","fd_"+lv+"_%s",3); sub('fd_m02_00_[a-z0-9_]+:','fd_%s_[a-z0-9_]+:'%lv)
    s=re.sub(r"(?m)^FOG=.*$","FOG=%r"%CFG[lv]['fog'],s)
    sub("if o.startswith('o0500')","if o.startswith('o050')"); sub("placements()['o0500'] if","[q for k in('o0500','o0502','o0503') for q in placements().get(k,[])] if")
    i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe'}; exec(compile(s[:i],'obj_export','exec'),g)
    DB=g['DB']; g['O'].clear(); g['O'].update(CFG[lv]['obj'](g['p'])); P=g['placements'](); body={}
    for k in('o0500','o0502','o0503'):
        for x in P.get(k,[]):
            if x.get('model'): body.setdefault(x['model'][:-5],set()).add(x['clip'][:-5])
    live=set(json.load(open(R+'NexusUE/Content/Ds/Data/objects.json')))|set(os.listdir(R+'NexusUE/Content/Ds/obj'))
    for b,c in body.items():
        n='o0500_'+re.sub('^o0500_','',b)
        if n not in live: g['O'][n]=dict(m=DB+b,s=DB+'generic_dead_body',only=sorted(c))
    return g,s[i:],OUT,W,body
import bol_scene as _S, char_mesh as _C
_model=_S.model
def model(f):
    g,mt,x=_model(f); m=_C.read('E:/DemonsSouls/data/models/'+g[2:].replace('/****/','/_cmn/'))
    for n,*_ in m['subs']:
        if n not in mt:
            k=[q for q in mt if len(q)>20 and n.endswith(q)]
            if len(k)==1: mt[n]=mt[k[0]]; print('   material name joined by its end',n,'<-',k[0])
    return g,mt,x
_S.model=model
if __name__=='__main__':
    lv=sys.argv[1]; g,main,OUT,W,body=load(lv); print(lv,'fog sizes',W,'bodies',{k:sorted(v) for k,v in body.items()},'export',list(g['O']),flush=True)
    sys.argv=[sys.argv[0]]+sys.argv[2:]; g['__name__']='__main__'; exec(compile(main,'obj_export_main','exec'),g)
    t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
