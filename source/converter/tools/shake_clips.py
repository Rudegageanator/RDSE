import sys,os,re,glob,pickle,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out'); import fx2_esm as S
src=open(R+'tools/fxg_more.py',encoding='utf8').read(); CH=eval(re.search(r'^CH=(dict\(.*?\))$',src,re.M)[1])
EV=pickle.load(open('fx2_anim.pkl','rb')); D='E:/DemonsSouls/data/other/characters/camera/animation/prefabcam/_cmn/'
H={'#4cd1f088':'ra','#17567d67':'rf','#f46c64d1':'ta','#04352dda':'tf'}
def shake(n):
    T=S.load(D+n+'.cgpr'); c=next(c[2] for x in T for c in x.d if c[1]=='Local'); m=c['Common']; e=m['ShakeType']
    v={k:e[h]['Vector'] for h,k in H.items()}
    return [m.get('Scale',1.0)]+v['ra']+v['rf']+v['ta']+v['tf']+[c['#31939565'],c['#73657707'],c['#63146cc6']]
out=[]; used=set(); n=collections.Counter(); skip=collections.Counter()
for ch,d in EV.items():
    if ch not in CH: continue
    c=CH[ch]
    for (cf,stt),evs in d['M'].items():
        m=re.match(r'a(\d\d)_(\d{4})$',cf)
        for t,en,a,x in evs:
            for q,b in a:
                f=q.split('/')[-1]
                if not f.lower().endswith('.cgpr') or 'shake' not in f.lower(): continue
                if not m: skip[c]+=1; continue
                key=int(m[1])*10000+int(m[2]) if c=='knight' else int(m[2]) if m[1]=='00' else int(m[1])*10000+int(m[2])
                bone=b if b and b not in('(bone)','None') and ' ' not in b else '-'
                s='V %s %d %g shake:%s:%g %s'%(c,key,round(t,4),f[:-5],round(x.get('2d49c7d4') or 0.2,4),bone)
                if s not in out: out.append(s); used.add(f[:-5]); n[c]+=1
L=['Sk %s %s'%(k,' '.join('%g'%v for v in shake(k))) for k in sorted(used)]+sorted(out)
open(R+'NexusUE/Content/Ds/Data/fxg_shake.txt','w',newline='\n').write('# tools/shake_clips.py: camera shakes of clips\n'+'\n'.join(L)+'\n')
print('shakes',sorted(used)); print('lines',dict(n),'left out (blend sets)',dict(skip))
