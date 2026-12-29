import sys,os,re,json,glob,math,struct,collections,pickle
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); B=os.path.dirname(H_)+'/'; sys.path[:0]=[B+'out',H_]; os.chdir(B+'out')
import numpy as np, lt_dump as L, fx2_prefab as PF, fx2_anim as AN, fx2_eff as EF, fx2_ids as ID, fx2_esm as SM, trail_data as TD
PF.L.CUT=60000; O='E:/DemonsSouls/data/other/'; C=O+'scripts/cp11/'; J=json.load(open(B+'export_fx2/gameplay_fx.json')); FX=set(J['effects']); D_=B+'NexusUE/Content/Ds/'
out=[]; lost=collections.defaultdict(set); used=collections.defaultdict(set)

def low(s):
    x=0x811c9dc5
    for c in s.upper().encode(): x=((x^c)*0x01000193)&0xffffffff
    return '#%08x'%x
def words(v):
    if isinstance(v,list): return [q for q in v if isinstance(q,str)]
    if not(isinstance(v,str) and v.startswith('hex:')): return []
    b=bytes.fromhex(v[4:]); n=b[0]|b[1]<<8; o=2; r=[]
    for _ in range(n):
        if o>=len(b): break
        z=b[o+1] if b[o]==0 else b[o]; o+=2 if b[o]==0 else 1; r.append(b[o:o+z].decode('latin1')); o+=z
    return r
def floats(v):
    if isinstance(v,str) and v.startswith('hex:'): b=bytes.fromhex(v[4:]); v=struct.unpack('<%df'%(len(b)//4),b)
    return v if v and len(v)==12 else None
def far(v):
    if isinstance(v,dict):
        if 'Vector' in v: return v['Vector'][:3]
        if isinstance(v.get('Offset'),dict): return far(v['Offset'])
        if 'X' in v: return [v[k]['Value'] if v[k].get('_t')=='#1f865589' else struct.unpack_from('<f',bytes.fromhex(v[k]['#a6d90da4'][4:]),11)[0] for k in 'XYZ']
    return [0,0,0]
class Pre:
    def __init__(s,p):
        T=L.B.tree(p); s.T=PF.dump(p); G={}; s.start=collections.defaultdict(list); s.stop=collections.defaultdict(list); s.kids=collections.defaultdict(list); links=[]
        for x in T:
            G[x.g]=(x.i,-1)
            for k,c in enumerate(x.c): G[c.g]=(x.i,k)
        s.up={x[0]:x[3] for x in s.T}; s.zero=set()
        for x in s.T:
            s.kids[x[3]].append(x[0])
            for c in x[6]:
                if c[1]=='BaseGameProperties' and c[2].get('Create')==0: s.zero.add(x[0])
        for x in T:
            for k,c in enumerate(x.c):
                d=L.comp(c); H={low(m):m for m in words(d[2].get('#55d8118d'))} if isinstance(d[2],dict) else {}
                try: K=list(c.links())
                except Exception: continue
                for part,ev,g,m,pay in K:
                    if g in G: links.append((x.i,k,H.get(L.nm(ev)),G[g],L.nm(m)))
        s.vars={}; raw=open(p,'rb').read()
        for x in s.T:
            for c in x[6]:
                if c[1]=='DynamicVariables' and isinstance(c[2].get('Variables'),dict) and str(c[2]['Variables'].get('Variables')).startswith('hex:'):
                    v=bytes.fromhex(c[2]['Variables']['Variables'][4:])
                    for m in re.finditer(rb'([\x20-\x7e]{3,})\.xqm',v):
                        q=v[m.end():m.end()+110]; z=q.find(bytes.fromhex('6af947d104')); n=m[1].decode(); n=n[1:] if ord(n[0])==len(n)-1+4 else n
                        if 0<=z<len(q)-8: s.vars.setdefault(n,struct.unpack_from('<f',q,z+5)[0])
        def act(msg,t,m,deep=0):
            if m=='#74f49552': s.start[msg].append(t[0])
            elif m in('#8aafe6fc','DELETE','#aec95899') : s.stop[msg].append(t[0])
            elif m=='TRIGGER' and t[1]>=0 and deep<2 and L.comp(T[t[0]].c[t[1]])[1] in('Relay','Switch'):
                for i,k,h,t2,m2 in links:
                    if (i,k)==t: act(msg,t2,m2,deep+1)
        for i,k,h,t,m in links:
            if h: act(h,t,m)
    def parts(s,root):
        A=[]
        def walk(i,bone,M,dur):
            x=s.T[i]; o=None; held=None; fx=[]; li=[]
            for c in x[6]:
                if c[1]=='BaseGameProperties':
                    for v in c[2].values():
                        if isinstance(v,dict) and 'Transform' in v: o=floats(v['Transform'])
                if c[0]=='TransformConstraint':
                    bone=c[2].get('#497eeaf4') or bone; M=(np.eye(3),np.zeros(3)); held=far(c[2].get('#0faed9f7'))
                if c[1]=='LifeTimeController' and c[2].get('Duration'): dur=float(c[2]['Duration'])
                if c[0]=='ParticleInstance':
                    for v in c[2].values():
                        if isinstance(v,dict) and 'ParticleSystem' in v: fx.append((os.path.basename(v['ParticleSystem']).replace('.cprt',''),c[1]=='Skinned'))
                if c[0]=='Light': li.append(c[2])
            o=[*(o[:9] if o else [1,0,0,0,1,0,0,0,1]),*held] if held else o or [1,0,0,0,1,0,0,0,1,0,0,0]; N=(M[0]@np.array(o[:9],float).reshape(3,3).T,M[0]@np.array(o[9:],float)+M[1])
            if fx or li: A.append((bone,N[1],N[0],dur,fx,li))
            for j in s.kids[i]:
                if j not in s.zero: walk(j,bone,N,dur)
        bone=None; i=s.up.get(root,-1)
        while i is not None and i>=0 and bone is None:
            for c in s.T[i][6]:
                if c[0]=='TransformConstraint' and c[2].get('#497eeaf4'): bone=c[2]['#497eeaf4']
            i=s.up.get(i,-1)
        walk(root,bone,(np.eye(3),np.zeros(3)),0); VARS.clear(); VARS.update(s.vars); return A
P_={}
def pre(p):
    if p not in P_: P_[p]=Pre(p)
    return P_[p]

SETS_=0
def blink(v):
    v=v if isinstance(v,str) and v.startswith('hex:') else ''; b=bytes.fromhex(v[4:]); n=b[3] if len(b)>7 else 0
    return [struct.unpack_from('<2f',b,7+24*i) for i in range(n)] if n and len(b)>=7+24*n else []
OLD=set(); OLDV=collections.defaultdict(list)
for l in open(D_+'Data/fxg.txt',encoding='utf8'):
    w=l.split()
    if w[:1]==['K']: OLD.add(w[1])
    if w[:1]==['V']: OLDV[w[1],int(w[2])].append((float(w[3]),w[4]))
KIT={}
VARS={}
def val(e):
    if isinstance(e,(int,float)): return e,[],0
    if not isinstance(e,dict): return None,[],0
    t=e.get('_t')
    if t=='#1f865589': return e['Value'],[],0
    if t=='#92a21dc1': return 1,blink(e.get('#a6d90da4')),0
    if t in('#4b3181f7','#2e49d23c'): return VARS.get(e.get('Name')),[],0
    if t=='#0caa5178': return e.get('Offset',1),[],1
    if t=='#664b926a' and e.get('Operator')=='#fa0f333e':
        x,y=val(e.get('A')),val(e.get('B')); return None if None in(x[0],y[0]) else x[0]*y[0],x[1] or y[1],x[2] or y[2]
    return None,[],0
def colour(e):
    if isinstance(e,dict):
        if e.get('_t')=='#6cf465d4': return e['Value'][:3]
        for k in('Start','#e169559a','Input','A'):
            c=colour(e.get(k))
            if c: return c
    return None
HOLD='2 0 1 1e+06 1'
def lamp(o,l):
    ev=l.get('#fda8fc66') or {}; b,ke,w=val(ev['BrightnessEvaluator']) if ev.get('BrightnessEvaluator') else (l.get('Brightness'),blink((ev.get('#897341ee') or {}).get('#a6d90da4') if isinstance(ev.get('#897341ee'),dict) else None),0)
    if not b and l.get('Brightness') and not ev.get('BrightnessEvaluator'): b=l['Brightness']
    if not b: lost['lamp driven by the program'].add(str((ev.get('BrightnessEvaluator') or {}).get('A',{}).get('Name') if isinstance((ev.get('BrightnessEvaluator') or {}).get('A'),dict) else ev)[:80]); return None
    c=colour(ev.get('ColorEvaluator')) or ((l.get('#fd4b7b3d') or {}).get('Color') or [1,1,1])[:3]; r=val(l.get('RadiusEval'))[0] or l.get('Radius') or 3; ex=l.get('EVAdjustment') or {}; ref=ex.get('ReferenceEV'); en=ex.get('Enable')
    return 'L %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %d %d '%(100*o[0],100*o[2],100*o[1],b/(4*math.pi),*c,100*r,int(w)+(2+(4 if ref==5 else 8 if ref is None else 0) if en else 0),len(ke))+' '.join('%.4g %.4g'%k for k in ke)
def kit(fx,li,who,hold=False):
    q=[]; 
    for f,o in fx:
        if f in FX: q.append('F g:%s %.4g %.4g %.4g'%(f,100*o[0],100*o[2],100*o[1]))
        else: lost['not decoded'].add(f)
    q+=[z[:-2]+HOLD if hold and z.endswith(' 0 ') else z for z in(lamp(o,l) for o,l in li) if z]
    if not q: return None
    if len(q)==1 and q[0].startswith('F') and q[0].split()[2:]==['0']*3: return q[0].split()[1][2:]
    q=tuple(dict.fromkeys(q))
    if q not in KIT:
        n='more_'+re.sub(r'[^A-Za-z0-9_]','',next((f for f,_ in fx if f in FX),who)); k=n; i=2
        while k in OLD or k in KIT.values(): k='%s_%d'%(n,i); i+=1
        KIT[q]=k; out.append('K '+k); out.extend(q)
    return KIT[q]
def quat(R):
    S=np.array([[1,0,0],[0,0,1],[0,1,0]],float); M=S@R@S; u,_,v=np.linalg.svd(M); M=u@v
    w=math.sqrt(max(0,1+M[0,0]+M[1,1]+M[2,2]))/2; x=math.sqrt(max(0,1+M[0,0]-M[1,1]-M[2,2]))/2; y=math.sqrt(max(0,1-M[0,0]+M[1,1]-M[2,2]))/2; z=math.sqrt(max(0,1-M[0,0]-M[1,1]+M[2,2]))/2
    return [math.copysign(x,M[2,1]-M[1,2]) if x else 0,math.copysign(y,M[0,2]-M[2,0]) if y else 0,math.copysign(z,M[1,0]-M[0,1]) if z else 0,w]
def count(grp,n):
    for f in KI.get(n,[n]): used[grp].add(f)
KI={}; HERE={'phalanx_death','vanguard_tutorial_death','vanguard_shrine_death','hoplite_ground_slime','phalanx_ground_slime','phalanx_glow'}
def names(): KI.clear(); KI.update({v:[q.split()[1][2:] for q in k if q[0]=='F'] for k,v in KIT.items()})
def answers(A,grp,ends=False):
    r=[]
    for bone,o,R,dur,fx,li in A:
        fx=[q for q in fx if q[0] not in HERE]
        k=kit([(f,(0,0,0)) for f,_ in fx],[((0,0,0),l) for l in li],(bone or 'body')+'_lamp',ends or dur>0)
        if not k: continue
        names(); count(grp,k); r.append('%s %s %g %s'%(bone or '-',' '.join('%.4g'%x for x in [100*o[0],100*o[2],100*o[1]]+quat(R)),dur,k))
    return r

PARTS_=0
MAGIC=re.compile(r'(?i)spell|gods_wrath|warding|protection|electricity|water_veil|regeneration|resurrection|acid_cloud|poison_cloud|death_cloud|soul_sucker|abnormality|heal_01|cure_01|antidote|cloak|bleeding|player_warp_in|player_archstone_warp|FXDeath|weapon_|_arrow_|telescope|audio|Omission|phantomform|damage_volume|curse|enchant|slime|augite|lantern')
FORM={'SoulFormVFX':'form1','BluePhantomVFX':'form2','BlackPhantomVFX':'form3'}
GRP={}; glines=[]; wear=[]
def group(lines,tag):
    if not lines: return None
    k=tuple(lines)
    if k not in GRP: GRP[k]='%s%d'%(tag,len(GRP)); glines.extend('gen %s %s'%(GRP[k],l) for l in lines)
    return GRP[k]
def of(name,grp):
    p=C+name+'.cgpr'; P=pre(p); r=[]
    for x in P.T:
        for pat,m in FORM.items():
            if x[1].startswith(pat): r+=['%s -%s %s'%(m,m,l) for l in answers(P.parts(x[0]),grp+' form')]
    for m,ts in P.start.items():
        if MAGIC.search(m) or re.match('vanguard_death|phalanx_death',m): continue
        for t in dict.fromkeys(ts):
            e=[q for q,u in P.stop.items() if q!=m and not MAGIC.search(q) and (t in u or any(P.up.get(v)==t for v in u))]
            e=[q for q in e if q.lower()!='startingoffdead']; r+=['%s %s %s'%(m,'|'.join(e) or '-',l) for l in answers(P.parts(t),grp+' '+('ring' if 'ring' in m.lower() else 'stone' if 'eye' in m else 'body' if 'embody' in m else 'state'),bool(e))]
    return r
for p in sorted(glob.glob(C+'parts/_cmn/*.cgpr')):
    n=os.path.basename(p)[:-5]; s=n[:2]
    if n.endswith('_ui') or s not in('bd','hd','am','lg','fc') or n.startswith('fc_') and n not in('fc_m_0000_head','fc_f_0000_head'): continue
    g=group(of('parts/_cmn/'+n,'player'),'p')
    if g: wear.append('wear %s %s'%('%s_%s'%(n[3:],dict(bd='body',hd='helm',am='arms',lg='legs')[s]) if s!='fc' else n[3]+'_face',g))
if len({group(of('parts/_cmn/'+os.path.basename(p)[:-5],'player'),'p') for p in glob.glob(C+'parts/_cmn/fc_?_0000_head*.cgpr') if not p.endswith('_ui.cgpr')})==1: wear.append('wear face '+next(w.split()[2] for w in wear if w.startswith('wear m_face ')))
else: print('heads differ')
g=group(of('characters/_cmn/c0000_main_localplayer','player'),'p'); wear.append('wear player '+g)
ALWAYS={'c5000':['Ground_Slime_01'],'c5001':['Ground_Slime_01','head_light'],'c3110':['','follow_light_pink1','follow_light_blue1'],'c7150':['staff_fire_effect'],'c2020':['head_glow']}
def creature(c,f):
    r=of('characters/_cmn/'+f,c); P=pre(C+'characters/_cmn/'+f+'.cgpr')
    for x in P.T:
        n=x[1] or ''
        if n and n in ALWAYS.get(c,[]): r+=['always %s '%dict(c3110='c3110_VFX_Death_Event',c2020='DeathBegin',c5001='DeathBegin').get(c,'-')+l for l in answers(P.parts(x[0]),c+' always',True)]
        if c=='c3110' and x[0]==0: 
            fx=[os.path.basename(v['ParticleSystem'])[:-5] for q in x[6] if q[0]=='ParticleInstance' for v in q[2].values() if isinstance(v,dict) and 'ParticleSystem' in v]; r+=['always c3110_VFX_Death_Event - 0 0 0 0 0 0 1 0 '+q for q in fx]; used['c3110 always'].update(fx)
        if n in('dregling_bp_fadein','blackphantom_dregling_death','blackphantom_boletariaknight_death','non_c0000_humanoid_death') and not any(x[0] in q for q in P.start.values()): r+=[('begin3' if 'fadein' in n else 'gone3' if 'black' in n else 'gone')+' - '+l for l in answers(P.parts(x[0]),c+' phantom')]
    return list(dict.fromkeys(r))
M_=ID.raw('cp11models.crmp'); NP=json.load(open(B+'export_bol/data/NpcParam.json',encoding='utf8'))
PORT=['c1030','c2000','c2010','c2020','c3110','c5000','c5001','c5120','c5130','c7080','c7130','c7150']; KIND={}
for c in PORT:
    q='$/CP11DEMONSSOULS/DVDROOT/CHR/%s/%s.MODEL'%(c.upper(),c.upper()); f=M_.get(ID.fnv(q)); KIND[c]=os.path.basename(f)[:-5]
    g0=group(creature(c,KIND[c]),'c'); wear.append('wear %s %s'%(c,g0))
    for n in NP:
        f=M_.get(ID.fnv(q+'?CHRID%d'%n['id']))
        if f:
            f=os.path.basename(f)[:-5]; KIND[c,n['id']]=f; g=group(creature(c,f),'c')
            if g!=g0: wear.append('wear n%d %s'%(n['id'],g))
for k,v in TD.all_().items():
    if k.startswith('wp_'): wear.append('size %s %d'%(k.replace("'",''),1+sum(v[1]>=t for t in(.201,.401,.601,.801))))
for n in NP:
    if n['drawType']==2: wear.append('form %d 3'%n['id'])
rd=lambda n:json.load(open(B+'export_bol/data/%s.json'%n,encoding='utf8')); BE={}
for b in rd('BehaviorParam'): BE.setdefault(b['id'],b)
SE={x['id']:x for x in rd('SpEffectParam')}; ST={48:24003,49:24004,52:24007,54:24019,67:24006,68:24006,70:24009,71:24010,72:24011,73:24025,74:24026,75:24005,76:24021,77:24008}
for a in rd('EquipParamAccessory'):
    s=SE.get(BE.get(a['behaviorId'],{}).get('spEffectId')); i=s and ST.get(s['stateInfo']); m=i and EF.E.get(i)
    if m and '|' in m: wear.append('ring %d %s %g'%(a['id'],m.replace('|',' '),s['conditionHp']))

for a in rd('EquipParamGoods'):
    b=BE.get(a['behaviorId']); i=22600+b['sfxVariationId'] if b and b.get('sfxVariationId',0)>0 else 0; m=i and EF.E.get(i)
    if not m: continue
    if '|' in m and not any(q.split()[2]==m.split('|')[0] for q in glines): continue
    if '|' in m: wear.append('goods %d say %s'%(a['id'],m.replace('|',' ')))
    elif m.endswith('.cprt') or m.endswith('.cgpr'):
        f=m.split('/')[-1][:-5]
        if f in FX: wear.append('goods %d show %s spine1'%(a['id'],f)); used['goods'].add(f)
        else: lost['not decoded'].add(f)

CH=dict(c0000_main='knight',c1030_vanguard='c1030',c2000_dregling='c2000',c2010_boletariasoldier='c2010',c2020_boletariaknight='c2020',c3110_chrystallizard='c3110',c5000_phalanxhoplite='c5000',c5001_phalanx='c5001',c5120_bluedragon='c5120',c5130_reddragon='c5130',c7080_monumental='c7080',c7130_blacksmithboldwin='c7130',c7150_maideninblack='c7150')
EV=pickle.load(open('fx2_anim.pkl','rb')); GEN_=re.compile(r'(?i)(SpawnGameObjects?|Sfx|FootEffect|Particles?|Effect|light|hand light|.*particle ?\d*)')
def sure(en,src): m=re.search(r'\d+',src); return src=='own' or not GEN_.fullmatch(en) and (not m or int(m[0])<=400)
def cesm1(p):
    T,_,_=SM.graph(p); return sorted({os.path.basename(a)[:-5] for x in T for a in SM.assets(x) if a.endswith('.cprt')})
import flver_dmy
from flver_dmy import bone_name
DMY={}
def dummy(c,b):
    k=c if c!='knight' else 'c0000'; m=re.match(r'dummy (\d+)',b or '')
    if not m: return '-'
    if k not in DMY: DMY[k]={r:o for r,_,o,_ in flver_dmy.load(k)[0]}
    o=bone_name(DMY[k].get(int(m[1])),k); return o or '-'
PATHS={os.path.basename(p):p for k in('cgpr','cesm') for p in glob.glob(O+'**/*.'+k,recursive=True) if '/worlds/' not in p.replace('\\','/')}
DUM=json.load(open(D_+'Data/dmy.json',encoding='utf8')); DONE=re.compile(r'(?i)vanguard_death|phalanx_death|phalanx_glow|turpentine|weapon_attack_vfx|^weapon_drop|^DropWeapon|audio|sound|haptic|shake'); nclip=collections.Counter(); seen=set(); cl=[]
def vf(b): return b if b and b not in('(bone)','None') and ' ' not in b else '-'
for ch,c in CH.items():
    if ch not in EV:
        try: EV[ch]=dict(M=AN.events(ch)[2])
        except Exception as e: print('no events',ch,repr(e)[:80]); continue
    have={int(m[1])*10000+int(m[2]) for p in glob.glob(D_+c+'/**/*.uasset',recursive=True) for m in [re.search(r'a(\d\d)_(\d{4})\.uasset$',p)] if m}; SAY={l.split()[2] for l in glines} if 0 else set()
    G=[w.split()[2] for w in wear if w.split()[1] in(('player',) if c=='knight' else (c,)) or c=='knight' and w.startswith('wear m_8010_fluted')]+[w.split()[2] for w in wear if w[:6]=='wear n' and c!='knight' and KIND.get((c,int(w.split()[1][1:])))]
    for l in glines:
        if l.split()[1] in G: SAY.add(l.split()[2]); SAY.update(l.split()[3].split('|'))
    for (cf,stt),evs in EV[ch]['M'].items():
        m=re.match(r'a(\d\d)_(\d{4})$',cf)
        if not m or int(m[1])*10000+int(m[2]) not in have or re.search('Magic',stt) or 'Miracle' in stt and not cf.endswith('7570'): continue
        key=int(m[1])*10000+int(m[2])
        for t,en,a,x in evs:
            if str(x.get('track')).startswith('CP11Stay'): continue
            ln=x.get('2d49c7d4') or 0; ok=sure(en,x['src'])
            for q,b in a:
                f=q.split('/')[-1]
                if 'footstep_footprint' in f:
                    h=re.search('(?i)soft|hard',en)
                    if h and vf(b)!='-': cl.append('foot %s %d %g %s %s'%(c,key,t,b,h[0].lower())); nclip[c,'foot']+=1
                    else: lost['foot without soft or hard'].add(c+' '+cf+' '+en)
                    continue
                if DONE.search(f) or f=='(bone)': continue
                ks=[]
                if f.startswith('id:'):
                    i=int(f[3:]); r=EF.E.get(i)
                    if i==250 or not r: 
                        if i!=250: lost['number without a file'].add('%s %d'%(c,i))
                        continue
                    if '|' in r or '/' not in r:
                        if not DONE.search(r) and not MAGIC.search(r): cl.append('say %s %d %g %g %s %s'%(c,key,t,ln,*r.split('|')[:1],(r.split('|')+['-'])[1])); nclip[c,'say']+=1
                        continue
                    f=r.split('/')[-1]
                if re.search(r'rainbow|axis_finder|debug',f): lost['placeholder of the makers'].add(c+' '+f); continue
                if f.endswith('.cprt'): ks=[(f[:-5],'-')]
                elif f in PATHS and f.endswith('.cesm'):
                    z=cesm1(PATHS[f]); 
                    if len(z)==1: ks=[(z[0],'-')]
                    elif z: lost['set that chooses by itself'].add(c+' '+f)
                elif f in PATHS and f.endswith('.cgpr'):
                    P=pre(PATHS[f]); r=[i for i in P.kids[-1] if i not in P.zero] if -1 in P.kids else [0]; z=[y for i in r for y in P.parts(i)]
                    if z: 
                        k=kit([(e_,o) for _,o,_,_,fx,_ in z for e_,_ in fx],[(o,l) for _,o,_,_,_,li in z for l in li],f[:-5],ln>=.1 or max(y[3] for y in z)>0); ks=[(k,next((y[0] for y in z if y[0]),'-'))] if k else []
                        if z and max(y[3] for y in z)>0: ln=max(y[3] for y in z)
                for k,b2 in ks:
                    if k in HERE: continue
                    if k not in FX and k not in OLD and k not in KIT.values(): lost['not decoded'].add(k); continue
                    if not ok: lost['clip owner not certain'].add('%s %s %s'%(c,cf,k)); continue
                    if any(abs(t-t0)<.06 and (k0==k or k0.split('_f')[0] in k or k.replace('more_','').split('_0')[0] in k0) for t0,k0 in OLDV[c,key]): continue
                    if c=='knight' and key==8283: continue
                    s='%s %d %g %s %s %g'%(c,key,t,k,vf(b) if vf(b)!='-' else dummy(c,b) if dummy(c,b)!='-' else vf(b2),ln if ln>=.1 else 0)
                    if s not in seen: seen.add(s); cl.append('clip '+s); nclip[c,'clip']+=1; names(); count('clips '+c,k)
            ms=[q for q in(x.get('msg') or []) if isinstance(q,str)]
            if ms and ok and (SAY&set(ms) or ms[0] in('death_dissolve_vfx',)) and not MAGIC.search(ms[0]):
                s='say %s %d %g %g %s %s'%(c,key,t,ln if len(ms)>1 else 0,ms[0],ms[1] if len(ms)>1 else '-')
                if s not in seen: seen.add(s); cl.append(s); nclip[c,'say']+=1
            elif ms and re.search('(?i)vfx|glow|flee|lite',ms[0]) and not MAGIC.search(ms[0]) and not DONE.search(ms[0]): lost['message nobody here answers' if ok else 'message, clip owner not certain'].add('%s %s %s'%(c,cf,ms[0]))
GND='stone_outdoor stone_indoor earth wood grass gravel snow ice iron sand wood_rotten water_puddle water_ankle_deep swamp poison_swamp mud shining_water chimera_swamp lava cloth ceramic glass bone metal_grate flesh blood_swamp blood_ankle_deep nexus_portal_floor'.split(); step=[]
for pr in('footstep_','footstep_soul_','stomp_'):
    for g in GND:
        for w in('_dry','_wet_foot','_wet_surface'):
            for h in('_soft','_hard'):
                if pr+g+w+h in FX: step.append(pr+g+w+h)
out=['# made by tools/fxg_more.py; see there for the words']+out+glines+wear+cl
open(D_+'Data/fxmore.txt','w',newline='\n',encoding='utf8').write('\n'.join(out)+'\n')
json.dump(dict(used={k:sorted(v) for k,v in used.items()},lost={k:sorted(v) for k,v in lost.items()},steps=step,kinds={str(k):v for k,v in KIND.items()}),open(B+'out/fx_more.json','w'),indent=1)
print(len(out),'lines;',len(KIT),'new sets;',len(GRP),'groups;',len(glines),'answers;',dict(nclip)); print('steps',len(step))
for k,v in used.items(): print('USED',k,len(v),sorted(v)[:60])
for k,v in lost.items(): print('LOST',k,len(v),sorted(v)[:50])
