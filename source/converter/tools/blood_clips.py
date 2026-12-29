import sys,os,re,json,pickle,glob,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out'); sys.argv=sys.argv[:1]; import film_scripts as FS
src=open(R+'tools/fxg_more.py',encoding='utf8').read(); CH=eval(re.search(r'^CH=(dict\(.*?\))$',src,re.M)[1])
EV=pickle.load(open('fx2_anim.pkl','rb')); P={os.path.basename(p):p for p in glob.glob('E:/DemonsSouls/data/other/scripts/cp11/weapons/**/*.cesm',recursive=True)}
KIT=set(l.split()[1][2:] for l in open(R+'NexusUE/Content/Ds/Data/fxg.txt',encoding='utf8') if l.startswith('C g:'))|set(l.split()[1] for l in open(R+'NexusUE/Content/Ds/Data/fxg.txt',encoding='utf8') if l.startswith('K '))
memo={}; out=set(); miss=collections.Counter(); dec=set(); n=collections.Counter()
def what(f):
    if f not in memo:
        FS.SC=os.path.dirname(P[f]).replace('\\','/')+'/'; r=[]
        for g,ext,c in FS.spawns(f[:-5]):
            if ext=='cgpr' and (c is None or c[0]=='phantom_form' and 0 in c[1]): r.append('decal:'+g); dec.add(g)
            elif ext=='cprt': r.append(g)
        memo[f]=r
    return memo[f]
for ch,d in EV.items():
    if ch not in CH: continue
    c=CH[ch]
    for (cf,stt),evs in d['M'].items():
        m=re.match(r'(?:bp|a)(\d\d)_(\d{4})',cf)
        if not m: continue
        key=int(m[1])*10000+int(m[2])
        for t,en,a,x in evs:
            for q,b in a:
                f=q.split('/')[-1]
                if not(f.endswith('.cesm') and 'blood' in f and f in P): continue
                bone=b if b and b not in('(bone)','None') and ' ' not in b else '-'
                for k in what(f):
                    if not k.startswith('decal:') and k not in KIT: miss[k]+=1; continue
                    out.add('V %s %d %g %s %s'%(c,key,round(t,4),k,bone)); n[c]+=1
L=sorted(out); open(R+'NexusUE/Content/Ds/Data/fxg_blood.txt','w',newline='\n').write('# tools/blood_clips.py: blood of backstabs, ripostes and deaths (V lines as fxg.txt)\n'+'\n'.join(L)+'\n')
def gone(g,b):
    for l in open(R+'out/_ld_particles.txt',encoding='utf8'):
        w=l.rstrip('\n').split('\t')
        if len(w)>7 and w[0]==g and w[6]=='DELETE' and w[3]=='#a606db74' and w[1]==w[4] and w[1].split('#')[0]==b[0]: return list(b)[:16]+[float(w[7])]
    return b
json.dump({g:[gone(g,b) for b in FS.boxes(g)] for g in sorted(dec)},open(R+'NexusUE/Content/Ds/Data/fxdecal.json','w'),indent=1)
print('lines',len(L),dict(collections.Counter(l.split()[1] for l in L)),'decals',sorted(dec),'not in the kit',dict(miss))
