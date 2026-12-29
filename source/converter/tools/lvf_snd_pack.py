import os,json,glob
T='E:/DemonsSouls/source/nexus_ue/tools/'; R0='E:/DemonsSouls/source/nexus_ue/'; s=open(T+'snd_pack.py',encoding='utf-8').read()
PARTS='m02_02 m02_03 m03_00 m03_01 m03_02 m03_03 m04_00 m04_01 m04_02 m05_00 m05_01 m05_02 m06_00 m06_01 m06_02'.split()
NM=json.load(open(T+'lv_names.json')); WORLD={'m02':'Boletaria','m03':'Storms','m04':'Latria','m05':'Valley','m06':'Stonefang'}
SRCS=[R0+'export_bol/snd/',R0+'export_b12/game/snd/']+[R0+'export_%s/game/snd/'%p for p in PARTS if os.path.exists(R0+'export_%s/game/snd/snd.json'%p)]
O=R0+'out/merged_worlds_snd/pack/'; os.makedirs(O,exist_ok=True)
def sub(a,b):
    global s
    assert s.count(a)==1,a; s=s.replace(a,b)
sub("L=lambda n:json.load(open(SRC+n,encoding='utf-8')); J=L('snd.json'); MV=L('moves.json')['clips']; PL=L('places.json')['levels']",
    "L=lambda n,d:json.load(open(d+n,encoding='utf-8')) if os.path.exists(d+n) else {}\n"
    "J={}; MV={}; PL={}\n"
    "for d_ in reversed(SRCS): J.update(L('snd.json',d_)); MV.update(L('moves.json',d_).get('clips',{})); PL.update(L('places.json',d_).get('levels',{}))\n"
    "ALIAS={k:v for d_ in SRCS for k,v in L('music_alias.json',d_).get('alias',{}).items()}\n"
    "FROM=lambda f:next((d_+f for d_ in SRCS if os.path.exists(d_+f)),SRC+f)")
sub("used={o['n'] for v in json.load(open(DS+'Data/ev.json',encoding='utf-8'))['levels'].values() for o in v['obj']}",
    "used={o['n'] for v in json.load(open(DS+'Data/ev.json',encoding='utf-8'))['levels'].values() for o in v['obj']}|{o['n'] for p in glob.glob(%r) for v in json.load(open(p,encoding='utf-8'))['levels'].values() for o in v['obj']}"%(R0+'export_m0*/game/ev_add.json'))
sub("want|={'m12_theme',","want|={n for n in J if J[n].get('group')=='music' and n[:3] in NEWM}|set(ALIAS.values())|{'m12_theme',")
sub("NAME={'boletaria':'Boletaria','tutorial':'Tutorial','nexus':'Nexus'}","NAME={'boletaria':'Boletaria','boletaria12':'Boletaria','tutorial':'Tutorial','nexus':'Nexus',**{v:v for v in %r}}"%[NM[p] for p in PARTS])
sub("P[NAME[l]]=dict(bed=bed,amb=amb);","Q=P.setdefault(NAME[l],dict(bed=[],amb=[])); Q['bed']+=bed; Q['amb']+=amb\n    if l in WOF: Q=P.setdefault(WOF[l],dict(bed=[],amb=[])); Q['bed']+=bed; Q['amb']+=amb\n   ")
sub("size=lambda f:os.path.getsize(SRC+f)","size=lambda f:os.path.getsize(FROM(f))")
sub("shutil.copyfile(SRC+f,d)","shutil.copyfile(FROM(f),d)")
sub("out={'snd.json':dict(c=C,alias=alias),","alias.update({k:v for k,v in ALIAS.items() if v in C}); out={'snd.json':dict(c=C,alias=alias),")
sub("f=DS+'Data/'+n","f=O+n")
sub("    if os.path.exists(f):\n        if open(f,encoding='utf-8').read()!=t: sys.exit('not written over: '+f)\n    else: open(f,'w',encoding='utf-8',newline='').write(t)","    open(f,'w',encoding='utf-8',newline='').write(t)")
sub("for f in sorted(files):\n",
    "open(O+'wavs.txt','w',encoding='utf-8',newline='').write(''.join('%s\\t%s\\n'%(FROM(f),f) for f in sorted(files))); print('wav list',O+'wavs.txt',len(files))\n"
    "if os.environ.get('LVF_COPY')!='1': sys.exit()\n"
    "for f in sorted(files):\n")
WOF={NM[p]:WORLD[p[:3]] for p in PARTS}; NEWM={'m%02d'%i for i in range(14,29)}
exec(compile(s,'snd_pack','exec'),{'__name__':'__main__','SRCS':SRCS,'O':O,'WOF':WOF,'NEWM':NEWM,'__file__':T+'snd_pack.py'})
