import sys,os,re,json,shutil
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
B=os.path.dirname(H).replace('\\','/')+'/'; SRC=B+'export_bol/snd/'; DS=B+'NexusUE/Content/Ds/'; F=DS+'Data/snd.json'
J=json.load(open(SRC+'snd.json',encoding='utf8')); txt=open(F,encoding='utf8').read(); P=json.loads(txt); C0=P['c']
src=open(H+'/snd_pack.py',encoding='utf8').read(); a=src.index('ENTRIES_=0'); b=src.index('want.discard(None)'); g=dict(J=J,re=re,collections=__import__('collections'),SRC=SRC,os=os); exec(compile(src[a:b],'snd_pack','exec'),g)
for n in C0: g['C'][n]=C0[n]
S=json.load(open(B+'NexusUE/Content/Ds/Data/spells.json',encoding='utf8')); use=set()
for s in S['spell'].values(): use|={x[1] for h in'RL' for p in s[h] for x in p['sn']}
for x in S['bul'].values(): use|=set(x.get('snd',[])+x.get('hsnd',[]))
for x in S['body'].values(): use|={x['sn']}-{''}
need=sorted(n for n in use if n not in C0 and P['alias'].get(n) not in C0); unknown=[n for n in need if n not in J]
EX=B+'export_bol/snd_magic/'
if unknown and not(os.path.exists(EX+'snd.json') and set(unknown)<=set(json.load(open(EX+'snd.json',encoding='utf8')))):
    import snd_build as SB
    SB.OUT=EX; W=set(unknown); SB.report=lambda m:print('starts nothing in the bank:',m); K=('magic_spells','magic_spells_buffs','magic_miracles')
    SB.jobs=lambda:[('magic_spells/'+k,'spell',lambda n:n in W) for k in K]; SB.build()
if os.path.exists(EX+'snd.json'):
    for n,e in json.load(open(EX+'snd.json',encoding='utf8')).items():
        if n not in J: J[n]=e
unknown=[n for n in need if n not in J]; at=lambda f:(SRC if os.path.exists(SRC+f) else EX)+f
for n in need: g['add'](n)
new={n:e for n,e in g['C'].items() if n not in C0}; fs=sorted(g['files']); gone=[f for f in fs if not os.path.exists(at(f))]
print('used',len(use),'missing in the port',len(need),'| added names',len(new),'wavs',len(fs),'MB',round(sum(os.path.getsize(at(f)) for f in fs if f not in gone)/1e6,1)); print('not in any bank',unknown); print('files not there',gone)
print('called along with them',sorted(set(new)-set(need))); print('volume factor not found',sorted(g['lost']))
if sys.argv[1:]==['list'] or gone: sys.exit(1 if gone else 0)
bak=B+'out/snd.json.before_magic'
if new and not os.path.exists(bak): open(bak,'w',encoding='utf8',newline='').write(txt)
k=0
for f in fs:
    d=DS+'snd2/'+f
    if os.path.exists(d):
        if os.path.getsize(d)!=os.path.getsize(at(f)): print('kept, other content:',d)
        continue
    os.makedirs(os.path.dirname(d),exist_ok=True); shutil.copyfile(at(f),d); k+=1
if new:
    P['c'].update(new); t=json.dumps(P,separators=(',',':'),ensure_ascii=False); open(F+'.tmp','w',encoding='utf8',newline='').write(t); os.replace(F+'.tmp',F)
print('copied',k,'| snd.json now',len(P['c']),'names'); print(json.dumps({n:new[n] for n in list(new)[:6]}))
