import sys,os,json,shutil; R='E:/DemonsSouls/source/nexus_ue/'; T=R+'tools/'; D='E:/DemonsSouls/data/'
DATA=R+'NexusUE/Content/Ds/Data/film.json'; OUT=R+'export_void/tut/film_80200.json'
def build():
    s=open(T+'film_all.py',encoding='utf8').read(); s=s[:s.index("if __name__")]
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    sub("ROOM={'m02'","ROOM={'m08_02':D+'other/scripts/worlds/m08_02_00_00/_cmn/m08_02_everywhere.cgpr','m02'")
    sub("SRC={'20001'","SRC={'80200':('export_void/tut/film/film.json','m08_02')}\n_SRC={'20001'")
    sub("dict(c7150='characters/c7150_maideninblack',","dict(c6050='characters/c6050_dragongod',c7150='characters/c7150_maideninblack',")
    sub("open(V+'films_all.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%OUT)
    sub("open(R+'out/film_fx_missing.txt','w',newline='\\n')","open(R+'out/film_fx_missing_80200.txt','w',newline='\\n')")
    g={'__name__':'drg_film','__file__':T+'film_all.py'}; exec(compile(s,'film_all_80200','exec'),g); g['build']()
def join():
    A=json.load(open(OUT,encoding='utf8')); J=json.load(open(DATA)); os.makedirs(R+'out/bak_dragon',exist_ok=True); b=R+'out/bak_dragon/film.json'
    if not os.path.exists(b): shutil.copy2(DATA,b)
    keep={k:json.dumps(v) for k,v in J.items()}; J.update(A['films']); assert all(json.dumps(J[k])==v for k,v in keep.items() if k not in A['films'])
    json.dump(J,open(DATA+'.new','w'),separators=(',',':')); os.replace(DATA+'.new',DATA); n=0; S=R+'NexusUE/Content/Ds/film_snd/'
    for f in A['sounds']:
        t=S+os.path.basename(f)
        if not os.path.exists(t) or os.path.getsize(t)!=os.path.getsize(f): shutil.copy2(f,t); n+=1
    print('joined',sorted(A['films']),'film.json',os.path.getsize(DATA)>>10,'KB, sounds copied',n)
if __name__=='__main__': join() if '--join' in sys.argv else build()
