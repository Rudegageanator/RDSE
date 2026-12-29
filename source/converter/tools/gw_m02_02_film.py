import sys,json,os,glob,re; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R0='E:/DemonsSouls/source/nexus_ue/'
lv=sys.argv[1]; G=R0+'export_%s/game/'%lv; FL={'m02_02':{20201:'scn020201_penetratorintro',20202:'scn020202_woodgateslam',20204:'scn020204_penetratorfogdoor'},'m02_03':{20300:'scn020300_bluedragonintro',20302:'scn020302_oldkingallantintro'}}[lv]
ED=[G+'enemy/',R0+'export_m02_02/game/enemy/',R0+'export_b12/game/enemy/',R0+'export_bol/enemy/']
s=open(T+'film_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("OUT=R+'export_bol/film/'","OUT=%r"%(G+'film/')); sub("R+'export_bol/'+w","%r+w"%G)
sub("open(R+'export_bol/enemy/%s/parts.json'%m)","open(next(p+'%%s/parts.json'%%m for p in %r if os.path.exists(p+'%%s/parts.json'%%m)))"%ED)
sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS=%r"%FL)
sub("MODEL={","MODEL={'c5020':('characters/c5020_penetrator','master','/Game/Ds/c5020/c5020_moves',None),'c2080':('characters/c2080_fatofficial','master','/Game/Ds/c2080/c2080_moves',None),'c5120':('characters/c5120_bluedragon','master','/Game/Ds/c5120/c5120_moves',None),'c7230':('characters/c7230_falsekingallant','master','/Game/Ds/c7230/c7230_moves',None),'o2300':('props/arch/doors/o2300_gate_largewood','o2300','/Game/Ds/obj/o2300',1440),'o2471':('cp11demonssouls/model/obj/o2471/sib','master','/Game/Ds/obj/o2471',1711),")
sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None")
sub("for g in guids(rest,'bd96a5a8')]; assert len(clip)==1; clip=","for g in guids(rest,'bd96a5a8') if g in by]\n        if len(clip)!=1: SKIPPED.append(name); continue\n        clip=")
sub("def events(n,shots):","SKIPPED=[]\ndef events(n,shots):")
sub("        for g in guids(rest,'bdb6a3ab'):\n","        for g in guids(rest,'bdb6a3ab'):\n            if g not in by and not any(x[0][0]==g for x in N): SKIPPED.append((name,'track')); continue\n")
sub("move=m in('c5130','c2000','c2010')","move=m in('c5130','c2000','c2010','c2080','c5020','c5120','c7230')")
sub("%(film,m,i,90+film%10,shot//10*1000+i)","%(film,m,i,92+film%10,CUT(shot)+i)"); sub("(90+film%10)*10000+shot//10*1000+i","(92+film%10)*10000+CUT(shot)+i"); sub("def string(v)","CUT=lambda s:s//10*1000+s%10*100\ndef string(v)")
g={'__name__':'f','__file__':T+'film_export.py'}; exec(compile(s,'film','exec'),g); os.makedirs(g['OUT'],exist_ok=True); J=dict(note='same layout as export_bol/film/film.json',films={})
import char_skel as K
for m in('o2300','o2471'):
    k=K.load(glob.glob(g['AN']+g['MODEL'][m][0]+'/_cmn/*.cskl')[0]); print(m,'bones',k['name'][:8],flush=True)
    if g['MODEL'][m][1] not in k['name']: g['MODEL'][m]=(g['MODEL'][m][0],k['name'][0])+g['MODEL'][m][2:]; print('  body bone ->',k['name'][0])
bad=[]
for i in g['FILMS']:
    try: f=g['film'](i)
    except Exception: import traceback; bad.append(i); print(i,'FAILED',traceback.format_exc()[-700:],flush=True); continue
    J['films'][str(i)]=f; print(i,f['length'],'s shots',[(x['shot'],x['start'],x['length']) for x in f['shots']],'actors',len(f['actors']),'points',sum(1 for a in f['actors'] if a.get('point')),'effects',len(f['effects']),'lights',len(f['lights']),'sounds',[(x['name'],x.get('seconds'),x['time']) for x in f['sounds']],'fades',[(x['kind'],x['time'],x['seconds'],x['cut_off']) for x in f['fades']],'signals',[(x['time'],x['broadcast']) for x in f['signals']],flush=True)
A=[a['asset'] for f in J['films'].values() for a in f['actors'] if 'asset' in a]; assert len(A)==len(set(A)); json.dump(J,open(g['OUT']+'film.json','w'))
Rr=lambda v,n=2:[round(x,n) for x in v]; N={}
for k,f in J['films'].items():
    N[k]=dict(len=f['length'],shots=[dict(s=x['start'],l=x['length'],cam=[c[:11] for c in x['cam']]) for x in f['shots']],
     act=[dict(m=a['model'],a=a['asset'],s=a['start'],l=a['length'],p=a['pos'],r=a.get('replaces_object',0),**({'path':[p[1:] for p in a['path']]} if 'path' in a else {})) for a in f['actors'] if 'asset' in a],
     fade=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']],snd=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x])
print('events left out (clip not in the .caws)',g['SKIPPED']); json.dump(N,open(G+'film_add.json','w')); print({k:(v['len'],len(v['act']),v['fade'],v['snd'],sorted({a['m'] for a in v['act']}),sorted({a['r'] for a in v['act']})) for k,v in N.items()},'failed',bad)
