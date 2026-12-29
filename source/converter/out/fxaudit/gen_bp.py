import sys,os,re,json,pickle,glob,collections
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'out',B+'tools']; os.chdir(B+'out'); H=B+'out/fxaudit/'; DD=B+'NexusUE/Content/Ds/Data/'
import fx2_anim as AN
sys.path.insert(0,H);
CH=dict(c0000_main='knight',c1030_vanguard='c1030',c2000_dregling='c2000',c2010_boletariasoldier='c2010',c2020_boletariaknight='c2020',c3110_chrystallizard='c3110',c5000_phalanxhoplite='c5000',c5001_phalanx='c5001',c2080_fatofficial='c2080',c3010_dog='c3010',c5010_towerknight='c5010')
EV=pickle.load(open('fx2_anim.pkl','rb'))
have={l.split()[1][2:] for f in ('fxg.txt',) for l in open(DD+f,encoding='utf8') if l.startswith('C g:')}|set(json.load(open(H+'all_fx.json')))
kits={l.split()[1] for l in open(DD+'fxg.txt',encoding='utf8') if l.startswith('K ')}
old={tuple(l.split()[1:5]) for f in ('fxg.txt','fxg_blood.txt') for l in open(DD+f,encoding='utf8') if l.startswith('V ')}
out=set(); miss=collections.Counter()
for ch,c in CH.items():
    M=EV[ch]['M'] if ch in EV else AN.events(ch)[2]
    for (cf,stt),evs in M.items():
        m=re.match(r'bp(\d\d)_(\d{4})',cf)
        if not m: continue
        key=int(m[1])*10000+int(m[2])
        for t,en,a,x in evs:
            for q,b in a:
                f=q.split('/')[-1]
                if not f.endswith('.cprt') or 'blood' in f or 'footstep' in f: continue
                n=f[:-5]
                if n=='recovery_embers_streaks_01': continue
                if n not in have and n not in kits: miss[n]+=1; continue
                bone=b if b and b not in('(bone)','None') and ' ' not in b else '-'
                if (c,str(key),'%g'%round(t,4),n) in old: continue
                out.add('V %s %d %g %s %s'%(c,key,round(t,4),n,bone))
L=sorted(out); open(H+'bp_lines.txt','w',newline='\n').write('# out/fxaudit/gen_bp.py: non-blood effects of the stab / riposte / death clips (V lines)\n'+'\n'.join(L)+'\n')
print(len(L),collections.Counter(l.split()[1] for l in L),collections.Counter(l.split()[4] for l in L).most_common(12),'not exported',dict(miss))
