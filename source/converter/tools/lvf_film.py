import sys,json,os,glob,re,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R0='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'
AN=D+'animations/'; ST=D+'sound/sound/streams/'
FILMS={'m03_02':[30200,30201,30202,30203],'m03_03':[30300],'m04_00':[40000,40001,40002,40003],'m04_01':[40100,40101],'m04_02':[40201],
 'm05_00':[50000],'m05_02':[50200],'m06_00':[60000,60001],'m06_01':[60100],'m06_02':[60200,60201]}
WORLD={'m02':'m02','m03':'m03','m04':'m04','m05':'m05','m06':'m06'}
ED=lambda lv:[R0+'export_%s/game/enemy/'%lv]+sorted(glob.glob(R0+'export_m0*/game/enemy/'))+[R0+'export_b12/game/enemy/',R0+'export_bol/enemy/',R0+'export_void/tut/']
def folder(i): return os.path.basename(glob.glob(AN+'cinematics/scn%06d_*'%i)[0])
CHARS={d[:5]:d for d in os.listdir(AN+'characters')}
def parts_json(lv,m): return next((p+m+'/parts.json' for p in ED(lv) if os.path.exists(p+m+'/parts.json')),None)
OBJ={}
for f in sorted(glob.glob(R0+'export_*/game/obj/objects.json'))+[R0+'export_bol/obj/objects.json']:
    if not os.path.exists(f): continue
    J=json.load(open(f,encoding='utf-8')); J=J.get('objects',J)
    for k,v in J.items():
        if isinstance(v,dict) and v.get('skinned') and k not in OBJ: OBJ[k]=v
def obj_skel(o):
    v=OBJ[o]; c=[x.replace('\\','/') for x in glob.glob(AN+'props/**/%s/_cmn/*.cskl'%v['model'],recursive=True)+glob.glob(AN+'cp11demonssouls/model/obj/%s/**/*.cskl'%o,recursive=True)]
    return c[0].split('/animations/')[1].rsplit('/_cmn',1)[0] if c and '/_cmn/' in c[0] else (c[0].split('/animations/')[1].rsplit('/',1)[0] if c else None)
def steady():
    import char_anim as A, numpy as np
    if getattr(A,'_steady',0): return
    old=A.load; A._steady=1
    def load(f,*a,**k):
        r=old(f,*a,**k); q=r['quat']; bad=~(abs(np.linalg.norm(q,axis=-1)-1)<.01)
        if bad.any():
            q=q.copy()
            for b in np.where(bad.any(0))[0]:
                good=np.where(~bad[:,b])[0]
                for i in np.where(bad[:,b])[0]: q[i,b]=q[good[max(0,np.searchsorted(good,i)-1)],b] if len(good) else [0,0,0,1]
            r=dict(r,quat=q); print('   turn keys held:',os.path.basename(f),int(bad.sum()),'of',bad.size,flush=True)
        return r
    A.load=load
def streams(i,G):
    out=[]
    for v,p in [(x,'vo') for x in glob.glob(ST+'06_cutscene_vo/en/scn%06d_vo*.at9'%i)]+[(x,'music') for x in glob.glob(ST+'07_cutscene_music/scn%06d_music*.at9'%i)]:
        import film_export as F0
        w='film/sound/scn%06d_%s.wav'%(i,p); os.makedirs(G+'film/sound',exist_ok=True); out.append(dict(name=p,part='voice' if p=='vo' else 'music',time=0,seconds=F0.sound(v,G+w),wav=w,source=v))
    return out
def game_layout(J):
    N={}
    for k,f in J['films'].items():
        N[k]=dict(len=f['length'],shots=[dict(s=x['start'],l=x['length'],cam=[c[:11] for c in x['cam']]) for x in f['shots']],
         act=[dict(m=a['model'],a=a['asset'],s=a['start'],l=a['length'],p=a['pos'],r=a.get('replaces_object',0),**({'path':[p[1:] for p in a['path']]} if 'path' in a else {})) for a in f['actors'] if 'asset' in a],
         fade=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']],snd=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x])
    return N
def vo_only(lv):
    G=R0+'export_%s/game/'%lv; f=G+'film/film.json'; J=json.load(open(f))
    for x in(f,G+'film_add.json'):
        if not os.path.exists(x+'.before_vo'): shutil.copyfile(x,x+'.before_vo')
    for k,fl in J['films'].items():
        fl['sounds']=[s for s in fl['sounds'] if s.get('part') not in('voice','music') or 'wav' not in s]+streams(int(k),G); print(lv,k,[(s['name'],s.get('seconds')) for s in fl['sounds'] if 'wav' in s],flush=True)
    json.dump(J,open(f,'w')); N=json.load(open(G+'film_add.json'))
    for k,v in game_layout(J).items(): N[k]['snd']=v['snd']
    json.dump(N,open(G+'film_add.json','w'))
def make(lv):
    G=R0+'export_%s/game/'%lv; ids=FILMS[lv]; FL={i:folder(i) for i in ids}; w=lv[:3]; steady()
    s=open(T+'film_export.py',encoding='utf8').read()
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    sub("OUT=R+'export_bol/film/'","OUT=%r"%(G+'film/')); sub("R+'export_bol/'+w","%r+w"%G)
    sub("open(R+'export_bol/enemy/%s/parts.json'%m)","open(PJ(m))")
    sub("FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}","FILMS=%r"%FL)
    sub("other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr","other/scripts/worlds/%s/_cmn/%s_everywhere.cgpr"%(w,w))
    sub("e['broadcast']=string(F['a6f8707f'])","e['broadcast']=string(F['a6f8707f']) if 'a6f8707f' in F else ''; e['raw']={a:v.hex() for a,v in F.items()} if not e['broadcast'] else None")
    sub("for g in guids(rest,'bd96a5a8')]; assert len(clip)==1; clip=","for g in guids(rest,'bd96a5a8') if g in by]\n        if len(clip)!=1: SKIPPED.append(name); continue\n        clip=")
    sub("def events(n,shots):","SKIPPED=[]; FAILED=[]\ndef events(n,shots):")
    sub("        for g in guids(rest,'bdb6a3ab'):\n","        for g in guids(rest,'bdb6a3ab'):\n            if g not in by and not any(x[0][0]==g for x in N): SKIPPED.append((name,'track')); continue\n")
    sub("sh=next(x for x in shots if clip.startswith('a%04d'%x['shot'])); e['shot']","sh=next((x for x in shots if clip.startswith('a%04d'%x['shot'])),None)\n            if sh is None: SKIPPED.append((name,'no shot')); continue\n            e['shot']")
    sub("i=int(re.match(r'\\d+',q[0])[0]) if q else 0","i=(int(q[0]) if q[0].isdigit() else 8000+int(re.sub(r'\\D','',q[0]) or 0)) if q else 0")
    sub("move=m in('c5130','c2000','c2010')","move=(m[0]=='c' and m!='c0000')")
    sub("%(film,m,i,90+film%10,shot//10*1000+i)","%(film,m,i,92+film%10,CUT(shot)+i)"); sub("(90+film%10)*10000+shot//10*1000+i","(92+film%10)*10000+CUT(shot)+i"); sub("def string(v)","CUT=lambda s:s//10*1000+s%10*100\ndef string(v)")
    sub("        f=D+'sound/sound/streams/05_cutscene_sfx/%s_%s_sfx.at9'%(n,x); w=","        f=(glob.glob(D+'sound/sound/streams/05_cutscene_sfx/scn%06d_*_%s_sfx.at9'%(i,x)) or [None])[0]\n        if not f: continue\n        w=")
    sub("    AC=[actor(f,i,","    AC=[SAFE(f,i,")
    s=s.replace("e['at']=string(F['c105acc9'])","e['at']=string(F['c105acc9']) if 'c105acc9' in F else ''")
    sub("assert k['parent'][0]==-1 and all(k['parent'][q]>=0 for q in keep if q),n","assert k['parent'][0]==-1,n")
    sub("def film(i):","def SAFE(f,i,sh):\n    try: return actor(f,i,sh)\n    except Exception as x:\n        FAILED.append((os.path.basename(f),repr(x)[:160])); n=os.path.basename(f)[:-5]\n        try: a=A.load(f); p=(r(ue(a['trans'][0,0]),2),r(ue(a['trans'][-1,0]),2))\n        except Exception: p=(None,None)\n        return dict(name=n,model=n.split('_')[1],shot=sh['shot'],source=f,point=True,failed=True,pos=p[0],pos_end=p[1])\ndef film(i):")
    g={'__name__':'f','__file__':T+'film_export.py','PJ':lambda m:parts_json(lv,m)}; exec(compile(s,'film_'+lv,'exec'),g); os.makedirs(g['OUT'],exist_ok=True)
    import char_skel as K
    want=sorted({os.path.basename(f)[:-5].split('_')[1] for i in ids for f in glob.glob(AN+'cinematics/%s/animation/_cmn/*.cani'%FL[i])}-{'camera'}); no=[]
    for m in want:
        if m in g['MODEL']: continue
        if re.fullmatch(r'c\d{4}',m):
            if m in CHARS and parts_json(lv,m): g['MODEL'][m]=('characters/'+CHARS[m],'master','/Game/Ds/%s/%s_moves'%(m,m),None)
            else: no.append(m)
        elif re.fullmatch(r'o\d{4}',m):
            sk=obj_skel(m) if m in OBJ else None
            if sk: g['MODEL'][m]=(sk,m,'/Game/Ds/obj/'+m,None)
            else: no.append(m)
        elif not re.fullmatch(r'[dm]\d{4}\w*',m): no.append(m)
    for m in want:
        if m not in g['MODEL']: continue
        try: k=K.load((glob.glob(AN+g['MODEL'][m][0]+'/_cmn/*.cskl') or glob.glob(AN+g['MODEL'][m][0]+'/*.cskl'))[0])
        except Exception as x: print(m,'skeleton not read',g['MODEL'][m][0],repr(x)[:120]); del g['MODEL'][m]; no.append(m); continue
        if g['MODEL'][m][1] not in k['name']: g['MODEL'][m]=(g['MODEL'][m][0],k['name'][0])+g['MODEL'][m][2:]; print(m,'body bone ->',k['name'][0])
    print(lv,'models',{m:g['MODEL'][m][0] for m in want if m in g['MODEL']},'no skeleton in the port (places only):',no,flush=True)
    EV=[o for p in glob.glob(R0+'export_%s_0*/game/ev_add.json'%w) for L in json.load(open(p,encoding='utf-8'))['levels'].values() for o in L['obj']]
    J=dict(note='same layout as export_bol/film/film.json',films={}); bad=[]; REPL=[]
    for i in ids:
        try: f=g['film'](i)
        except Exception: import traceback; bad.append(i); print(i,'FAILED',traceback.format_exc()[-900:],flush=True); continue
        f['sounds']+=streams(i,G)
        for a in f['actors']:
            if 'asset' in a and a['model'][0]=='o':
                c=sorted(((sum((x-y)**2 for x,y in zip(o['pos'],a['pos']))**.5,o['id']) for o in EV if o['n']==a['model']))
                if c and c[0][0]<=300: a['replaces_object']=c[0][1]
                REPL.append((i,a['name'],round(c[0][0]) if c else None,c[0][1] if c else None))
        J['films'][str(i)]=f; print(i,FL[i],f['length'],'s shots',[(x['shot'],x['start'],x['length']) for x in f['shots']],'actors',sum(1 for a in f['actors'] if 'asset' in a),'points',sum(1 for a in f['actors'] if a.get('point')),'effects',len(f['effects']),'lights',len(f['lights']),'sounds',[(x['name'],x.get('seconds'),x['time']) for x in f['sounds']],'fades',[(x['kind'],x['time'],x['seconds'],x['cut_off']) for x in f['fades']],'signals',[(x['time'],x['broadcast']) for x in f['signals']],flush=True)
    A_=[a['asset'] for f in J['films'].values() for a in f['actors'] if 'asset' in a]; assert len(A_)==len(set(A_)); json.dump(J,open(g['OUT']+'film.json','w'))
    N=game_layout(J); json.dump(N,open(G+'film_add.json','w'))
    voice=[(k,x['name'],x['time']) for k,f in J['films'].items() for x in f['sounds'] if 'wav' not in x]
    rep=dict(films={k:dict(len=v['len'],shots=len(v['shots']),actors=sorted({a['m'] for a in v['act']}),clips=len(v['act']),fade=v['fade'],snd=[x[0] for x in v['snd']]) for k,v in N.items()},
      no_skeleton=no,failed_actors=g['FAILED'],skipped_events=g['SKIPPED'],object_stand_ins=REPL,voice_events_without_file=voice,failed_films=bad)
    json.dump(rep,open(g['OUT']+'report.json','w'),indent=1); print('REPORT',lv,json.dumps(rep)[:3000],flush=True)
if __name__=='__main__':
    a=sys.argv[1:]
    if a[:1]==['vo']:
        for lv in a[1:]: vo_only(lv)
    else:
        for lv in a or list(FILMS): make(lv)
    print('FINISHED')
