import sys,os,re,json,math
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); B=os.path.dirname(H_)+'/'
src=open(H_+'/fxg_more.py',encoding='utf8').read().split('PARTS_=0')[0]; G={'__file__':H_+'/fxg_more.py','__name__':'more'}; exec(compile(src,'fxg_more','exec'),G)
np=G['np']; PF=G['PF']; DT=B+'NexusUE/Content/Ds/Data/'; LF=open(DT+'fxg.txt',encoding='utf8').read().split('\n')
ES=lambda p:json.load(open(p,encoding='utf8')); SP=ES(B+'export_void/spells.json'); PL=ES(DT+'spells.json')
Cn={}; Kn={}; cur=None
for l in LF:
    if l[:4]=='C g:': Cn[l[4:]]=l[4:].split(' ')[0]
    if l[:2]=='K ': cur=Kn.setdefault(l[2:].strip(),[])
    elif cur is not None and l[:2] in('F ','L ','I '): cur.append(l)
    elif l[:2] not in('F ','L ','I '): cur=None
NF={x.strip().split('/')[-1] for x in open(B+'out/newfx_magic.txt')} if os.path.exists(B+'out/newfx_magic.txt') else set()
made=set()
def eff(n): return (n.split(' ')[0] if n.split(' ')[0] in made else None) or Cn.get(n) or Cn.get(n.replace(' ','')) or Cn.get(n.replace(' ','_')) or Cn.get(n.split(' ')[0]) or (n.split(' ')[0] if n in NF else None)
CG={}; CP={}
for d,T,x in(('E:/DemonsSouls/data/other/particles','CG','.cgpr'),('E:/DemonsSouls/data/effects/particles','CP','.cprt')):
    for r,_,fs in os.walk(d):
        for f in fs:
            if f.endswith(x): globals()[T].setdefault(f[:-5],(r+'/'+f).replace('\\','/'))

use={}; 
for s in PL['spell'].values():
    for h in'RL':
        for p in s[h]:
            for t,d,f,b in p['fx']: use.setdefault(f,set()).add(d)
for b in PL['bul'].values():
    for f,l in((b['fx'],9.),(b['hfx'],0.)):
        if f: use.setdefault(f,set()).add(l)
for b in PL['body'].values():
    for f,_ in b['fx']:
        for k in((2,3,4) if f.endswith('_size') else ('',)): use.setdefault(f+str(k),set()).add(9.)
AS=SP['calledAs']; VAR=ES(B+'export_fx2/magic_tint.json') if os.path.exists(B+'export_fx2/magic_tint.json') else {}

out=[]; open_=[]; notes=[]
ex=open(H_+'/fxg_export.py',encoding='utf8').read().split('KITS_=0')[0]; J0="J=json.load(open(B+'export_fx2/gameplay_fx.json',encoding='utf8'))"; assert ex.count(J0)==1
ex=ex.replace(J0,'J=J_'); fix=[l for l in ex.split('\n') if l.startswith("for q_ in(")]; assert len(fix)==1; ex=ex.replace(fix[0],'')
pre,body=ex.split('for e,f in J[\'effects\'].items():',1); E={'__file__':H_+'/fxg_export.py','__name__':'exp','J_':dict(effects={k:v for k,v in VAR.items()})}; exec(compile(pre,'fxg_export','exec'),E)
for k,v in VAR.items():
    o=v['of']
    for T in('AX','FO'):
        if o in E[T]: E[T][k]=E[T][o]
    for m in v['emitters']:
        if o+'|'+m in E['MD']: E['MD'][k+'|'+m]=E['MD'][o+'|'+m]
exec(compile('for e,f in J[\'effects\'].items():'+body,'fxg_export','exec'),E); out+=E['out']; made={l[4:] for l in out if l[:4]=='C g:'}
SWAP={('relief_dome_01_auto_face','recovery_dome_glow_01'):'relief_dome_glow_01',('relief_flare_01_auto_face','recovery_flare_bar_01'):'relief_flare_bar_01',('fireball_arm_fire_01','fireball_arm_fire_01'):'fireball_arm_fire_01_full',('firestorm_arm_fire_01','firestorm_arm_fire_01'):'firestorm_arm_fire_01_full'}

def lamp(o,l,short,life):
    s=G['lamp'](o,l)
    if not s: return None
    w=s.split(); ev=l.get('#fda8fc66') or {}; n=int(w[10]); ke=[(float(w[11+2*i]),float(w[12+2*i])) for i in range(n)]; cv=ev.get('#897341ee'); be=ev.get('BrightnessEvaluator') or {}
    if not n and ev.get('#91c6a00c')==1 and isinstance(cv,dict): ke=G['blink'](cv.get('#a6d90da4'))
    rc=G['blink']((l.get('RadiusEval') or {}).get('#a6d90da4')) if isinstance(l.get('RadiusEval'),dict) else []
    if rc: w[8]='%.4g'%(100*max(v for _,v in rc))
    fade=ev.get('#092c576f') or 0.05
    if life and not ke: ke=[(0,1),(life,1),(life+fade,0)]
    elif not ke: ke=[(0,1),(1/30,1),(1/30+fade,0)] if short else [(0,1),(1e6,1)]
    elif ke[-1][1]>0: ke=ke+([(ke[-1][0]+fade,0)] if short else [(1e6,ke[-1][1])])
    return ' '.join(w[:10])+' %d '%len(ke)+' '.join('%.4g %.4g'%k for k in ke)

sys.path.insert(0,B+'out'); os.chdir(B+'out'); from fx2_game_out import ctl; import fx2_dec as FD
ALPHA={'global_alpha','alpha_fade','global_alpha_fadeout','global_intensity'}; SIZE={'global_size','global_scale'}
def controls(p):
    G['L'].CUT=60000; r={}
    for x in FD.dump(p):
        for c in x[6]:
            if c[0]=='ParticleInstance': f,R=ctl(c[2]); r.setdefault(f,R)
    return r
def mul(a,b):
    if not a: return b
    at=lambda k,t:np.interp(t,[x for x,_ in k],[y for _,y in k]); return [(t,float(at(a,t)*at(b,t))) for t in sorted({x for x,_ in a+b})]

real=lambda n:n in made or n in set(Cn.values())
SETS_=0
MARK=ES(B+'out/marks.json'); marks=[]; uu=lambda v:[v[0],v[2],v[1]]
seen=0; left=[]; empty=[]; own=set(); plainfx=0; lights=0
for n in sorted(use):
    calls=AS.get(n) or [['cprt',n]]; pf=[s for x,s in calls if x=='cgpr' and s in CG]
    if not pf:
        s=calls[0][1]
        e=eff(s)
        if n in Kn or e==n and real(n): plainfx+=1; continue
        if e: out+=['K '+n,'F g:%s 0 0 0'%e]; seen+=1
        elif s in CP: out.append('K '+n); empty.append((n,'particle file '+s)); seen+=1
        else: left.append(n)
        continue
    if n in Kn and not any(l[0]=='L' for l in Kn[n]): plainfx+=1; continue
    q=[]; P=G['Pre'](CG[pf[0]]); D=P.T; short=max(use[n])<=0.05; C=controls(CG[pf[0]]); turn=None; miss=[]; sz=None; rnd=None
    face=any(c[1]=='LookAtCamera' for x in D for c in x[6]); wind=any(c[0]=='WindGenerator' for x in D for c in x[6])
    for i in [i for i in P.kids[-1] if i not in P.zero]:
        for bone,o,R,dur,fx,li in P.parts(i):
            if bone: notes.append(n+' names the bone '+bone)
            t=G['quat'](R); tu=abs(t[3])<.9999 and bool(fx)
            if tu: turn=t; o=np.array(R).T@np.array(o,float)
            for f,_ in fx:
                g=SWAP.get((pf[0],f)); g=g if g in made else eff(f); cc=C.get(f) or {}; al=[]
                for k,v in cc.items():
                    ks=[tuple(x) for x in v['keys_t_value']] if isinstance(v,dict) and v.get('keys_t_value') else None; kl=k.lower()
                    if kl in ALPHA and ks: al=mul(al,ks)
                    elif kl in SIZE and ks: sz=ks
                    elif kl=='size_scale_xyz' and isinstance(v,dict) and 'Max' in v: rnd=(v['Min'],v['Max'])
                    elif (pf[0],f) not in SWAP: open_.append((n,f,k,str(v)[:90]))
                if not g:
                    miss.append(f); continue
                q.append('F g:%s %s'%(g,' '.join('%.4g'%x for x in(100*o[0],100*o[2],100*o[1]))))
                if al: q.append('P alpha %d '%len(al)+' '.join('%.4g %.4g'%k for k in al))
            life=max([dur]+[0])
            for l in li:
                z=lamp(o,l,short,life)
                if not z and n in Kn:
                    z=[x for x in Kn[n] if x[0]=='L'][0].split(); z=' '.join(z[:10])+(' 2 0 1 1e+06 1' if not short else ' 3 0 1 0.0333 1 0.5 0')
                if z: q.append(z); lights+=1; own|={n} if z.split()[-1]=='0' and max(use[n])<5 and not any(p[4] for i in P.kids[-1] if i not in P.zero for p in P.parts(i)) else set()
                else: notes.append(n+': lamp without a number')
    q=[l for k,l in enumerate(q) if l not in q[:k] or l[0]=='P']
    if miss: empty.append((n,miss))
    if q==['F g:%s 0 0 0'%n] and not(face or turn or sz or rnd) and real(n): plainfx+=1; continue
    if not q and not miss: empty.append((n,'only wind' if wind else 'nothing to show'))
    out.append('K '+n); seen+=1
    if turn: out.append('P turn '+' '.join('%.5g'%x for x in turn))
    if face: out.append('P face')
    if sz: out.append('P size %d '%len(sz)+' '.join('%.4g %.4g'%k for k in sz))
    if rnd: out.append('P any %.4g %.4g'%rnd)
    out+=q
    for m in MARK.get(pf[0],[]): out.append('I %s '%m['k']+' '.join('%.4g'%x for x in [100*c for c in uu(m['c'])]+[100*c for c in m['s']]+uu(m['z'])+uu(m['x']))+' %d '%len(m['keys'])+' '.join('%.4g %.4g'%tuple(k) for k in m['keys'])); marks.append((n,m['k']))
PL['own']=sorted(own); open(DT+'spells.json','w',encoding='utf8',newline='\n').write(json.dumps(PL,ensure_ascii=False,separators=(',',':')))
open(DT+'fxg_magic.txt','w',encoding='utf8',newline='\n').write('\n'.join(out)+'\n')
K2={l[2:] for l in out if l[:2]=='K '}; bad=[n for n in use if n not in K2 and n not in Kn and not eff(n)]
fl=lambda v: [v] if isinstance(v,str) else v
used={l.split()[1][2:] for l in out if l[:2]=='F '}|{f.split(' ')[0] for f in use}; wait=sorted(m for m in NF if m not in Cn and m.split(' ')[0] in used-made); nodraw=[(n,[m for m in fl(v) if m not in NF]) for n,v in empty if any(m not in NF for m in fl(v))]
print('names used',len(use),'| sets written',seen,'lamps',lights,'| plain in fxg.txt',plainfx,'| effects with own values',sorted(made))
tx={l.split()[1] for l in LF+out if l[:2]=='E ' and l.split()[1][0] not in'@~'}; print('pictures to bring into the port',sorted(t for t in tx if not os.path.exists(B+'NexusUE/Content/Ds/fxp/T_%s.uasset'%t))); print('models to bring into the port',sorted({l.split()[1][1:] for l in LF+out if l[:3]=='E @' and not os.path.exists(B+'NexusUE/Content/Ds/fxm/SM_%s.uasset'%l.split()[1][1:])}))
print('marks on the ground',marks); print('held lamps that a one-frame event starts (must be none)',[n for n in use if n in {l[2:] for l in out if l[:2]=='K '} and min(use[n])<=.05<max(use[n]) and any('1e+06' in l for l in '\n'.join(out).split('K '+n+'\n')[-1].split('\nK ')[0].split('\n'))]); print('own end',sorted(own)); print('NOT RESOLVED',sorted(set(left+bad))); print('decoded, but without a picture of its own (only bends the picture, or an empty file)',wait); print('nothing drawn',nodraw); print('controls not used',open_); print('notes',sorted(set(notes)),dict(G['lost']))
