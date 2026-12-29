import sys,os,re,json,glob,collections; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R0='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'
B=D+'sound/sound/banks/'; WD=D+'other/scripts/worlds/'
PARTS='m02_02 m02_03 m03_00 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split()
NM=json.load(open(T+'lv_names.json'))
WORLD={'m02':('Boletaria',None,'bol'),'m03':('Storms','shr','shr'),'m04':('Latria','tow','lat'),'m05':('Valley','val','val'),'m06':('Stonefang','sto','sto')}
DONE={'c0000','c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c5010','c2080','c3010'}
CH={d[:5]:d for d in os.listdir(D+'other/characters') if re.match(r'c\d{4}_',d)}
def creatures(lv):
    g=json.load(open(R0+'export_%s/game/game_add.json'%lv,encoding='utf-8'))['maps'][NM[lv]]; c={e['n'][:5] for e in g['enemies'] if re.match(r'c\d{4}',e['n'])}
    f=R0+'export_%s/game/film/film_add.json'%lv
    for f in(R0+'export_%s/game/film_add.json'%lv,):
        if os.path.exists(f): c|={a['m'] for v in json.load(open(f)).values() for a in v['act'] if a['m'][0]=='c'}
    return c
def claim():
    o={}
    for lv in PARTS:
        for c in sorted(creatures(lv)-DONE): o.setdefault(c,lv)
    return o
def music_of(lv):
    m=set()
    for f in glob.glob(R0+'export_%s/game/*.lua'%lv): m|={x.lower() for x in re.findall(r'BP_StartMusic\("(M\d+)"\)',open(f,encoding='utf-8',errors='replace').read())}
    if lv=='m06_02':
        b=open(WD+'m06/_cmn/audio_dragon_god_music.cesm','rb').read(); m|={x.decode() for x in re.findall(rb'(m\d\d)_\w+',b)}
    if lv=='m03_03':
        b=open(WD+'m03/_cmn/audio_storm_king_music.cesm','rb').read(); m|={x.decode() for x in re.findall(rb'(m\d\d)_\w+',b)}
    return sorted(m)
def room_names(lv):
    import cgpr; kinds=('5c411cde','4056ffe3','9c2ef44b'); out=set()
    for f in sorted(glob.glob(WD+lv+'_00_00/**/*.cgpr',recursive=True)):
        b=open(f,'rb').read()
        try: c,E,_=cgpr.entities(b)
        except Exception: continue
        for n,fl,ix,par in E:
            C={c[j][0]:b[c[j][1]:c[j][1]+c[j][2]] for j in ix}; k=next((q for q in kinds if q in C),None)
            if not k: continue
            s=[C[k][m.end():m.end()+C[k][m.end()-1]].decode('latin1') for m in re.finditer(rb'\x1c\xb7\xc7\x2f.(.)',C[k],re.S)]; out|={q for q in s if q and q.isprintable()}
    return out
def first_of_world(lv): return next(p for p in PARTS if p[:3]==lv[:3])==lv
def make(lv,CL):
    OUT=R0+'export_%s/game/snd/'%lv; os.makedirs(OUT,exist_ok=True); w=lv[:3]; W,obj,arc=WORLD[w]; mine=sorted(c for c,p in CL.items() if p==lv)
    banks=[]
    for c in mine:
        for f in sorted(glob.glob(B+'*/%s_*/*.bnk'%c)): banks.append((os.path.relpath(f,B).replace('\\','/')[:-4],c))
    mus=music_of(lv); rooms=room_names(lv); first=first_of_world(lv)
    print(lv,NM[lv],'creatures',mine,'banks',len(banks),'music',mus,'room sound names',len(rooms),'first of world',first,flush=True)
    s=open(T+'snd_build.py',encoding='utf8').read()
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    sub("export_bol/snd/'","export_%s/game/snd/'"%lv)
    i=s.index("    al=lambda n:True; has="); j=s.index("    return J\ndef build")
    s=s[:i]+'''    al=lambda n:True; has=lambda *p:(lambda n:n.lstrip('_').startswith(p)); J=[]
    for b,c in %r: J.append((b,c,al))
    J+=[('music/music','music',has(*%r))] if %r else []
    J+=[('ambience/amb_str_general','ambience',lambda n,R=%r,A=%r:n in R or (A and n.lstrip('_').startswith(A)))]
    J+=[('ambience/obj_bg_%s','%s',al)] if %r else []
'''%(banks,tuple(m+'_' for m in mus),bool(mus),rooms,('arc_%s_'%arc) if first else '',obj,W.lower(),bool(first and obj))+s[j:]
    sub("_(snow|ice|lava)(_|$)","_(snow|ice)(_|$)|^(?!_*(bg|lvl|amb|obj|lava)_).*_lava(_|$)")
    sub("x['group'] in('ambience','boletaria','tutorial','nexus','music')","x['group'] in('ambience','boletaria','tutorial','nexus','music','storms','latria','valley','stonefang')")
    sub("        q=music(bk,name,i,e)\n","        try: q=music(bk,name,i,e)\n        except (AssertionError,KeyError,StopIteration): q=None\n")
    sub("J=json.load(open(OUT+'snd.json',encoding='utf-8'))","J=ALLJ(OUT)")
    i=s.index("for lv,pat in(("); j=s.index(":\n",i); s=s[:i]+"for lv,pat in((%r,[%r]),)"%(NM[lv],lv+'_00_00')+s[j:]
    i=s.index("WHO={"); j=s.index("}",i); s=s[:i]+"WHO=%r"%{c:CH[c] for c in mine if c in CH and os.path.exists(D+'other/characters/%s/_cmn/%s.caws'%(CH[c],CH[c]))}+s[j+1:]
    def ALLJ(out):
        J={}
        for d in [R0+'export_bol/snd/',R0+'export_b12/game/snd/']+[R0+'export_%s/game/snd/'%p for p in PARTS if os.environ.get('DS_ALLWORLDS')!='1' or p[:3]==lv[:3]]+[out]:
            if os.path.exists(d+'snd.json'): J={**J,**json.load(open(d+'snd.json',encoding='utf-8'))}
        return J
    g={'__name__':'__main__','__file__':T+'snd_build.py','ALLJ':ALLJ}; sys.argv=['snd_build']; exec(compile(s,'snd_'+lv,'exec'),g)
    J=json.load(open(OUT+'snd.json',encoding='utf-8')); al={}
    for m in mus:
        if m+'_theme' not in J:
            t=next((n for n in(m+'_1st_theme',m+'_theme_1') if n in J),None)
            if t: al[m+'_theme']=t
    json.dump(dict(note='BP_StartMusic name + _theme -> the sound that stands for it (ASSUMED: first phase); join into snd.json alias',alias=al),open(OUT+'music_alias.json','w'),indent=1)
    P=json.load(open(OUT+'places.json',encoding='utf-8'))['levels'][NM[lv]]; mv=json.load(open(OUT+'moves.json',encoding='utf-8'))['clips']
    rep=dict(part=lv,map=NM[lv],creatures=mine,banks=[b for b,_ in banks],music=mus,music_alias=al,names=len(J),groups=dict(collections.Counter(v['group'] for v in J.values())),
      places=dict(collections.Counter(e['kind'] for e in P)),place_sounds_without_file=sorted({e['sound'] for e in P}-set(ALLJ(OUT))),moves={k:len(v) for k,v in mv.items()},
      no_bank=sorted(c for c in mine if not glob.glob(B+'*/%s_*/*.bnk'%c)),no_caws=sorted(c for c in mine if c not in g['WHO']))
    json.dump(rep,open(OUT+'report.json','w'),indent=1); print('REPORT',json.dumps(rep)[:2500],flush=True)
if __name__=='__main__':
    a=sys.argv[1:]; CL=claim(); print('creature -> part',CL,flush=True)
    for lv in a or PARTS: make(lv,CL)
    print('FINISHED')
