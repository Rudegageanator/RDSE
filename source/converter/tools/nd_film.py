import sys,os,json; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'
IDS=[1,3,4,5,6]; LV='nexusdeep'; G=R+'export_nexusdeep/game/'; OFF=48000.0
s=open(T+'lvf_film.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert s.count(a)==1,a; s=s.replace(a,b)
sub("FILMS={'m03_02':","FILMS={%r:%r,'m03_02':"%(LV,IDS))
sub('"other/scripts/worlds/%s/_cmn/%s_everywhere.cgpr"%(w,w)','"other/scripts/worlds/m01_00_00_00/_cmn/m01_00_everywhere.cgpr"')
sub("EV=[o for p in glob.glob(R0+'export_%s_0*/game/ev_add.json'%w) for L in json.load(open(p,encoding='utf-8'))['levels'].values() for o in L['obj']]",
    "import events_build as EB; EV=EB.level('m01_00_00_00')['obj']")
sub("if __name__=='__main__':","if __name__=='__lvf__':")
import char_skel as K, obj_export as OE; _load=K.load
def _skel(f,*a,**k):
    try: return _load(f,*a,**k)
    except ValueError: print('   skeleton read by obj_export.skel:',os.path.basename(f),flush=True); return OE.skel(f)
K.load=_skel
g={'__name__':'nd_film','__file__':T+'lvf_film.py'}; exec(compile(s,'lvf_film(nexusdeep)','exec'),g)
def credits():
    import film_export as F0; ST='E:/DemonsSouls/data/sound/sound/streams/05_cutscene_sfx/'; o={}
    for k in('good','bad'):
        w=G+'film/sound/credits_%s_ending.wav'%k; o[k]=F0.sound(ST+'pr_%s_ending_credit_sfx.at9'%k,w); print('credits',k,o[k],'s ->',w,flush=True)
    json.dump(dict(movies={k:'E:/DemonsSouls/data/videos/movies/credits_%s_ending.bk2'%k for k in o},sound_seconds=o,wav={k:'film/sound/credits_%s_ending.wav'%k for k in o}),open(G+'film/credits.json','w'),indent=1)
if __name__=='__main__' and sys.argv[1:]==['credits']: credits(); sys.exit(0)
if __name__=='__main__':
    os.makedirs(G+'film',exist_ok=True); g['make'](LV); credits()
    N=json.load(open(G+'film_add.json'))
    for k,f in N.items():
        for sh in f['shots']:
            for c in sh['cam']: c[3]=round(c[3]-OFF,4)
        for a in f['act']:
            a['p'][2]=round(a['p'][2]-OFF,2)
            for q in a.get('path',[]): q[2]=round(q[2]-OFF,2)
    json.dump(N,open(G+'film_add.json','w')); print('film_add.json: z - %.0f cm on'%OFF,{k:(round(v['len'],2),len(v['shots']),sorted({a['m'] for a in v['act']}),v['snd']) for k,v in N.items()}); print('ND_FILM FINISHED')
