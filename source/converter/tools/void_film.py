import sys,json,os,re,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
G='E:/DemonsSouls/source/nexus_ue/export_void/'; s=open(T+'film_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("OUT=R+'export_bol/film/'","OUT=R+'export_void/film/'"); sub("R+'export_bol/'+w","R+'export_void/'+w")
sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS={80000:'scn080000_voidwalk'}")
sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None")
sub("other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr","other/scripts/worlds/m08_00_00_00/m08_00_void/_cmn/m08_00_void.cgpr"); sub("if cur==nm and g and","if g and")
sub("90+film%10,shot//10*1000+i","95,shot//10*1000+i"); sub("(90+film%10)*10000","95*10000")
g={'__name__':'f','__file__':T+'film_export.py'}; exec(compile(s,'film','exec'),g); os.makedirs(g['OUT'],exist_ok=True)
f=g['film'](80000)
for v in glob.glob('E:/DemonsSouls/data/sound/sound/streams/06_cutscene_vo/en/scn080000_vo*.at9'): w='film/sound/scn080000_vo.wav'; f['sounds'].append(dict(name='vo',part='voice',time=0,seconds=g['sound'](v,G+w),wav=w,source=v))
json.dump(dict(films={'80000':f}),open(g['OUT']+'film.json','w'))
for k in('shots','actors','sounds','effects','fades','signals','legacy_sounds','draw_settings','lights'):
    print('==',k,len(f[k]))
    for x in f[k]: print('  ',str({a:(b if a not in('cam','path') else len(b)) for a,b in x.items()})[:420])
