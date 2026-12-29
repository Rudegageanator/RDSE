import json,os,sys,shutil
R0='E:/DemonsSouls/source/nexus_ue/'; D=R0+'NexusUE/Content/Ds/Data/'; N=R0+'out/merged_worlds_snd/pack/'; LIVE='--live' in sys.argv; O=D if LIVE else R0+'out/merged_worlds_snd/live/'; os.makedirs(O,exist_ok=True)
L=lambda f:json.load(open(f,encoding='utf-8'))
def W(n,x):
    if LIVE and not os.path.exists(D+n+'.before_worlds'): shutil.copyfile(D+n,D+n+'.before_worlds')
    open(O+n,'w',encoding='utf-8',newline='').write(json.dumps(x,separators=(',',':'),ensure_ascii=False))
a=L(D+'snd.json'); b=L(N+'snd.json'); n=0
for k,v in b['c'].items():
    if k not in a['c']: a['c'][k]=v; n+=1
for k,v in b['alias'].items(): a['alias'].setdefault(k,v)
W('snd.json',a); print('sound names added',n)
a=L(D+'snd_moves.json'); b=L(N+'snd_moves.json')
def idx(lst,x):
    if x not in lst: lst.append(x)
    return lst.index(x)
m=0
for w,C in b['m'].items():
    for k,ev in C.items():
        if str(k) in a['m'].get(w,{}): continue
        e=list(ev); i=0
        while i+2<len(e): e[i+1]=idx(a['names'],b['names'][e[i+1]]); e[i+2]=idx(a['bones'],b['bones'][e[i+2]]) if e[i+2]>=0 else e[i+2]; i+=3
        a['m'].setdefault(w,{})[k]=e; m+=1
W('snd_moves.json',a); print('move entries added',m)
a=L(D+'snd_places.json'); b=L(N+'snd_places.json'); R={}
for lv,new in b.items():
    old=a.setdefault(lv,dict(bed=[],amb=[])); ob={json.dumps(x) for x in old['bed']}; oa={json.dumps(x) for x in old['amb']}
    nb=[x for x in new['bed'] if json.dumps(x) not in ob]; na=[x for x in new['amb'] if json.dumps(x) not in oa]; old['bed']+=nb; old['amb']+=na; R[lv]=(len(nb),len(na))
W('snd_places.json',a); print('places added (beds, ambients) per map',R); print('written to',O)
