import os,re,json,sys,collections
B='E:/DemonsSouls/source/nexus_ue/'; H=B+'out/fxaudit/'; DD=B+'NexusUE/Content/Ds/Data/'
NEW={'c2080_fatofficial':'c2080','c3010_dog':'c3010','c5010_towerknight':'c5010','c6050_dragongod':'c6050','c4000_kingallant':'c4000'}
src=open(B+'tools/fxg_more.py',encoding='utf8').read()
def sub(a,b):
    global src
    assert a in src,a[:60]; src=src.replace(a,b)
sub("H_=os.path.dirname(os.path.abspath(__file__)).replace('\\\\','/')","H_='E:/DemonsSouls/source/nexus_ue/tools'")
sub("FX=set(J['effects'])","FX=set(J['effects'])|set(json.load(open(B+'out/fxaudit/all_fx.json')))")
sub("PORT=['c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c7080','c7130','c7150']","PORT=['c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c7080','c7130','c7150','c2080','c3010','c5010','c6050','c4000']")
sub("f=M_.get(ID.fnv(q)); KIND[c]=os.path.basename(f)[:-5]","f=M_.get(ID.fnv(q))\n    if not f: print('no model prefab for',c); continue\n    KIND[c]=os.path.basename(f)[:-5]")
sub("c7150_maideninblack='c7150')","c7150_maideninblack='c7150',"+','.join("%s='%s'"%kv for kv in NEW.items())+")")
sub("open(D_+'Data/fxmore.txt','w',newline='\\n',encoding='utf8')","open(B+'out/fxaudit/fxmore_all.txt','w',newline='\\n',encoding='utf8')")
sub("open(B+'out/fx_more.json','w')","open(B+'out/fxaudit/fx_more_all.json','w')")
sys.argv=['fxg_more.py']; g={'__name__':'fxg_more_all','__file__':B+'tools/fxg_more.py'}
exec(compile(src,'fxg_more(patched)','exec'),g)
def blocks(lines):
    K={}; cur=None
    for l in lines:
        w=l.split()
        if not w: continue
        if w[0]=='K': cur=w[1]; K[cur]=[]
        elif w[0] in('F','L','P','I') and cur: K[cur].append(l)
        else: cur=None
    return K
old=open(DD+'fxmore.txt',encoding='utf8').read().splitlines(); new=open(H+'fxmore_all.txt',encoding='utf8').read().splitlines()
OK_=blocks(old); NK=blocks(new); oldset=set(old)
for f in('fxg.txt','fxg_tk.txt','fxg_impact.txt'): OK_.update({k:v for k,v in blocks(open(DD+f,encoding='utf8').read().splitlines()).items() if k not in OK_})
bycontent={tuple(v):k for k,v in OK_.items()}
ren={}; outk=[]
def kitname(k):
    if k in ren: return ren[k]
    if k not in NK: ren[k]=k; return k
    if tuple(NK[k]) in bycontent: ren[k]=bycontent[tuple(NK[k])]; return ren[k]
    r='a'+k; ren[k]=r; outk.append('K '+r); outk.extend(NK[k]); return r
oldwear={l.split()[1] for l in old if l.startswith('wear ')}; keep=[]; grp={}; tk=0
oldclip={tuple(l.split()[:5]) for l in old+open(DD+'fxg_tk.txt',encoding='utf8').read().splitlines() if l.startswith('clip ')}
newchr=set(NEW.values())
for l in new:
    w=l.split()
    if not w: continue
    if w[0] in('clip','say') and l not in oldset:
        if w[0]=='clip':
            if w[1]=='c5010' and w[2]=='3300': tk+=1; continue
            w[4]=kitname(w[4])
            if tuple(w[:5]) in oldclip: continue
        keep.append(' '.join(w))
    elif w[0]=='foot' and w[1] in newchr and l not in oldset: keep.append(l)
    elif w[0]=='wear' and w[1] not in oldwear and (w[1] in newchr or w[1].startswith('n') ):
        grp[w[2]]='a'+w[2]; keep.append('wear %s a%s'%(w[1],w[2]))
gens=[l.split() for l in new if l.startswith('gen ')]
for w in gens:
    if w[1] in grp: w[1]=grp[w[1]]; w[13]=kitname(w[13]); keep.append(' '.join(w))
keep=[l for l in keep if not(l.startswith('wear n') and l.split()[2][1:] not in grp)]
open(H+'more_new.txt','w',newline='\n').write('\n'.join(['# new trigger lines (out/fxaudit/gen_more.py), formats of fxmore.txt']+outk+keep)+'\n')
print('new kits',sum(1 for l in outk if l[0]=='K'),'lines',collections.Counter(l.split()[0] for l in keep),'tk spear clip lines skipped',tk)
