import json,re,math,os,struct
B='E:/DemonsSouls/source/nexus_ue/'; J=json.load(open(B+'export_fx2/gameplay_fx.json',encoding='utf8')); out=[]; tex=set(json.load(open(B+'export_fx2/used_tex.json'))); skip=[]
SOFT=lambda d:(lambda v:1e4/v if v>0 else 0)(d.get('soft_fade_cm') or 0)
def mm(x,d=(0,0)): return (x['min'],x['max']) if isinstance(x,dict) and x.get('min') is not None else d
AX=json.load(open(os.path.dirname(os.path.abspath(__file__))+'/../export_fx2/axes.json'))
FO=json.load(open(os.path.dirname(os.path.abspath(__file__))+'/../export_fx2/follow.json'))
num=lambda x:(x.get('mean') or 0) if isinstance(x,dict) else (x or 0)
MD=json.load(open('E:/DemonsSouls/source/nexus_ue/export_fx2/models.json'))
def model_rows(f,e,d,n,gap=1,drag=2,S=None):
    g=re.sub(r'_[0-9a-f]{8}$','',d['model'].split('/')[-1][:-5]); q=MD.get(f+'|'+e)
    if not q or re.search('^arrow_|spear|flaming_bottle',g): return None
    ax=0
    for a,j in((0,1),(1,3),(2,2)):
        if all(abs(m[a][a]-1)<.01 for m in q['first']): ax=j; break
    q0,q1=mm(d.get('model_turn_deg_per_s')); q0,q1=(0,0) if q1<1 else (q0,q1)
    if g.startswith('vfx_'): q0,q1=(q0,q1) if 'ivy' in g else (0,0)
    S=S or [mm((d.get('start_cm') or {}).get(a)) for a in 'xyz']; V=[mm((d.get('start_velocity_cm_s') or {}).get(a)) for a in 'xyz']; l0,l1=mm(d['life_s'],(1,1)); lm=num(d['life_s']) or 1; sd=mm(d.get('sideways_cm_over_life')); G=(1-math.exp(-drag*lm))/drag
    if sd[1]-sd[0]<.3*max(V[0][1]-V[0][0],V[1][1]-V[1][0])*G: V=[(0,0)]*3
    pk=max(max(z[1:]) for z in q['size']) or 1; mo=d['curves']; r=lambda t:min(mo,key=lambda k:abs(k['t']-t)).get('move') or [0,0,0]
    av=sum(q['peak'])/2 or 1; ks=[[z[0],1,1,1,z[1],z[3],z[2],*r(z[0])] for z in q['size']]
    row=[1,1,1,0,1,n,l0,l1,*[x for a in S for x in a],*[x for a in V for x in a],q['peak'][0]/av,q['peak'][1]/av,0,0,0,0,q0,q1,0,1,0,40,50,drag,-1,0,gap,len(ks)]+[x for k in ks for x in k]
    return ['E @'+g+' '+' '.join('%.4g'%float(x) for x in row),'Z %d'%ax]
def ripple_row(d,n,gap=1,drag=2,S=None):
    S=S or [mm((d.get('start_cm') or {}).get(a)) for a in 'xyz']; l0,l1=mm(d['life_s'],(1,1)); ks=[]; w=10; c=1
    for k in d['curves']:
        if 'w' in k: w=k['w']; c=sum(k['rgb'][:3])/3
        ks.append([k['t'],w,w,(k.get('op') or 0)*c,1,1,1,0,0,0])
    return 'E ~ '+' '.join('%.4g'%float(x) for x in [1,1,0,0,1,n,l0,l1,*[x for a in S for x in a],0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,1,0,25,30,drag,-1,0,gap,len(ks)]+[x for k in ks for x in k])
nn=lambda v:[0 if a is None else a for a in (v or [0,0,0])]
def births(d):
    b=d.get('burst'); r=d.get('rate_per_s'); ra=d.get('rate_per_s_by_effect_age')
    if isinstance(b,dict) and b.get('total_by_age'): return [tuple(x) for x in b['total_by_age']],0
    if r and isinstance(b,list) and b and b[0][0]==0: return None,num(r)
    if d.get('stay'): return None,b[0][1]/num(d['life_s'])
    if isinstance(b,list) and b:
        q=[]; t=0
        for a,n in b: q.append((a,t)); t+=n; q.append((a+.001,t))
        return q,0
    if ra:
        q=[(0,0)]; t=0; p=(0,ra[0][1])
        for a,n in ra: t+=(a-p[0])*(n+p[1])/2; q.append((a,t)); p=(a,n)
        return q,0
    if r: return None,num(r)
    return [(0,0),(.001,d['max_alive']/20)],0
import fnmatch
DRAWN=json.load(open(B+'export_fx2/drawn_share.json'))
def drawn(eff,name,d):
    for k,v in DRAWN.items():
        if '|' in k and fnmatch.fnmatch(eff,k.split('|')[0]) and k.split('|')[1]==name: return v[0]/v[1]
    return 1.0
def layer(d,name,par,ems):
    if 'flowpfx' in (d.get('texture') or '') and d.get('extra_textures'):
        x=d['extra_textures'][0]; g=re.search(r'_(\d+)x(\d+)_pfx',x); d=dict(d,texture=x,cols=int(g[1]) if g else 1,rows=int(g[2]) if g else 1)
        if g: d['sheet_fps']=(lambda v:{'mean':v,'min':v,'max':v})(30 if num(d['life_s'])>=3 else int(g[1])*int(g[2])/num(d['life_s'])*.98)
    dist='distortion' in (d.get('pass_') or '')
    t=(d.get('texture') or '')[:-4]; full=[k for k in (d.get('curves') or []) if 'w' in k]; ghost=not full
    if 'height field (micro)' in (d.get('pass_') or '') and d.get('curves'):
        bs,rate=births(d); pm=num(d.get('spawn_per_metre_moved')); n=int(min(max(math.ceil(rate*mm(d['life_s'],(1,1))[1] if rate else bs[-1][1] if bs else pm*5),1),60)); out.append(ripple_row(d,n)); bl=bs or []; out.append('G '+' '.join('%.4g'%x for x in [rate,pm,0,0,0,0,-1,0,len(bl),*[x for a in bl for x in a]])); EXT.append(None); return n,num(d['life_s']) or 1
    if d.get('model'):
        bs,rate=births(d); pm=num(d.get('spawn_per_metre_moved')); n=int(min(max(math.ceil(rate*mm(d['life_s'],(1,1))[1] if rate else bs[-1][1] if bs else pm*10),1),max(d['max_alive'],1),60)); g=model_rows(EFF,name,d,n)
        if not g: return None
        out.append(g[0]); bl=bs or []; out.append('G '+' '.join('%.4g'%x for x in [rate,pm,0,0,0,0,-1,0,len(bl),*[x for a in bl for x in a]])); EXT.append(g[1]); return n,num(d['life_s']) or 1
    if d.get('model') or ('distort' in t and not dist) or 'height field' in (d.get('pass_') or '') or 'isable' in name: return None
    if ghost and 'parent' not in name.lower() and not any(x.get('child_of_parent') for x in ems.values()): return None
    S=[mm((d.get('start_cm') or {}).get(a)) for a in 'xyz']; V=[mm((d.get('start_velocity_cm_s') or {}).get(a)) for a in 'xyz']; l0,l1=mm(d.get('life_s'),(1,1)); lm=num(d.get('life_s')) or 1
    bs,rate=births(d); pm=num(d.get('spawn_per_metre_moved')) ; child=bool(d.get('child_of_parent')) and par is not None
    sh=drawn(EFF,name,d)
    if sh<1: rate*=sh; bs=[(x,y*sh) for x,y in bs] if bs else bs; pm*=sh
    if child: n=rate*par[2] if rate else bs[-1][1]; n=n*par[1]
    else: n=rate*l1 if rate else bs[-1][1] if bs else pm*20
    if pm and not child: n=min(max(pm*l1*30,8),600)
    n=int(min(max(math.ceil(n),1),max(1,round(max(d['max_alive'],1)*sh))*(1 if not child else 4),6000)); 
    w=d.get('width_cm') or {}; pk=max([k['w'] for k in full] or [1]) or 1; wv=(w['min']/pk,w['max']/pk) if w.get('mean') and w.get('min') is not None else (1,1)
    nf=re.search(r'depth_m\*([\d.e-]+) \+ (-?[\d.e-]+)',d.get('near_fade') or ''); na,nb=(float(nf[1]),float(nf[2])) if nf else (0,1)
    dl=d.get('distance_limit') or {}; d0=dl.get('full_up_to_m') or 60; d1=dl.get('none_from_m') or max(80,d0+20); f0,f1=mm(d.get('sheet_fps')); g0,g1=mm(d.get('first_frame')); q0,q1=mm(d.get('roll_deg_per_s')); fc=d.get('faces_camera'); face=0 if fc is not None and fc<.5 and not d.get('lit_by_scene') else 1
    ks=[]; last=full[0] if full else {'w':0,'h':0,'rgb':[0,0,0]}
    for k in d.get('curves') or [{'t':0,'op':0}]:
        if 'w' in k: last=k
        s=k if 'w' in k else (full[0] if full and k['t']<=full[0]['t'] else last); ks.append([k['t'],s['w'],s['h'],k.get('op') or 0,*(s.get('rgb') or [1,1,1])[:3],*nn(k.get('move') or s.get('move'))])
    ax=AX.get(EFF,{}).get(name) or {}
    if not ax and d.get('fixed_plane'):
        fp=d['fixed_plane']; nz='game z' in fp; nx='game x' in fp; nu='along up' in fp
        if nz or nx or nu: ax={'mode':'plane','axis':[0,0,1] if nz else [1,0,0] if nx else [0,1,0],'x':[0,1,0] if nx else [1,0,0],'local':True,'fades':'faces the camera' in fp}
    if ax.get('ribbon'):
        c=full[0].get('rgb') or [1,1,1]; R=ax['ribbon']; ks=[[q[0],q[1],q[1],q[2],*c[:3],0,0,0] for k,q in enumerate(R) if k<8 or k%3==0 or k==len(R)-1]; ks.append([1,0,0,0,*c[:3],0,0,0]); n=20; wv=(1,1)
    if ax.get('mode') in('plane','axial'): q0=q1=0
    hi=max(ks,key=lambda k:k[3]); sp=max(abs(x) for a in V for x in a); along=int(hi[2]>1.5*max(hi[1],1e-3) and (sp>20 or max(abs(x) for x in ks[-1][7:10])>15) and not t.startswith('fire') and face and ax.get('mode') in(None,'free'))
    skin=int((EFF.endswith('_skinned') and 'vfx_axis' in (d.get('start_mesh') or '')) or 'skinned' in str(d.get('born_on')) or bool(re.search('characters/',d.get('start_mesh') or ''))); df=d.get('dissolve_front') or {}
    v=(d.get('opacity_by_camera_distance') or {}); by=sorted((float(a),b) for a,b in v.items())
    if EFF.startswith('turpentine'):
        z=ks[0][8]
        for k in ks: k[8]-=z
    row=[d['cols'],d['rows'],int(bool(d.get('lit_by_scene'))),min(1,d.get('additive_share') or 0),face,n,l0,l1,*[x for a in S for x in a],*[x for a in V for x in a],*wv,f0,f1,g0,g1,q0,q1,na,nb,SOFT(d),d0,d1,2,-1,0,1,len(ks)]+[x for k in ks for x in k]
    row+=[int(name=='screen_fade'),1,len(by)]+[x for a in by for x in a]
    if t: tex.add(t)
    out.append('E '+('%' if dist else '')+(t or 'default_pfx')+' '+' '.join('%.4g'%float(x or 0) for x in row))
    bl=bs or []; out.append('G '+' '.join('%.4g'%x for x in [rate,pm if not child else 0,along,skin,int(child),int(ghost),df.get('radius_at_start_cm') or -1,df.get('speed_cm_s') or 0,len(bl),*[x for a in bl for x in a]]))
    EXT.append(('X %d '%{'plane':1,'axial':2,'ribbon':3}[ax['mode']]+' '.join('%.4g'%q for v in (ax.get('axis') or [0,0,1],ax.get('x') or [1,0,0]) for q in (v[0],v[2],v[1]))+' %d %d'%(bool(ax.get('local')),bool(ax.get('fades')))) if ax.get('mode') in('plane','axial','ribbon') else None)
    return n,lm
UNMEASURED_=0
for q_ in('curves','start_velocity_cm_s'): J['effects']['player_archstone_teleport_skinned']['emitters']['Your Emitter Name'][q_]=J['effects']['player_archstone_shard_teleport_skinned']['emitters']['Your Emitter Name'][q_]
for e,f in J['effects'].items():
    n0=len(out); out.append('C g:'+e); EFF=e; EXT=[]; ems={k:v for k,v in f['emitters'].items()}; par=None; i=0
    for m,d in ems.items():
        b=d.get('burst'); op=[k['op'] for k in d.get('curves') or [] if 'op' in k]; lasting=any(x.get('rate_per_s') for x in ems.values())
        if lasting and isinstance(b,list) and len(b)==1 and b[0]==[0.0,1.0] and not d.get('rate_per_s') and ('1 constant' in m or (op and min(op)==max(op) and 'arent' not in m and 'distortion' not in m.lower() and not d.get('start_mesh'))): d['stay']=1; print('stays:',e,m)
    for m in sorted(ems,key=lambda m:bool(ems[m].get('child_of_parent'))):
        d=ems[m]; r=layer(d,m,par,ems)
        if r is None: skip.append(e+'/'+m); continue
        kid=any(x.get('child_of_parent') for x in ems.values())
        if not d.get('child_of_parent') and kid and ('parent' in m.lower() or d['samples'][1]==0): bs,rt=births(d); par=(i,max(1,bs[-1][1] if bs else rt*r[1]),r[1]); out[-1]+=' 1'
        if EXT[-1]: out.append(EXT[-1])
        z=FO.get(e,{}).get(m)
        if z and (z['follow'] or (z['fade'] is not None and z['fade']>=0)): out.append('Y %d %.4g'%(z['follow'],-1 if z['fade'] is None else z['fade']))
        i+=1
    if len(out)==n0+1: out.pop()
KITS_=0
def col(c):
    if isinstance(c,list): return c[:3],0
    s=json.dumps(c); m=re.search(r'"color": \[([^\]]+)\]',s); return [float(x) for x in m[1].split(',')][:3],1
def lum(b):
    if isinstance(b,(int,float)): return b,None,0
    s=json.dumps(b); k=re.search(r'"keys_t_value": (\[\[.*?\]\])',s); nums=[float(x) for x in re.findall(r'"A": ([\d.]+)',s)]+[float(x) for x in re.findall(r'"#(?:397c8c81)": ([\d.]+)',s)]
    return max(nums or [0]),json.loads(k[1]) if k else None,int('noise' in s or '243de617' in s)
seen={}; LK=[]
for g,v in J['items'].items():
    for k,x in v.items():
        for p,parts in (x.get('prefabs') or {}).items():
            q=[]
            for a in parts:
                o=a.get('position_cm') or [0,0,0]
                for z in a.get('particles') or []:
                    if z['effect'] in J['effects'] and not('ordinary_' in p and ('fire' in z['effect'] or z['effect'].endswith('_orange'))): q.append('F g:%s %.4g %.4g %.4g'%(z['effect'],*[float(y) if isinstance(y,(int,float)) else 0 for y in o]))
                for l in a.get('lights') or []:
                    c,f1=col(l['colour_linear']); b,ke,f2=lum(l['brightness']); ke=ke or []
                    if ke and not b: b=max(y for _,y in ke) or 1; ke=[[x,y/b] for x,y in ke]
                    q.append('L %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %d %d '%(*[float(y) if isinstance(y,(int,float)) else 0 for y in o],b/(4*math.pi)*(__import__('skydome').mean('$/textures/lighting/gobos/****/loot_pickup_cubegobo.ctxr') if 'loot_pickup_cubegobo' in str(l.get('gobo')) else 1),*c,float(l["radius_cm"]) if isinstance(l["radius_cm"],(int,float)) else 300,int(bool(f1 or f2))+2*int(bool((l.get('exposure_adjust') or {}).get('Enable')))+4*int((l.get('exposure_adjust') or {}).get('ReferenceEV')==5)+8*int((l.get('exposure_adjust') or {}).get('ReferenceEV') is None),len(ke))+' '.join('%.4g'%float(y) for a2 in ke for y in a2))
            if q:
                q=list(dict.fromkeys(q)); name=p if p[:2] not in('c0','c1','c2','c5','am','m0','o0') else k
                if name in seen and name==p: continue
                seen[name]=seen.get(name,0)+1; out.append('K '+name+('_%d'%seen[name] if seen[name]>1 else '')); out+=q
def blink(v):
    v=v if isinstance(v,str) and v.startswith('hex:') else ''; b=bytes.fromhex(v[4:]); n=b[3] if len(b)>7 else 0
    return [struct.unpack_from('<2f',b,7+24*i) for i in range(n)] if n and len(b)>=7+24*n else []
for n,q in json.load(open(os.path.dirname(os.path.abspath(__file__))+'/../out/miss_kits.json')).items():
    if n in seen: continue
    g=['F g:%s %.4g %.4g %.4g'%(f,100*o[0],100*o[2],100*o[1]) for f,o,_ in q['fx'] if f in J['effects']]
    for o,l in q['lights']:
        ev=l.get('#fda8fc66') or {}; c=((ev.get('ColorEvaluator') or {}).get('Value') or l['#fd4b7b3d']['Color'])[:3]; b=l['Brightness']/(4*math.pi); ke=blink((ev.get('#897341ee') or {}).get('#a6d90da4')); T=12.0
        g.append('L %.4g %.4g %.4g %.4g %.4g %.4g %.4g %.4g %d %d '%(100*o[0],100*o[2],100*o[1],b,*c,float(l['Radius']),10*int(bool((l.get('EVAdjustment') or {}).get('Enable'))),len(ke))+' '.join('%.4g %.4g'%k for k in ke)); LK.append((n,ke))
    if g: seen[n]=1; out.append('K '+n); out+=g
MK=json.load(open(B+'out/marks.json')); n0=0; o2=[]; cur=None; uu=lambda v:[v[0],v[2],v[1]]
for l in out:
    o2.append(l)
    if l[:2]=='K ':
        for q in MK.get(l[2:],[]): o2.append('I %s '%q['k']+' '.join('%.4g'%x for x in [100*c for c in uu(q['c'])]+[100*c for c in q['s']]+uu(q['z'])+uu(q['x']))+' %d '%len(q['keys'])+' '.join('%.4g %.4g'%tuple(k) for k in q['keys'])); n0+=1
out=o2; print('marks',n0,'kits without',[k for k in MK if 'K '+k not in out][:20])
H=J['hit_tables']; 
for s,t in H['environment'].items():
    for a,l in t.items():
        if l: out.append('H %s|%s %s'%(s,a,' '.join(l)))
for n,t in H['armour'].items():
    for a,l in t.items(): out.append('H armour%s|%s %s'%(n,a,' '.join(l)))
for n,t in H['blood'].items():
    for a,l in t.items(): out.append('H blood%s|%s %s'%(n,a,' '.join(l)))
rd=lambda n:{r['id']:r for r in json.load(open(B+'export_bol/data/%s.json'%n,encoding='utf8'))} if 0 else {int(r['id']):r for r in (lambda q:q if isinstance(q,list) else q.values())(json.load(open(B+'export_bol/data/%s.json'%n,encoding='utf8')))}
for i,r in rd('NpcParam').items(): out.append('N %d %d'%(i,r['materialSfx']))
for i,r in rd('EquipParamProtector').items(): out.append('A %d %d'%(i,r['defenseMaterialSfx']))
for i,r in rd('Bullet').items(): out.append('B '+' '.join('%g'%x for x in (i,r['sfxId_Bullet'],r['sfxId_Hit'],r['accelInRange'],r['accelOutRange'],r['maxVellocity'],r['minVellocity'],r['shootAngleXZ'],r['Material_AttackMaterial'],r['Material_AttackType'])))
import trail_data as TD
_T=J['items']['4_blows_and_steps']['weapon_swing_trail']['time_line']; _C=set()
for v in _T:
    _C.add(v['character'][:5])
    for e in v['events']: out.append('Jt %s %d %g %g'%(v['character'][:5],int(v['clip'][1:3])*10000+int(v['clip'][4:8]),e['time_s'],e['length_s']))
for k,(n,mu,sc,ed) in TD.all_().items():
    if k[:5] in _C and k.split('_')[-1] in('tutorial','v01','redeyes'):
        u=lambda v:[v[0]*100,v[2]*100,v[1]*100]; out.append('Be %s %d %g '%(k[:5],k[:5]=='c1030',mu)+' '.join('%g'%x for x in u(sc)+[x for a,b in ed for x in u(a)+u(b)]))
by={}
for n in list(seen)+list(J['effects']):
    for d in re.findall(r'0*(\d{4,6})(?!\d)',n): by.setdefault(int(d),n)
for item,ch in(('vanguard_attacks','c1030'),('phalanx_death','c5001'),('vanguard_death','c1030')):
    for v in J['items']['4_blows_and_steps'].get(item,J['items']['5_deaths_and_warps'].get(item,{})).get('time_line',[]):
        done=set()
        for e in v['events']:
            for w in e.get('what') or []:
                n=by.get(int(w[0][3:])) if w[0][:3]=='id:' else w[0].split('.')[0]
                if not n or n not in seen and n not in J['effects'] or (n,e['time_s']) in done: continue
                done.add((n,e['time_s'])); b=w[1] if w[0][:3]!='id:' else '-'; out.append('V %s %d %g %s %s'%(v.get('character',ch)[:5],int(v['clip'][1:3])*10000+int(v['clip'][4:8]),e['time_s'],n,b if b and ' ' not in b else '-'))
for k_,m_ in(('player_death','@death'),('player_warp',None)):
    for v in J['items']['5_deaths_and_warps'][k_]['time_line']:
        if not v['clip'].startswith('a00_'): continue
        for e in v['events']:
            M=e.get('message') or []; w='@death' if 'FXDeath' in M else '@warpin' if 'player_warp_in_vfx' in M else '@warpout' if 'player_archstone_warp_out' in M else None
            if w and (l_:='V knight %d %g %s -'%(int(v['clip'][4:8]),e['time_s'],w)) not in out: out.append(l_)
out+=['K vanguard_eye_lamp','L 0 0 0 0 1 1 1 0 8 0 ']
out+=sum([['K loot_core_'+n,'F g:loot_core_blue_v5 0 0 7.5','L 0 0 7.5 0 1 1 1 0 11 0 '] for n in('wide','near')],[])
open(B+'NexusUE/Content/Ds/Data/fxg.txt','w',newline='\n').write('\n'.join(out)+'\n'); json.dump(sorted(tex),open(B+'export_fx2/used_tex.json','w'))
print('effects',sum(o[0]=='C' for o in out),'layers',sum(o[0]=='E' for o in out),'kits',len(seen),'hits',sum(o[0]=='H' for o in out),'pictures',len(tex),'left out',len(skip)); print(list(seen)); print({k:(v if len(str(v))<700 else str(v)[:700]) for k,v in H.items() if k!='environment'}); print(list(H['environment']))
print('light curves',LK[:1],len(LK))
