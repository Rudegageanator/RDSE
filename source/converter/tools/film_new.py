import sys,json,os,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
G='E:/DemonsSouls/source/nexus_ue/export_void/'; s=open(T+'film_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("OUT=R+'export_bol/film/'","OUT=R+'export_void/films/'"); sub("R+'export_bol/'+w","R+'export_void/'+w"); sub("w='film/sound/","w='films/sound/"); sub("clip='film/anim/","clip='films/anim/")
sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS={15:'scn000015_postphalanxreturn',25:'scn000025_crestfallenconversation'}")
sub("MODEL={","MODEL={'c7150':('characters/c7150_maideninblack','master','/Game/Ds/c7150/c7150_moves',None),\n ")
sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None")
sub("other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr","other/scripts/worlds/m01_00_00_00/_cmn/m01_00_everywhere.cgpr")
sub("90+film%10,shot//10*1000+i","97 if film==15 else 98,shot*100+i"); sub("(90+film%10)*10000+shot//10*1000+i","(97 if film==15 else 98)*10000+shot*100+i")
sub("'*.cani'));","'*.cani')); F=[x for x in F if not (i==15 and os.path.basename(x).startswith('a0030'))];")
sub("sh=next(x for x in shots if clip.startswith('a%04d'%x['shot'])); e['shot']","sh=next((x for x in shots if clip.startswith('a%04d'%x['shot'])),None)\n            if sh is None: continue\n            e['shot']")
g={'__name__':'f','__file__':T+'film_export.py'}; exec(compile(s,'film','exec'),g); O=g['OUT']; os.makedirs(O,exist_ok=True); J={}
S='E:/DemonsSouls/data/sound/sound/streams/'
for i,n in g['FILMS'].items():
    f=J[str(i)]=g['film'](i); k='scn%06d'%i
    for v,p in [(x,'vo') for x in glob.glob(S+'06_cutscene_vo/en/%s_vo*.at9'%k)]+[(x,'music') for x in glob.glob(S+'07_cutscene_music/%s*.at9'%k)]:
        w='films/sound/%s_%s.wav'%(k,p); f['sounds'].append(dict(name=p,part='voice' if p=='vo' else 'music',time=0,seconds=g['sound'](v,G+w),wav=w,source=v))
json.dump(dict(films=J),open(O+'film.json','w'))
for i,f in J.items():
    print(i,f['length'],[(s['shot'],s['start'],s['length'],s['dof']) for s in f['shots']])
    for k in('actors','sounds','effects','fades','signals','legacy_sounds','draw_settings'):
        print('==',k,len(f[k]))
        for x in f[k]: print('  ',str({a:(b if a not in('cam','path','source') else len(b)) for a,b in x.items()})[:260])
