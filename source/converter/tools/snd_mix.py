import os,sys,json,glob,struct,math,re
R0='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R0+'tools'); import snd_build as S
D=R0+'NexusUE/Content/Ds/Data/'; m=json.load(open(D+'mix.json',encoding='utf-8'))
def fnv(s):
    h=0x811c9dc5
    for c in s.encode(): h=((h*0x01000193)&0xffffffff)^c
    return h
def curve(raw):
    r=bytes.fromhex(raw); f=lambda o:struct.unpack_from('<f',r,o)[0]; kn=[(k/24)**2 for k in range(25)]
    for st in range(0,len(r)-24*16+8,2):
        s=[(f(st+16*k),f(st+4+16*k)) for k in range(24)]
        if any(not math.isfinite(a) or not math.isfinite(b) or abs(a)>200 or abs(b)>5 for a,b in s): continue
        if max(abs((s[k][0]-s[k+1][0])*kn[k+1]+s[k][1]-s[k+1][1]) for k in range(23))<0.03 and sum(abs(a)>0.01 for a,b in s)>8:
            c=[round(s[min(k,23)][0]*kn[k]+s[min(k,23)][1],3) for k in range(25)]
            if abs(c[0]-1)<0.01 and all(a>=b-0.002 for a,b in zip(c,c[1:])): return c
names={'%08x'%fnv(d['name']):d['name'] for d in m['distance_models']}; cur={d['name']:curve(d['raw']) for d in m['distance_models']}
SN=m['snapshots']; slot={}
for r in SN['Foundation Mix']['rows']:
    n=names.get(r[4]); 
    if n and cur.get(n): slot[r[0]]=n
snap={}
for n in ('Conversation_Music_Duck','Conversation_Combat_Duck','Biorr_Combat_Duck','GUI_Notification_Death'):
    s=SN[n]; h=s['head']; snap[n]=[round(h[2],3),round(h[3],3),{str(r[0]):r[5] for r in s['rows']}]
used={c for c in slot.values()}
V={}
for f in sorted(glob.glob(S.B+'npc/dialogue/en/*.bnk')):
    b=S.Bank(f)
    for i in range(b.cnt[0]):
        n=b.name(i)
        if not re.fullmatch(r'v\d+',n): continue
        p=b.p(i); near,far,sl=b.f(p+0x2c),b.f(p+0x30),b.S[p+0xf]; bits=0
        for k,_,_,d in b.grains(i):
            if k!=0x37: continue
            t=bytes(b.S[d:d+0x40]); 
            for a,q in ((b'Conversation_Music_Duck',1),(b'Conversation_Combat_Duck',2),(b'Biorr_Combat_Duck',4)):
                if a in t: bits|=q
        V[n]=[round(near,1),round(far,1),int(sl==45),bits]
def put(n,x):
    t=json.dumps(x,separators=(',',':')); open(D+n+'.part','w',encoding='utf-8',newline='').write(t); os.replace(D+n+'.part',D+n); print(n,len(t))
import collections
print('slots',slot); print('snap',snap); print('lines',len(V),collections.Counter(map(tuple,V.values())).most_common(14))
have={f[:-4] for f in os.listdir(R0+'NexusUE/Content/Ds/voice')}; print('voice files without a line',sorted(h for h in have if re.sub(r'_[a-z]$','',h) not in V)[:20])
for n in ('Character_Creation_Music','Cutscene','LoadingScreen'): print(n,SN[n]['head'],[(r[0],r[5]) for r in SN[n]['rows']])
put('snd_mix.json',dict(curves={k:v for k,v in cur.items() if k in used},slot={str(k):v for k,v in slot.items()},snap=snap)); put('snd_voice.json',V)
