import sys,os,re,json,struct,math,wave,shutil,glob; R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']
import numpy as np
V=R+'export_void/'; OUT=V+'films/'; D='E:/DemonsSouls/data/'; DATA=R+'NexusUE/Content/Ds/Data/film.json'; OFF=48000.
ROOM={'m02':D+'other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr','m01':D+'other/scripts/worlds/m01_00_00_00/_cmn/m01_00_everywhere.cgpr'}
SRC={'20001':('export_bol/film/film.json','m02'),'20000':('export_bol/film/film.json','m02'),'10':('export_void/wake/film.json','m01'),'15':('export_void/films/film.json','m01'),'25':('export_void/films/film.json','m01')}
GOBOS=set()
def build():
    import lt_lights as Q, lt_dump as L, film_export as F, snd_build as SB
    fnv=L.lt_names.fnv; TREE=L.B.tree; FILES=L.files; rd=lambda v,n=3:[round(float(x),n) for x in v]; S=lambda v:' '.join('%.6g'%float(x) for x in v)
    TX={int(a):b.replace('\\n','|').strip() for a,b in re.findall(r'(?m)^[A-Z_]+_(\d+):[0-9A-F]+=(.*)$',open(D+'text/text/ds/_cmn/talk_msg.en.ctxt',encoding='utf-8-sig').read())}
    def subs(f):
        C,N=F.caws(f['name']); by={g:i for q in N for g,i in q}; o=[]
        for q in N:
            b=C[q[0][1]][1]
            if b[:4].hex()!='94f3662a': continue
            rest=F.fields(b)[2]; clip=F.string(F.fields(C[by[F.guids(rest,'bd96a5a8')[0]]][1])[1]['0673e00f']); sh=next((x for x in f['shots'] if clip.startswith('a%04d'%x['shot'])),None)
            if not sh: continue
            for g in F.guids(rest,'bdb6a3ab'):
                d=C[next((x for x in N if x[0][0]==g),[(g,by[g])])[0][1]][1]; t=F.fields(d)[1]; s=F.f32(t['04e4e4df']) if '04e4e4df' in t else 0.; u=F.f32(t['2d49c7d4']) if '2d49c7d4' in t else 1.; kg=F.guids(d,'d71b3a34')[0]
                for _,i in next((x for x in N if any(y[0]==kg for y in x)),[]):
                    v=F.fields(C[i][1])[1].get('73c2051a')
                    if v and s<sh['length']-1e-3: o.append([round(sh['start']+s,4),round(min(u,sh['length']-s),4),TX[struct.unpack('<i',v)[0]]])
        return sorted(o)
    def room(p,scn):
        T=TREE(p); L.B.tree=lambda q:T; L.files=lambda g:[p]; Q.G['x']='x'
        try: rows=Q.rows('x')
        finally: L.B.tree=TREE; L.files=FILES
        own=[]; cur=None; body=[]; gid={}
        for x in T:
            if x.p<0 and not x.n.startswith(('cut_a','lighting_')): cur=x.n
            if x.p<0 and cur==scn and x.n.startswith('cut_a'): gid[x.g]=x.n
            for c in x.c: gid.setdefault(c.g,None); 
            if x.p<0 and cur==scn and x.n.startswith('cut_a'):
                for c in x.c: gid[c.g]=x.n
            for c in x.c:
                a=L.comp(c)
                if a[0]=='Light' and a[1] in('Point','Spot'): own.append(cur)
                if a[0]=='Model' and cur==scn and x.p>=0:
                    q=x
                    while q.p>=0: q=T[q.p]
                    if q.n.startswith('cut_a'): body.append((q.n,x.n,L.B.xform(x),a[2]['Instance']['Model']))
        assert len(own)==len(rows); sw={}
        for x in T:
            for c in x.c:
                for part,ev,g,m,pl in c.links():
                    if part==0 and gid.get(g) and m in(0x75e259ad,0x40d5953a): sw.setdefault(gid[g],([],[]))[m==0x40d5953a].append(ev)
        return [r for r,o in zip(rows,own) if o==scn],body,sw
    def lampline(kind,pos,d,col,lm,rng,cone,pen,fall,shadow,fog,low,ev,name,nexus):
        mx=max(col) or 1; col=[c/mx for c in col]; cone=cone or 90; pen=10 if pen is None else pen; half=cone/2; inner=max(0,(cone-pen)/2); fire=bool(re.search('fire|torch|brazier|candle|furnace|lantern',name,re.I)) and not nexus
        if nexus:
            teal=col[1]>col[0]; i=lm*mx
            if kind=='spot': v=2600 if i>=1e5 else min(260,4*i**.4)*(3 if teal else 1); half=min(80,half); cd=v/(2*math.pi*(1-math.cos(math.radians(half))))
            else: cd=min(420,i*.03)*(2.5 if teal else .6)/(4*math.pi)
            cd*=1024; fall=0
        else: cd=lm*mx/(math.pi if kind=='spot' else 4*math.pi)
        return 'L %d %d %d %d %d %s %s'%(kind=='spot',fall,bool(shadow),bool(fog),fire,S([*pos,*d,*col,cd,rng*100,half,inner,low or 0,ev.get('ReferenceEV',0),ev.get('MinEV',0) or 0,ev.get('MaxEV',0) or 0]),name.replace(' ','_'))
    def quat(turn,pre=None):
        x,y,z=[math.radians(a) for a in turn]; c,s=math.cos,math.sin
        M=np.array([[c(z),-s(z),0],[s(z),c(z),0],[0,0,1]])@np.array([[c(y),0,s(y)],[0,1,0],[-s(y),0,c(y)]])@np.array([[1,0,0],[0,c(x),-s(x)],[0,s(x),c(x)]]); M=M if pre is None else pre@M; P=np.eye(3)[[0,2,1]]; M=P@M@P
        K=np.array([[M[0,0]-M[1,1]-M[2,2],0,0,0],[M[0,1]+M[1,0],M[1,1]-M[0,0]-M[2,2],0,0],[M[0,2]+M[2,0],M[1,2]+M[2,1],M[2,2]-M[0,0]-M[1,1],0],[M[2,1]-M[1,2],M[0,2]-M[2,0],M[1,0]-M[0,1],M.trace()]])/3
        w,v=np.linalg.eigh(K); return rd(v[:,-1]*(1 if v[3,-1]>=0 else -1),6)
    SKEL={}
    def hook(a,bone,have):
        import char_skel as CS, char_anim as CA
        if a['model'] not in SKEL: SKEL[a['model']]=CS.load(glob.glob(D+'animations/'+dict(c7150='characters/c7150_maideninblack',c5130='characters/c5130_reddragon',c0000='characters/c0000_main')[a['model']]+'/_cmn/*.cskl')[0])
        sk=SKEL[a['model']]; nm=sk['name']; q=sk['parent'][nm.index(bone)]
        while q>=0 and nm[q] not in have: q=sk['parent'][q]
        if q<0: return None
        c=CA.load(a['source']); W=CS.world(CS.mats(c['scale'],c['quat'],c['trans']),sk['parent']); Lo=np.linalg.inv(np.pad(W[:,q,:3],((0,0),(0,1),(0,0)))+np.diag([0,0,0,1.]))@(np.pad(W[:,nm.index(bone),:3],((0,0),(0,1),(0,0)))+np.diag([0,0,0,1.]))
        if abs(Lo-Lo[0]).max()>2e-3: return None
        return nm[q],Lo[0,:3,:3],Lo[0,:3,3]
    def bones(glb):
        b=open(glb,'rb').read(); J=json.loads(b[20:20+struct.unpack_from('<I',b,12)[0]]); return {n.get('name') for n in J['nodes']}
    KIT=json.load(open(R+'export_fx2/gameplay_fx.json'))['effects']; J={}; note=[]; miss=set(); sounds=[]; NOW=json.load(open(DATA)); os.makedirs(OUT+'voice',exist_ok=True)
    for k,(p,lev) in SRC.items():
        f=json.load(open(R+p))['films'][k]; nex=lev=='m01'; off=OFF if nex else 0; scn='scn%06d'%int(k); raw=open(ROOM[lev],'rb').read(); U=lambda v:[v[0]*100,v[2]*100,v[1]*100-off]; say=lambda *a:note.append('%s: %s'%(k,' '.join(map(str,a))))
        at=re.search(re.escape(f['name'].encode())+rb'/animation',raw).start(); i=raw.find(struct.pack('<I',0xba3d4757),at); o=i+4; import cgpr; z,o=cgpr.varint(raw,o); cams=[x.decode() for x in re.findall(rb'a\d{4}_camera',raw[o:o+z])]; assert cams==['a%04d_camera'%s['shot'] for s in f['shots']],(k,cams)
        i=raw.find(struct.pack('<I',0x78fcd97c),at); z,o=cgpr.varint(raw,i+4); plays={x.decode() for x in re.findall(rb'a\d{4}_[a-z]\d{4}\w*',raw[o:o+z])}
        A=[a for a in f['actors'] if 'asset' in a]; skip=[a for a in A if not any(x=='a%04d_%s'%(a['shot'],a['name']) or x.startswith('a%04d_%s_'%(a['shot'],a['name'].split('_')[0])) and int(x.split('_')[2])==int(a['name'].split('_')[1]) for x in plays)]
        for a in skip: say('clip not in the game\'s own list, left out:',a['name'],'shot',a['shot'])
        A=[a for a in A if a not in skip]; N=dict(len=f['length'],shots=[dict(s=s['start'],l=s['length'],dof=int(s['dof']),cam=[[c[0],c[1],c[2],round(c[3]-off,4),*c[4:17]] for c in s['cam']]) for s in f['shots']],act=[])
        for a in A:
            P=list(a['pos']); P[2]=round(P[2]-off,2); e=dict(m='p611' if k=='25' and a['name']=='c0000_0020' else a['model'],a=a['asset'],s=a['start'],l=a['length'],p=P,r=a.get('replaces_object',0))
            if 'path' in a: e['path']=[[q[1],q[2],round(q[3]-off,3)] for q in a['path']]
            N['act'].append(e)
        N['fade']=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']]
        N['snd']=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x]; sounds+=[V.replace('export_void/','')+('export_bol/' if lev=='m02' else 'export_void/')+x['wav'] for x in f['sounds'] if 'wav' in x]
        for x in f['sounds']:
            if x.get('bank') is None: continue
            for q,n in enumerate(('01','04','09','12','18','19')):
                bk=SB.Bank(SB.B+'avatar/vo_avt%s.bnk'%n); m,sr,g=SB.mix(SB.run(bk,bk.N[x['name']],0,{})[0][0]['v'],True); w=OUT+'voice/%s_%d.wav'%(x['name'],q)
                with wave.open(w,'wb') as h: h.setnchannels(m.shape[1]); h.setsampwidth(2); h.setframerate(sr); h.writeframes((np.clip(m*g,-1,1)*32767).round().astype('<i2').tobytes())
                sounds.append(w)
            N['snd'].append([x['name']+'_#.wav',x['time']])
        N['sub']=subs(f); N['lamp']=[]; N['fx']=[]; N['body']=[]
        rows,body,sw=room(ROOM[lev],scn); sig={fnv(e['broadcast'].upper()):e['time'] for e in f['signals'] if e.get('broadcast') and not e['cut_off']}; when={}
        for g in sorted({r['path'].split('/')[0] for r in rows}|{b[0] for b in body}):
            on=[sig[e] for e in sw.get(g,([],[]))[0] if e in sig]; of=[sig[e] for e in sw.get(g,([],[]))[1] if e in sig]; sh=next((s for s in f['shots'] if 'a%04d'%s['shot'] in g),None)
            if not on or not sh: say('lamps of',g,'are never switched on by this film, left out'); continue
            when[g]=(min(on),min([x for x in of if x>min(on)] or [sh['start']+sh['length']]))
        for r in rows:
            g=r['path'].split('/')[0]
            if g not in when: continue
            if r['disabled']: say('lamp',r['name'],g,'is switched off in the room, left out'); continue
            ex=r['excl']; who=2 if 'ExcludeEnv' in ex else 3 if 'ExcludeEnemy' in ex else 1 if 'ExcludeCharacter' in ex else 0; low=0
            if r['bri_kind'] not in('const',): low=max(0,r['bri_min']/r['brightness']) if r['brightness'] else 0
            N['lamp'].append([*when[g],lampline(r['kind'],U(r['t'][9:12]),[-r['t'][6],-r['t'][8],-r['t'][7]],r['color'] or [1,1,1],r['brightness'],r['range_m'],r['cone'],r['penumbra'],{None:0,'#58e3fbf7':1,'#59afed54':2}[r['att']],r['shadow'],r['fog'],low,r['evadj'],r['name'],nex)+' %s %s'%(os.path.basename(r['gobo'])[:-5] if r['gobo'] and r['kind'] in('spot','point') else '-',' '.join('%.4g'%v for v in (r['t'][0],r['t'][2],r['t'][1],r['t'][3],r['t'][5],r['t'][4]))),[],who])
            if r['gobo']: say('lamp',r['name'],g,'has a pattern',r['gobo'].split('/')[-1]); GOBOS.add(r['gobo'])
            if r['units']!='lm': say('lamp',r['name'],'unit',r['units'])
        for g,n,(t,s),m in body:
            if g not in when: continue
            X,Z=[t[0],t[2],t[1]],[t[6],t[8],t[7]]; q=2. if 'plane_xz_2m' in m else 4.; sh='plane_xz_2m' in m
            N['body'].append(['/Game/Ds/film/SM_skycard',*rd(U(t[9:12]),2),*rd(X),*rd(Z),round(q*s[0],4),round(q*s[2],4),1,*when[g],int(sh)])
        def who_is(clip):
            for j,a in enumerate(A):
                b=clip.split('_')
                if b[0]=='a%04d'%a['shot'] and b[1]==a['model'] and (len(b)<3 or int(re.match(r'\d+',b[2])[0])==int(a['name'].split('_')[1])): return j
            return -1
        Bn={}; pts=f.get('attach_points') or {}
        for e in f['effects']:
            if 'effect' not in e or e['cut_off']: continue
            n,ext=e['effect'].rsplit('.',1); bone=e.get('bone'); o=list(e.get('offset') or [0,0,0]); sh=next(s for s in f['shots'] if s['shot']==e['shot']); end=min(e['time']+e['seconds'],sh['start']+sh['length']); j=-1; t0=e['time']
            if bone in pts: q=pts[bone]; o=[a+b for a,b in zip(o,q['offset'])]; bone=q['bone']
            if bone and bone!='bone_root':
                j=who_is(e['clip'])
                if j<0:
                    if not any(x is not e and x.get('bone')==bone and x.get('effect')==e['effect'] and x['shot']==e['shot'] and who_is(x['clip'])>=0 for x in f['effects']): say('effect on a bone without its body:',n,e['clip'],bone)
                    continue
                if j not in Bn: Bn[j]=bones(R+('export_bol/' if lev=='m02' else 'export_void/')+A[j]['clip'])
                if bone not in Bn[j]:
                    h=hook(A[j],bone,Bn[j])
                    if not h: say('bone',bone,'is not in our skeleton of',A[j]['model'],'- effect left out:',n); continue
                    bone,Rt,Tt=h; o=list(Rt@np.array(o,float)+Tt); e=dict(e,turn_m=Rt)
            if ext=='cgpr':
                if 'wind_generator' in n: say('wind',n,t0,'moves cloth and plants only, left out'); continue
                T=L.B.tree(D+'other/'+'particles/cinematic/scn000010_posttutorialintro/_cmn/%s.cgpr'%n)
                for x in T:
                    for c in x.c:
                        a=L.comp(c)
                        if a[0]!='Light': continue
                        d=a[2]; E=d['#fda8fc66']; m=L.B.xform(x)[0][9:12]; po=[u+v for u,v in zip(o,m)]; col=E['ColorEvaluator']['Value'][:3]; lm=E['BrightnessEvaluator']['Value']; rg=(d.get('RadiusEval') or {}).get('Value'); life=next((y for c2 in x.c for q2,y in (L.comp(c2)[2] or {}).items() if q2=='#aeba7832'),None); en=min(end,t0+life) if life else end
                        if not isinstance(rg,(int,float)): say('light',n,'range follows a curve',str(rg)[:200]); rg=d['Radius']
                        if isinstance(E.get('#897341ee'),dict): say('light',n,'has a curve of unknown meaning (#897341ee), shines evenly')
                        N['lamp'].append([t0,round(en,4),lampline('point',U(po) if j<0 else [0,0,0],[0,0,-1],col,lm,rg,None,None,0,0,1,0,{},x.n,nex),[],0]+([j,bone,*rd([po[0]*100,po[2]*100,po[1]*100],2)] if j>=0 else []))
                continue
            P=[o[0]*100,o[2]*100,o[1]*100] if j>=0 else U(o); s=e.get('scale') or [1,1,1]
            if len(set(s))>1: say('effect',n,t0,'size',s,'can only be even here, takes',s[0])
            grow=[]
            if 'wingflap_clouds' in n: continue
            if False: s=[1,1,1]
            if n not in KIT: miss.add((e.get('file') or '').replace('effects/particles/','').replace('effects/','').rsplit('.',1)[0] or n)
            N['fx'].append([t0,n,*rd(P,2),e['seconds'],s[0],None,j,bone if j>=0 else '',*quat(e.get('turn_deg') or [0,0,0],e.get('turn_m')),round(end,4) if e['seconds']>.05 else round(t0+e['seconds'],4) if n in ONEFRAME else 0]+([None]+grow if grow else []))
        for e in f['effects']:
            if 'legacy_effect' in e and not e['cut_off']: say('old PS3 effect number',e['legacy_effect'],'at',e['time'],'on',e['at'],'- no proof that the remake shows it')
        if k=='20000':
            import clip_links as CL; RM=CL.Rooms('m02_00_00_00/m02_00_sec01_start/_cmn/m02_00_sec01_start.cgpr'); TH=next(iter(RM.T.values())); SG={q['broadcast']:(q['time'],q['seconds']) for q in f['signals']}
            U1=lambda x:rd([v*100 for v in(lambda t:(t[9],t[11],t[10]))(RM.place(x)[0])],2); near=lambda x,q,r:sum((a-b)**2 for a,b in zip(U1(x),q))**.5<r
            who=lambda m:next(h.dst[1] for h in RM.on(m) if h.dst); H=U1(who('Disable_Render_Horse_scn020000')); HE=SG['Enable_Render_Horse_scn020000'][0]; ft,fs=SG['Disable_Render_Fog_scn020000']
            N['hide']=[[*q,15,0,HE] for q in [H]+[U1(x) for x in TH if x.n=='Unbroken' and near(x,H,420)]]
            N['hush']=[[*U1(next((y for y in RM.under(next(iter(RM.T)),who('Disable_Render_Fire_scn020000')) if RM.fx(y)),who('Disable_Render_Fire_scn020000'))),60,SG['Disable_Render_Fire_scn020000'][0],f['length']],[*U1(who('Disable_Render_Fog_scn020000')),50,ft,ft+fs]]+[[*U1(x),30,0,HE] for x in TH if 'gnat_cloud' in (RM.fx(x) or '') and near(x,H,200)]
        J[k]=N
    json.dump(dict(films=J,sounds=sorted(set(sounds)),gobos=sorted(GOBOS),left_out=note,missing_effects=sorted(miss)),open(V+'films_all.json','w',encoding='utf8'),indent=None)
    open(R+'out/film_fx_missing.txt','w',newline='\n').write('\n'.join(sorted(miss))+'\n')
    for k,N in J.items():
        print(k,N['len'],{a:(len(b) if isinstance(b,list) else b) for a,b in N.items()},'riding',sum(x[8]>=0 for x in N['fx']),sum(len(x)>5 for x in N['lamp']))
    import collections; print(*note,sep='\n'); print('missing',*sorted(miss),sep='\n  ')
ONEFRAME={'scn020000_dragon_wingflap_embers_01','scn020000_fire_med_flames_01'}
def join():
    A=json.load(open(V+'films_all.json',encoding='utf8')); J=json.load(open(DATA)); old=json.dumps(J.get('80000')); b=DATA+'.before_films'
    if not os.path.exists(b): shutil.copy2(DATA,b)
    J.update(A['films']); assert json.dumps(J.get('80000'))==old; json.dump(J,open(DATA+'.new','w'),separators=(',',':')); os.replace(DATA+'.new',DATA); n=0; T=R+'NexusUE/Content/Ds/film_snd/'
    for s in A['sounds']:
        t=T+os.path.basename(s)
        if not os.path.exists(t) or os.path.getsize(t)!=os.path.getsize(s): shutil.copy2(s,t); n+=1
    print('joined',list(J),os.path.getsize(DATA)>>10,'KB, sounds copied',n)
if __name__=='__main__': join() if '--join' in sys.argv else build()
