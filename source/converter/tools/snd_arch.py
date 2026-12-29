import os,sys,json,re,shutil
R0='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R0+'tools'); import snd_build as S
O=R0+'out/snd_arch/'; LIVE='--live' in sys.argv; J=R0+'NexusUE/Content/Ds/Data/snd.json'; W=R0+'NexusUE/Content/Ds/snd2/'
N=['arc_nexus']+['arc_%s_%d'%(a,i) for a,n in(('bol',5),('sto',4),('lat',4),('shr',4),('val',4)) for i in range(1,n+1)]
os.makedirs(O,exist_ok=True); S.OUT=O; S.O=S.Out(); bk=S.Bank(S.B+'ambience/amb_str_general.bnk'); new={}
for n in N:
    e=S.entry(bk,n,'ambience'); assert e and e.get('files') and 'with' not in e,(n,e); c=dict(f=[f[:-4] for f in e['files']],v=e['vol'],l=1,x=e['bus'])
    if e['pitch']!=[1.,1.]: c['p']=e['pitch']
    new[n]=c
live=json.load(open(J,encoding='utf-8')); add={n:c for n,c in new.items() if n not in live['c']}; print(len(N),'pieces,',len(add),'are not live yet')
if LIVE:
    for c in new.values():
        for f in c['f']:
            a,b=O+f+'.wav',W+f+'.wav'
            if os.path.exists(b): assert os.path.getsize(a)==os.path.getsize(b),('another file has this name',b); continue
            os.makedirs(os.path.dirname(b),exist_ok=True); shutil.copy2(a,b)
    if add:
        shutil.copy2(J,R0+'out/bak_fight/snd.json.before_snd_arch'); live['c'].update(add); t=json.dumps(live,ensure_ascii=False,separators=(',',':')); json.loads(t); open(J+'.new','w',encoding='utf-8',newline='').write(t); os.replace(J+'.new',J)
    print('SND_ARCH live:',len(add),'names added')
