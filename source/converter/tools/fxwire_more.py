import os,re,json,sys,glob,collections
B='E:/DemonsSouls/source/nexus_ue/'; H=B+'out/fxwire/'; DD=B+'NexusUE/Content/Ds/Data/'; OT='E:/DemonsSouls/data/other/'
OLDPORT=['c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c7080','c7130','c7150','c2080','c3010','c5010','c6050','c4000']
G=json.load(open(DD+'game.json',encoding='utf8'))
inmaps=sorted({e['n'][:5] for v in G['maps'].values() for e in v['enemies']}-{'c0000'}-set(OLDPORT))
CHDIR={os.path.basename(p)[:5]:os.path.basename(p) for p in glob.glob(OT+'characters/c*')}
NEW={CHDIR[c]:c for c in inmaps if c in CHDIR and os.path.isdir(B+'NexusUE/Content/Ds/'+c)}
print('new creatures',len(NEW),sorted(NEW.values()))
src=open(B+'tools/fxg_more.py',encoding='utf8').read()
def sub(a,b):
    global src
    assert a in src,a[:60]; src=src.replace(a,b)
sub("H_=os.path.dirname(os.path.abspath(__file__)).replace('\\\\','/')","H_='E:/DemonsSouls/source/nexus_ue/tools'")
sub("FX=set(J['effects'])","FX=set(J['effects'])|set(json.load(open(B+'out/fxaudit/all_fx.json')))|{k for k,v in json.load(open(B+'out/fxwire/fx_new.json')).items() if v.get('emitters')}")
sub("PORT=['c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c7080','c7130','c7150']","PORT=%r"%(OLDPORT+sorted(NEW.values())))
sub("f=M_.get(ID.fnv(q)); KIND[c]=os.path.basename(f)[:-5]","f=M_.get(ID.fnv(q))\n    if not f: print('no model prefab for',c); continue\n    KIND[c]=os.path.basename(f)[:-5]")
sub("c7150_maideninblack='c7150')","c7150_maideninblack='c7150',"+','.join("%s='%s'"%kv for kv in list({'c2080_fatofficial':'c2080','c3010_dog':'c3010','c5010_towerknight':'c5010','c6050_dragongod':'c6050','c4000_kingallant':'c4000'}.items())+list(NEW.items()))+")")
sub("open(D_+'Data/fxmore.txt','w',newline='\\n',encoding='utf8')","open(B+'out/fxwire/fxmore_wire.txt','w',newline='\\n',encoding='utf8')")
sub("open(B+'out/fx_more.json','w')","open(B+'out/fxwire/fx_more_wire.json','w')")
sub("        if n and n in ALWAYS.get(c,[]):",
    "        if c in NEWSET and x[3]==0 and x[0]!=0 and not any(x[0] in q for q in P.start.values()) and any(q[0]=='ParticleInstance' for q in x[6]) and not re.search('(?i)death|dissolve|fade|_bp_|phantom',n): r+=['always DeathBegin '+l for l in answers(P.parts(x[0]),c+' always',True)]\n        if n and n in ALWAYS.get(c,[]):")
sub("if n in('dregling_bp_fadein','blackphantom_dregling_death','blackphantom_boletariaknight_death','non_c0000_humanoid_death')",
    "if (n in('dregling_bp_fadein','blackphantom_dregling_death','blackphantom_boletariaknight_death','non_c0000_humanoid_death') or c in NEWSET and re.match(r'blackphantom_.*death$',n))")
sys.argv=['fxg_more.py']; g={'__name__':'fxg_more_wire','__file__':B+'tools/fxg_more.py','NEWSET':set(NEW.values())}
exec(compile(src,'fxg_more(patched for fxwire)','exec'),g)
def blocks(lines):
    K={}; cur=None
    for l in lines:
        w=l.split()
        if not w: continue
        if w[0]=='K': cur=w[1]; K[cur]=[]
        elif w[0] in('F','L','P','I') and cur: K[cur].append(l)
        else: cur=None
    return K
rl=lambda f:open(f,encoding='utf8',errors='replace').read().splitlines() if os.path.exists(f) else []
def rl_noblock(f):
    L=rl(f); a=next((i for i,l in enumerate(L) if l.startswith('# >>> fxwire')),None); b=next((i for i,l in enumerate(L) if l.startswith('# <<< fxwire')),None)
    return L[:a]+L[b+1:] if a is not None and b is not None and b>a else L
old=rl(DD+'fxmore.txt')+rl_noblock(DD+'fxg_all.txt'); new=rl(H+'fxmore_wire.txt')
OK_=blocks(old); NK=blocks(new); oldset=set(old)
for f in('fxg.txt','fxg_tk.txt','fxg_impact.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt'): OK_.update({k:v for k,v in blocks(rl(DD+f)).items() if k not in OK_})
bycontent={tuple(v):k for k,v in OK_.items()}
ren={}; outk=[]
def kitname(k):
    if k in ren: return ren[k]
    if k not in NK: ren[k]=k; return k
    if tuple(NK[k]) in bycontent: ren[k]=bycontent[tuple(NK[k])]; return ren[k]
    r='w'+k; ren[k]=r; outk.append('K '+r); outk.extend(NK[k]); return r
oldwear={l.split()[1] for l in old if l.startswith('wear ')}; keep=[]; grp={}
oldclip={tuple(l.split()[:5]) for l in old+rl(DD+'fxg_tk.txt') if l.startswith('clip ')}
newchr=set(NEW.values())
for l in new:
    w=l.split()
    if not w or w[0] not in('clip','say','foot','wear'): continue
    if w[1] not in newchr and not w[1].startswith('n'): continue
    if w[0] in('clip','say') and l not in oldset:
        if w[0]=='clip':
            w[4]=kitname(w[4])
            if tuple(w[:5]) in oldclip: continue
        keep.append(' '.join(w))
    elif w[0]=='foot' and l not in oldset: keep.append(l)
    elif w[0]=='wear' and w[1] not in oldwear:
        grp[w[2]]='w'+w[2]; keep.append('wear %s w%s'%(w[1],w[2]))
for l in new:
    if l.startswith('gen '):
        w=l.split()
        if w[1] in grp: w[1]=grp[w[1]]; w[13]=kitname(w[13]); keep.append(' '.join(w))
keep=[l for l in keep if not(l.startswith('wear n') and l.split()[2][1:] not in grp)]
open(H+'more_wire.txt','w',newline='\n').write('\n'.join(['# new trigger lines (tools/fxwire_more.py), formats of fxmore.txt']+outk+keep)+'\n')
print('new kits',sum(1 for l in outk if l[0]=='K'),'lines',collections.Counter(l.split()[0] for l in keep))
