import sys,json,os,glob; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
G='E:/DemonsSouls/source/nexus_ue/export_void/'; s=open(T+'film_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("OUT=R+'export_bol/film/'","OUT=R+'export_void/wake/'"); sub("R+'export_bol/'+w","R+'export_void/'+w"); sub("w='film/sound/","w='wake/sound/"); sub("clip='film/anim/","clip='wake/anim/")
sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS={10:'scn000010_posttutorialintro'}")
sub("MODEL={","MODEL={'c7150':('characters/c7150_maideninblack','master','/Game/Ds/c7150/c7150_moves',None),\n ")
sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None")
sub("other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr","other/scripts/worlds/m01_00_00_00/_cmn/m01_00_everywhere.cgpr")
sub("90+film%10,shot//10*1000+i","96,shot*10+i"); sub("(90+film%10)*10000+shot//10*1000+i","96*10000+shot*10+i")
g={'__name__':'f','__file__':T+'film_export.py'}; exec(compile(s,'film','exec'),g); O=g['OUT']; os.makedirs(O,exist_ok=True); f=g['film'](10)
for v,n in [(x,'vo') for x in glob.glob('E:/DemonsSouls/data/sound/sound/streams/06_cutscene_vo/en/scn000010_vo*.at9')]+[(x,'music') for x in glob.glob('E:/DemonsSouls/data/sound/sound/streams/07_cutscene_music/scn000010*.at9')]:
    w='wake/sound/scn000010_%s.wav'%n; f['sounds'].append(dict(name=n,part='voice' if n=='vo' else 'music',time=0,seconds=g['sound'](v,G+w),wav=w,source=v))
json.dump(dict(films={'10':f}),open(O+'film.json','w'))
N=dict(len=f['length'],shots=[dict(s=s['start'],l=s['length'],cam=[c[:11] for c in s['cam']]) for s in f['shots']],
 act=[dict(m=a['model'],a=a['asset'],s=a['start'],l=a['length'],p=a['pos'],r=a.get('replaces_object',0),**({'path':[p[1:] for p in a['path']]} if 'path' in a else {})) for a in f['actors'] if 'asset' in a],
 fade=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']],snd=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x])
OFF=48000.0
for h in N['shots']:
    for c in h['cam']: c[3]=round(c[3]-OFF,4)
for a in N['act']:
    a['p'][2]=round(a['p'][2]-OFF,2)
    for q in a.get('path',[]): q[2]=round(q[2]-OFF,2)
json.dump({'10':N},open(O+'film_add.json','w'))
if __name__=='__main__':
    for k in('shots','actors','sounds','effects','fades','signals','legacy_sounds','draw_settings','lights'):
        print('==',k,len(f[k]))
        for x in f[k]: print('  ',str({a:(b if a not in('cam','path') else len(b)) for a,b in x.items()})[:330])
