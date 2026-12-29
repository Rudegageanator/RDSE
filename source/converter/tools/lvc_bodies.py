import sys,os,json,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
NM=json.load(open(T+'lv_names.json')); PARTS=[p for p in NM if os.path.exists('E:/DemonsSouls/source/nexus_ue/export_%s/scene.json'%p)]
s=open(T+'bodies11.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/body/'","OUT='E:/DemonsSouls/source/nexus_ue/export_corpse_worlds/body/'")
sub("RES={}; MESH={}; bad=[]","RES={}; MESH={}; bad=[]; made={}")
sub("for lv,E,G in(('Boletaria','export_bol/','/Game/Boletaria'),('Tutorial','export_tut/','/Game/Tutorial')):","for lv,E,G in[(NM[p],'export_%s/'%p,'/Game/'+NM[p]) for p in PARTS]:")
sub("names={q:d['cmat'] for q,d in sc['mats'].items()}; made={}; rows=[]; hide=[]","names={q:d['cmat'] for q,d in sc['mats'].items()}; rows=[]; hide=[]")
sub("T=P.tree(glob.glob(B.D+'other/scripts/worlds/'+r[:6]+'_00_00/'+r+'/_cmn/'+r+'.cgpr')[0])","T=P.tree((glob.glob(B.D+'other/scripts/worlds/'+r[:6]+'_00_00/'+r+'/_cmn/'+r+'.cgpr')+glob.glob(B.D+'other/scripts/worlds/'+r[:6]+'_00_00/_cmn/'+r+'.cgpr'))[0])")
sub("MESH.setdefault(n,dict(slots=sorted(used),mi=G+'/MI/',new=miss))","MESH.setdefault(n,dict(slots=sorted(used),mi=[G+'/MI/','/Game/Boletaria/MI/'],new=miss,first=lv))")
import obj_export as OE; fs=open(T+'obj_export.py',encoding='utf8').read(); fs=fs[fs.index('def skel(f):'):fs.index('def tr(q):')]; a="assert abs(k['scale']-1).max()<1e-3,'bind scale'; "; assert a in fs
exec(fs.replace(a,''),OE.__dict__)
g={'__name__':'lvc_bodies','NM':NM,'PARTS':PARTS}; exec(compile(s,'bodies11(lvc)','exec'),g)
J=json.load(open(g['OUT']+'bodies.json')); print({k:(len(v['place']),len(v['hide'])) for k,v in J['levels'].items()},'meshes',len(J['meshes']),'with materials not in the part',{k:v['new'] for k,v in J['meshes'].items() if v['new']})
