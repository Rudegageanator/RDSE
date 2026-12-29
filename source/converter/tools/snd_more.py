import os,sys,json,glob,io,contextlib,shutil,re,collections
R0='E:/DemonsSouls/source/nexus_ue/'; T=R0+'tools/'; D=R0+'NexusUE/Content/Ds/Data/'; O=R0+'out/snd_more/'; LIVE='--live' in sys.argv; os.makedirs(O+'pack',exist_ok=True)
s=open(T+'lvf_snd_pack.py',encoding='utf-8').read(); a="O=R0+'out/merged_worlds_snd/pack/'"; assert s.count(a)==1; s=s.replace(a,"O=R0+'out/snd_more/pack/'")
EXTRA=r"want|={n for n in J if n.startswith(('cons_','mg_cons_','bg_tut_3_','amb_tut_02_','pl_warp','int_archstone','npc_death'))};want.discard(None); base="
a="exec(compile(s,'snd_pack','exec')"; assert s.count(a)==1; s=s.replace(a,"sub('want.discard(None); base=',%r)\n"%EXTRA+a)
b=io.StringIO()
with contextlib.redirect_stdout(b):
    try: exec(compile(s,'lvf','exec'),{'__name__':'__main__','__file__':T+'lvf_snd_pack.py'})
    except SystemExit as e: print('exit',e)
open(O+'pack.log','w',encoding='utf-8').write(b.getvalue()); print(b.getvalue()[-900:])
L=lambda f:json.load(open(f,encoding='utf-8')); live=L(D+'snd.json'); pk=L(O+'pack/snd.json'); C=live['c']; new=[k for k in pk['c'] if k not in C]
for k in new: C[k]=pk['c'][k]
al=0
for k,v in {**pk['alias'],**{'cons_archstone_shard':'mg_cons_archstone_shard','cons_nexial_binding':'mg_cons_nexial_binding','cons_black_eye_stone':'mg_cons_black_eye_stone','cons_red_eye_stone':'mg_cons_red_eye_stone','cons_blue_eye_stone':'mg_cons_blue_eye_stone','cons_white_eye_stone':'mg_cons_white_eye_stone'}}.items():
    if k not in live['alias'] and k not in C and v in C: live['alias'][k]=v; al+=1
CATN={k for d in glob.glob(R0+'export_*/snd/snd.json')+glob.glob(R0+'export_*/game/snd/snd.json') for k in L(d)}
sys.path.insert(0,T); import snd_build as S; S.OUT=O+'extra/'; S.O=S.Out(); bk=S.Bank(S.B+'ambience/obj_bg_tut.bnk'); XTRA={}
for n in ('bg_tut_3_dragongod_lava_far_a','bg_tut_3_dragongod_lava_far_b'):
    e=S.entry(bk,n,'tutorial'); assert e and e.get('files') and 'with' not in e,(n,e,S.O.bad); c=dict(f=[f[:-4] for f in e['files']],v=e['vol'],x=e['bus'],n=e['near'],r=e['far'])
    if e['pitch']!=[1.,1.]: c['p']=e['pitch']
    if e.get('loop'): c['l']=1
    if n not in C: C[n]=c; new.append(n)
    XTRA.update({f:S.OUT+f for f in e['files']}); print(n,c,S.O.lv[-1])
DIRS=[R0+'export_bol/snd/',R0+'export_b12/game/snd/']+sorted(x.replace('\\','/')+'/' for x in glob.glob(R0+'export_m0*/game/snd')); CLIP=re.compile(r'a(\d\d)_(\d{4})$'); DS=R0+'NexusUE/Content/Ds/'; WHO={'player':'knight'}
use=collections.defaultdict(list); have={}
for d in reversed(DIRS):
    for w,Cl in L(d+'moves.json').get('clips',{}).items():
        u=WHO.get(w,w)
        if u not in have: have[u]={m[0] for x in glob.glob(DS+u+'/**/*.uasset',recursive=True) for m in [CLIP.search(os.path.basename(x)[:-7])] if m}
        for k,evs in Cl.items():
            m=CLIP.match(k)
            if m and k in have[u]:
                for q in evs: use[q[1]].append((u,str(int(m[1])*10000+int(m[2])),q[0],q[2] or ''))
gap={n.lower():n for n in use if n[0]!='@' and n not in CATN and n not in live['alias']}; got={}; none=[]
for f in sorted(glob.glob(S.B+'**/*.bnk',recursive=True)):
    if '/avatar' in f.replace('\\','/'): continue
    try: bk=S.Bank(f)
    except Exception: continue
    for q in bk.N:
        n=gap.get(q.lower())
        if not n or n in got: continue
        S.O.J={}
        try: e=S.entry(bk,q,'people' if '/dialogue/' in f.replace('\\','/') else 'more')
        except Exception as x: none.append((n,repr(x)[:60])); continue
        if not e or not e.get('files'): none.append((n,sorted(e or {}))); continue
        got[n]=1
        for nm,g in {n:e,**S.O.J}.items():
            c=dict(f=[x[:-4] for x in g['files']],v=g.get('vols') or g['vol'],x=g['bus'])
            for a,b in (('near','n'),('far','r'),('every','e'),('vol_db','d'),('max','m'),('chance','c'),('start','t')):
                if g.get(a): c[b]=g[a]
            if g['pitch']!=[1.,1.]: c['p']=g['pitch']
            if g.get('loop'): c['l']=1
            if nm==n and S.O.J: c['w']=list(S.O.J)
            if nm not in C: C[nm]=c; new.append(nm)
            XTRA.update({x:S.OUT+x for x in g['files']})
print('from the banks',len(got),sorted(got)); print('only switches or not decodable',none)
for k in ('cons_turpentine_buff_start','cons_black_turpentine_buff_start','cons_white_sticky_stuff_buff_start'):
    if k not in C and k+'_local' in C: live['alias'].setdefault(k,k+'_local')
CAT={}
for d in [R0+'export_bol/snd/',R0+'export_b12/game/snd/']+sorted(x.replace('\\','/')+'/' for x in glob.glob(R0+'export_m0*/game/snd')):
    for k,v in L(d+'snd.json').items(): CAT.setdefault(k,v)
no=[]
for k,v in C.items():
    if not v.get('f'): continue
    q=CAT.get(k,{}).get('bus')
    if q is None: v.get('x') is None and no.append(k)
    else: v['x']=q
print('new names',len(new),collections.Counter(re.sub(r'_.*','',n) for n in new).most_common(12),'aliases',al,'| no slot known',len(no),no[:6])
mv=L(D+'snd_moves.json'); pm=L(O+'pack/snd_moves.json')
def ix(l,x):
    if x not in l: l.append(x)
    return l.index(x)
add=collections.Counter()
for w,Cl in pm['m'].items():
    for k,ev in Cl.items():
        if k in mv['m'].get(w,{}): continue
        mv['m'].setdefault(w,{})[k]=[(x if i%3==0 else ix(mv['names'],pm['names'][x]) if i%3==1 else ix(mv['bones'],pm['bones'][x])) for i,x in enumerate(ev)]; add[w]+=1
def ev(w,k,t,n,bone):
    e=mv['m'].setdefault(w,{}).setdefault(str(k),[]); i=ix(mv['names'],n)
    if i not in e[1::3]: e+=[t,i,ix(mv['bones'],bone)]; print('event',w,k,t,n)
ev('knight',8283,0.3,'pl_warp_leave','spine')
for n in got:
    for w,k,t,b in use[n]:
        e=mv['m'].setdefault(w,{}).setdefault(k,[]); i=ix(mv['names'],n)
        if not any(e[j]==t and e[j+1]==i for j in range(0,len(e),3)): e+=[t,i,ix(mv['bones'],b)]; add[w]+=1
print('moves added',dict(add))
P=L(D+'snd_places.json'); ue=lambda p:[round(p[0]*100,1),round(p[2]*100,1),round(p[1]*100,1)]; E=[q for q in L(R0+'export_bol/snd/places.json')['levels']['tutorial'] if q.get('room')=='m08_02_everywhere']
bed=[]; amb=[]; go=[]; seen=set(); 
import clip_links as CL; RM=CL.Rooms('m08_02_00_00/_cmn/m08_02_everywhere.cgpr'); TH=[x for T in RM.T.values() for x in T]; what=lambda x:next(iter(re.findall(r"'#2fc7b71c': '([^']+)'",str(RM.comp(x)))),None)
def half(x): t,s=RM.place(x); return [round(v,1) for v in(t[9]*100,t[11]*100,t[10]*100,s[0]*50,s[2]*50,s[1]*50)]
SW=next(x for x in TH if x.n=='Box' and sum((l[3] and l[3][1].n or '').startswith('SoundEventPlayer') for l in RM.out(x))>=4); BOX=half(SW); FAR={what(l[3][1]) for l in RM.out(SW) if l[3]}; LOW=half(next(x for x in TH if what(x)=='bg_tut_3_low_rumble'))[3:]
for q in E:
    k=(q['sound'],*[round(v) for v in q['pos']],q['kind'])
    if k in seen or q['sound'] not in C or not q['sound'].startswith(('bg_tut_3_','amb_tut_02_')): continue
    seen.add(k); at=ue(q['pos'])
    if q['kind']=='bed': r=q['rot']; bed.append([q['sound'],*at,*[round(v*50,1) for v in q['size']],*[round(v,4) for i in(0,3,6) for v in(r[i],r[i+2],r[i+1])]])
    elif q['kind']=='player': go.append([q['sound'],*at,'box' if q['sound'] in FAR else 'tut_dragongod_rumble'])
    else: amb.append([q['sound'],*at,round(q['radius']*100,1)])
P['TutorialDragon']=dict(bed=bed,amb=[x for x in amb if x[0]!='bg_tut_3_low_rumble'],on=[[*g[:4],g[4]] for g in go]+[[*x[:4],'tut_dragongod_rumble',*LOW] for x in amb if x[0]=='bg_tut_3_low_rumble'],box=BOX)
print('TutorialDragon beds',[b[0] for b in bed],'ambients',collections.Counter(x[0] for x in P['TutorialDragon']['amb']),'on',collections.Counter((x[0],x[4]) for x in P['TutorialDragon']['on']))
W={'snd.json':live,'snd_moves.json':mv,'snd_places.json':P}
for n,x in W.items(): open(O+n,'w',encoding='utf-8',newline='').write(json.dumps(x,separators=(',',':'),ensure_ascii=False))
SND=R0+'NexusUE/Content/Ds/snd2/'; src={b:a for a,b in (l.split('\t') for l in open(O+'pack/wavs.txt',encoding='utf-8').read().split('\n') if l)}; need={f+'.wav' for v in C.values() for f in v.get('f',[])+([v['i']] if 'i' in v else [])}; src.update(XTRA); miss=[f for f in sorted(need) if not os.path.exists(SND+f)]
print('waves to copy',len(miss),round(sum(os.path.getsize(src[f]) for f in miss if f in src)/1e6),'MB; without source',[f for f in miss if f not in src][:9])
if LIVE:
    for f in miss:
        if f in src: os.makedirs(os.path.dirname(SND+f),exist_ok=True); shutil.copyfile(src[f],SND+f+'.part'); os.replace(SND+f+'.part',SND+f)
    for n in W:
        k=R0+'out/bak_fight/'+n+'.before_snd_more'
        if not os.path.exists(k): shutil.copyfile(D+n,k)
        shutil.copyfile(O+n,D+n+'.part'); os.replace(D+n+'.part',D+n)
    print('live')
