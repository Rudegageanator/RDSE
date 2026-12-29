import sys,json,os; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); import film_export as F, builtins
G='E:/DemonsSouls/source/nexus_ue/export_b12/game/'; s=open(T+'film_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("OUT=R+'export_bol/film/'","OUT=R+'export_b12/game/film/'"); sub("R+'export_bol/'+w","R+'export_b12/game/'+w")
sub("open(R+'export_bol/enemy/%s/parts.json'%m)","open(next(p for p in(R+'export_b12/game/enemy/%s/parts.json'%m,R+'export_bol/enemy/%s/parts.json'%m) if os.path.exists(p)))")
sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS={20100:'scn020100_towerknightintro',20101:'scn020101_archdemondooropen'}")
sub("MODEL={","MODEL={'c5010':('characters/c5010_towerknight','master','/Game/Ds/c5010/c5010_moves',None),'c2080':('characters/c2080_fatofficial','master','/Game/Ds/c2080/c2080_moves',None),'o2900':('props/arch/doors/o2900_XX','o2900','/Game/Ds/obj/o2900',1270),")
sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None"); import glob; q=[x.replace('\\','/') for x in glob.glob('E:/DemonsSouls/data/animations/props/**/o2900*/_cmn/*.cskl',recursive=True)]; print(q); sub('props/arch/doors/o2900_XX',q[0].split('/data/animations/')[1].rsplit('/_cmn',1)[0])
sub("move=m in('c5130','c2000','c2010')","move=m in('c5130','c2000','c2010','c2080','c5010')")
sub("%(film,m,i,90+film%10,shot//10*1000+i)","%(film,m,i,92+film%10,CUT(shot)+i)"); sub("(90+film%10)*10000+shot//10*1000+i","(92+film%10)*10000+CUT(shot)+i"); sub("def string(v)","CUT=lambda s:s//10*1000+s%10*100\ndef string(v)")
g={'__name__':'f','__file__':T+'film_export.py'}; exec(compile(s,'film','exec'),g); os.makedirs(g['OUT'],exist_ok=True); J=dict(note='same layout as export_bol/film/film.json',films={})
import re
for m in('o2900',): import char_skel as K; k=K.load(q[0]); print('o2900 bones',list(zip(k['name'],k['parent']))[:12])
for i in g['FILMS']:
    f=g['film'](i); J['films'][str(i)]=f; print(i,f['length'],'s shots',[(s['shot'],s['start'],s['length']) for s in f['shots']],'actors',len(f['actors']),'effects',[(e['time'],e.get('effect') or e.get('legacy_effect'),e.get('at')) for e in f['effects']],'lights',len(f['lights']),'sounds',[(s['name'],s.get('seconds'),s['time']) for s in f['sounds']],'fades',[(x['kind'],x['time'],x['seconds'],x['cut_off']) for x in f['fades']],'signals',[(x['time'],x['broadcast']) for x in f['signals']],flush=True)
A=[a['asset'] for f in J['films'].values() for a in f['actors'] if 'asset' in a]; assert len(A)==len(set(A)); json.dump(J,open(g['OUT']+'film.json','w'))
R=lambda v,n=2:[round(x,n) for x in v]; N={}
for k,f in J['films'].items():
    N[k]=dict(len=f['length'],shots=[dict(s=s['start'],l=s['length'],cam=[c[:11] for c in s['cam']]) for s in f['shots']],
     act=[dict(m=a['model'],a=a['asset'],s=a['start'],l=a['length'],p=a['pos'],r=a.get('replaces_object',0),**({'path':[p[1:] for p in a['path']]} if 'path' in a else {})) for a in f['actors'] if 'asset' in a],
     fade=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']],snd=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x])
json.dump(N,open(G+'film_add.json','w')); print({k:(v['len'],len(v['act']),v['fade'],v['snd'],{a['m'] for a in v['act']},{a['r'] for a in v['act']}) for k,v in N.items()})
