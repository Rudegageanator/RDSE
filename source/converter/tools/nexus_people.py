import sys,os,re,json,glob,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); os.chdir(T)
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; V=R+'export_void/'; O=V+'nexus/'; LIVE=R+'NexusUE/Content/Ds/Data/'; DO=set(sys.argv[1:]) or {'face','moves','creatures','data'}
J=lambda f:json.load(open(f,encoding='utf8')); PP=J(R+'export_bol/talk/people.json')['Nexus']; OUTSIDE={'821':'the last boss, far below the Nexus'}; WHO=[e for e in PP if e not in OUTSIDE]
CRE={'613':'c7080','694':'c7130','615':'c7150'}; HEADS={}
os.makedirs(O,exist_ok=True)
HS='other/scripts/cp11/parts/_cmn/'
def head_facts(e):
    import head_shapes as H, cgpr, struct
    f=PP[e]['face']; b=open(D+f['script'],'rb').read(); s=f['script'].split('/')[-1]; x='f' if s.startswith('fc_f') else 'm'; c,_,_=cgpr.entities(b); sh=None; own=None; ms=[]
    for t,o,z in c:
        if t=='504f197d':
            k=b.find(bytes.fromhex('4dcfbbaf'),o,o+z); sh=b[k+6:k+6+b[k+5]].decode() if k>0 else None
    cm=[q.decode() for q in re.findall(rb'\$/parts/heads/npcs/[ -~]*?\.cmat',b)]; own=cm[0] if cm else None
    for q in re.findall(rb'\$/[ -~]*?\.cmdl',b):
        q=q.decode()[2:].replace('/****/','/_cmn/')[:-5]+'.cmsh'
        if q not in ms: ms.append(q)
    return dict(x=x,shape=sh,cmat=own,meshes=ms,script=s)
WANT={'611':'frekesApprentice','681':'crestFallenWarrior','687':'stockpileThomas','684':'worshiperOfGod','683':'discipleOfGod','682':'acolyteOfGod','689':'yuria','680':'mephistopheles','617':'sageFreke','695':'biorr','693':'patches','690':'saintUrbain'}
WORN=('hd_m_7000_chainmail','hd_f_5000_rogue','hd_f_5000_hood')
def faces():
    import struct, cmsh, char_mesh as C, char_export as X, enemy_export as E, head_shapes as H
    from multiprocessing.dummy import Pool
    X.mname=lambda c:(X.MATS.__setitem__(c.split('/')[-1].split('.')[0].lower(),c),c.split('/')[-1].split('.')[0].lower())[1]
    os.makedirs(O+'face/tex',exist_ok=True); _sl=C.slots; rep=[]
    def slots(c):
        d=_sl(c); f=c[:-5]+'.cmsh'; f=f if os.path.exists(f) else c[:-5]+'_instalod0.cmsh'
        for n,*_ in cmsh.read(f)['subs']:
            if n not in d:
                k=[x for x in d if x.endswith(n)]
                if len(k)==1: d[n]=d[k[0]]
                else: rep.append((os.path.basename(c),'slot not found',n,list(d)))
        return d
    C.slots=slots; fr=cmsh.frame; GEO={}
    def frame(q):
        g=GEO.get(id(q)); return fr(q) if g is None else (g[1],g[2][:,:3],-g[2][:,3])
    b=open(X.OUT+'char_knight.glb','rb').read(); n=struct.unpack_from('<I',b,12)[0]; G=json.loads(b[20:20+n]); base=[G['nodes'][i]['name'] for i in G['skins'][0]['joints']]; S={}; SN=H.shape_names(); X.MATS.clear()
    for e in WHO:
        if e in CRE or not PP[e]['face'].get('own_face'): continue
        h=head_facts(e); hp='parts/heads/_cmn/fc_%s_0000_head.cmsh'%h['x']; L=[m for m in h['meshes'] if m!=hp and not os.path.basename(m).startswith(WORN) and os.path.exists(C.M+m)]; miss=[m for m in h['meshes'] if m!=hp and m not in L]
        assert h['shape']==WANT[e],(e,h); p0=C.M+hp
        if h['x'] not in S: S[h['x']]=H.shapes(p0)
        m,sh=S[h['x']]; P=X.parts([hp]+L); q=H.follicles(p0,m); g0=H.bake(m,sh,{n:i for i,n in enumerate(SN)},{h['shape']:1.0}); d,_=H.ride(q,g0)
        J0={j:k for k,j in enumerate(q['joint'])}; jj=list(q['joint']); dd=list(d)
        for i in range(len(X.N)):
            k=X.PAR[i]
            while i not in J0 and k>=0 and k not in J0: k=X.PAR[k]
            if i not in J0 and k>=0: jj.append(i); dd.append(d[J0[k]])
        q2=dict(q,joint=np.array(jj)); dd=np.array(dd); GEO.clear(); mv=[]
        for k,(p,pm,sl,bad) in enumerate(P):
            t=fr(pm['qut']); rest=(pm['pos'],t[0],np.c_[t[1],-t[2]]); geo=H.carry(q2,pm,g0 if k==0 else rest,dd); mv.append(round(float(np.abs(geo[0]-pm['pos'])[~bad].max())*1000,1)); pm['pos']=geo[0]; GEO[id(pm['qut'])]=geo
            if k==0:
                hit=[a for a,c in sl.items() if 'head' in c.split('/')[-1] and 'cc_%s'%h['x'] in c.split('/')[-1]] or [a for a in sl if re.search(r'cc_%s_head_mat'%h['x'],a)]
                assert hit,(e,sl)
                for a in hit: sl[a]=h['cmat']
        cmsh.frame=frame; nm='npc_'+e
        X.build(O+'face/%s.glb'%nm,P,sorted(set(X.keepset([P]))|{X.N.index(x) for x in base})); cmsh.frame=fr
        HEADS[e]=dict(file='nexus/face/%s.glb'%nm,name=nm,shape=h['shape'],skin=h['cmat'],meshes=[hp]+L,left_out=miss,moved_mm=mv,script=h['script'],slots=sorted({X.mname(c) for _,pm,sl,_ in P for a,c in sl.items() if a in [s[0] for s in pm['subs']]})); print(e,PP[e]['name'],HEADS[e]['shape'],'moved mm',mv,'slots',HEADS[e]['slots'],'left out',miss,flush=True)
    use={s for h in HEADS.values() for s in h['slots']}
    for k in list(X.MATS):
        if k not in use: del X.MATS[k]
    mt,L=E.mat_files(X.MATS,O+'face/')
    with Pool(4) as p: Q={x[0]:x for x in p.map(E.tex,[(t,O+'face/') for t in sorted(L)])}
    for v in mt.values(): v['tex']=[{'ctxr':t,'png':'tex/'+Q[t][1]+'.png' if Q[t][2] else None,'role':E.TX.role(Q[t][1]),'size':Q[t][2]} for t in v['tex']]
    json.dump(mt,open(O+'face/materials.json','w'),indent=1); json.dump(HEADS,open(O+'face/heads.json','w'),indent=1)
    for k,v in mt.items(): print(' material',k,v['found'],[(t['png'],t['role']) for t in v['tex']][:6])
    print('reports',rep,'bad textures',[x for x in Q.values() if x[3]])
NP={7600:'bp00_npcidlecrouching',7605:'bp200_yuria',7610:'bp00_npcidlesquatting',7615:'bp00_npcidlelegsdangling_a',7620:'bp200_worshipperofgod',7635:'bp00_idlelegscrossed',7640:'bp00_npcidleleaning',7645:'bp200_mephistopheles'}
def moves():
    import char_export as X, char_anim as A
    from char_export import KNIGHT,BODY
    L=[]; done=[]; have=os.listdir(A.A+'npc/_cmn')
    for i,n in NP.items(): L+=[('a77_%d'%i,'npc/_cmn/%s_idle.cani'%n),('a78_%d'%i,'npc/_cmn/%s_talk.cani'%n)]
    for i,n in {7700:'stockpile_thomas',7701:'crecentfallen_warrior',7703:'discipleofgod',7705:'ostravaidlelegsdangling',7706:'sagefreke',7708:'patchesidlesquatting',7710:'urbaindlecrouching|urbainidlecrouching',7715:'acolyte_idleleaning|acolyteidleleaning'}.items():
        for k,c in(('idle','a00_%d'),('talk','a78_%d')):
            f=[x for x in have if re.fullmatch(r'bp\d+_(%s).*_%s\.cani'%(n,k),x)]
            if len(f)==1: L.append((c%i,'npc/_cmn/'+f[0]))
            else: print('  clip',i,k,'found',f)
    C=[]
    for n,f in L:
        try: a=A.load(f); C.append((n,a)); done.append((n,f,round((a['n']-1)/a['fps'],2)))
        except Exception as x: print('  bad',f,repr(x)[:90])
    X.build(O+'nexus_moves.glb',X.parts(KNIGHT),X.keepset([X.parts(KNIGHT),X.parts(BODY)]),C); json.dump(done,open(O+'nexus_moves.json','w'),indent=0); print(len(C),'clips',os.path.getsize(O+'nexus_moves.glb')>>20,'MB'); [print('  ',*d) for d in done]
def creatures():
    import enemy_export as E, char_export as X, char_anim as A, char_skel as K
    want={'c7150':r'bp00_(7\d{3})|a00_(9012)','c7130':r'a00_(0020)_talk','c7080':r'a00_(7030)'}; out=[]
    for c,w in want.items():
        fo=os.path.basename(glob.glob(D+'animations/characters/'+c+'_*')[0]); SK=K.load(glob.glob(D+'animations/characters/'+fo+'/_cmn/*.cskl')[0]); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1; X.IB=IB; os.makedirs(O+c,exist_ok=True)
        keep=[X.N.index(x) for x in J(R+'export_bol/enemy/%s/parts.json'%c)['bones']]
        for f in sorted(glob.glob(D+'animations/characters/%s/animation/_cmn/*.cani'%fo)):
            m=re.fullmatch('(?:%s)'%w,os.path.basename(f)[:-5])
            if not m: continue
            i=next(x for x in m.groups() if x); k='a%s_%s'%('78' if f.endswith('_talk.cani') else '00',i); a=A.load(f)
            if a['quat'].shape[1]!=SK['n']: print('  bad tracks',f); continue
            E.build_anim(O+'%s/%s.glb'%(c,k),keep,k,a); out.append(dict(c=c,key=k,file='nexus/%s/%s.glb'%(c,k),source=f[len(D):],seconds=round((a['n']-1)/a['fps'],4)))
    json.dump(out,open(O+'creature_clips.json','w'),indent=1); print(len(out),'creature clips',[(x['c'],x['key'],x['seconds']) for x in out])
def lua():
    import events_build as B, map_data as M
    import inspect
    def blocks(t):
        o=[]; i=0
        while 1:
            k=t.find('--[[',i)
            if k<0: return ''.join(o)+t[i:]
            o.append(t[i:k]); d=1; j=k+4
            while d:
                a,b=t.find('[[',j),t.find(']]',j)
                if b<0: raise ValueError('open comment at %d'%k)
                if 0<=a<b: d+=1; j=a+2
                else: d-=1; j=b+2
            i=j
    q=inspect.getsource(B.read); z=r"s=re.sub(r'--\[\[.*?\]\]','',s,flags=re.S)"; assert z in q; B.blocks=blocks; exec(q.replace(z,'s=blocks(s)'),B.__dict__)
    s,need=B.script('m01_00_00_00'); g=B.read('global_event.lua'); cut=0
    for x in re.finditer(r'(?m)^ *(\w+) *= *\{[^{}]*\n[^{}]*\}',g):
        h=x.group(0).split('\n')[0].rstrip(); assert s.count('\n'+h+'\n')==1,h; s=s.replace('\n'+h+'\n','\n'+re.sub(r'\s+','',x.group(0)).replace(',}','}')+';\n'); cut+=1
    print('tables put together',cut); F,_=B.funcs(s); n='Initialize_m01_00_00_00'; I=F[n]; L=I.split('\n'); at=lambda t,a=0:next(i for i in range(a,len(L)) if t in L[i])
    top=L[:at('OnEvent_0"')]; a=next(i for i in range(len(top)-1,0,-1) if 'boss_flagCount >= 1' in top[i])
    end=next(i for i in range(a,len(top)) if top[i].strip()=='end'); film=at('IsCompleteEvent( 30 ) == false'); ppl=at('IsCompleteEvent( 512 ) == false'); qwc=at('TYO_STATE_ESCAPE'); dropped=[l.strip() for l in L[end+1:film]]
    new='\n'.join(L[:end+1]+L[film:qwc]+['end']); d=lambda x:len(re.findall(r'\b(?:function|if|do|repeat)\b',re.sub(r'"[^"]*"','',x)))-len(re.findall(r'\b(?:end|until)\b',re.sub(r'"[^"]*"','',x))); assert d(new)==0,d(new)
    assert I in s; s=s.replace(I,new); open(O+'ev_Nexus.lua','w',encoding='utf8',newline='\n').write(s); lv=B.level('m01_00_00_00'); cp=open(R+'NexusUE/Source/NexusUE/DsEventVerbs.cpp',encoding='utf8').read()+open(R+'NexusUE/Source/NexusUE/DsEvents.cpp',encoding='utf8').read()
    FF,_=B.funcs(s); todo=[n]; seen=set()
    while todo:
        x=todo.pop()
        if x in seen or x not in FF: continue
        seen.add(x); todo+=re.findall(r'\w+',FF[x])
    verbs=sorted(set(re.findall(r'proxy *: *(\w+)','\n'.join(FF[x] for x in seen)))); miss=[v for v in verbs if not re.search(r'\b%s\b'%v,cp)]
    print('script lines',len(s.split('\n')),'functions reached',len(seen),'arch stone / end boss lines of Initialize left out',len(dropped),'verbs',len(verbs),'not in the port',miss); return lv,miss,seen,FF
def data():
    s=open(T+'people_port.py',encoding='utf8').read()
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    os.makedirs(O+'voice',exist_ok=True); G=J(LIVE+'game.json')
    json.dump({'Nexus':PP},open(O+'facts.json','w',encoding='utf8'),ensure_ascii=False)
    sub("P=J(X+'talk/people.json')","P={'Boletaria':J(%r)['Nexus']}"%(O+'facts.json')); sub("V=D+'../voice/'","V=%r"%(O+'voice/')); sub("WHO=['624','628','231','691','697']","WHO=%r"%WHO); sub("if not os.path.exists(V+b): shutil.copy(s,V+b)","if not os.path.exists(D+'../voice/'+b) and not os.path.exists(V+b): shutil.copy(s,V+b)")
    sub("{'624':0,'697':20000,'628':990000,'231':990000}.get(e,20)","(990000 if p.get('female') else 20000 if e=='695' else 0)"); sub("open(D+'talk.json','w',encoding='utf8')","open(%r,'w',encoding='utf8')"%(O+'talk.json')); sub("json.dump({'people':out,'judge':Q,'kill':A,'die':-60,'fixed':L},open(D+'ppl.json','w',encoding='utf8')","json.dump({'people':out},open(%r,'w',encoding='utf8')"%(O+'ppl.json'))
    exec(compile(s,'people_port','exec'),{'__name__':'p','__builtins__':__builtins__}); P=J(O+'ppl.json')['people']; K=J(O+'talk.json'); H=J(O+'face/heads.json'); cl=J(O+'creature_clips.json'); old=J(LIVE+'talk.json'); lv,miss,seen,FF=lua(); EN={x['id']:x for x in G['maps']['Nexus'].get('enemies',G['maps']['Nexus'].get('en',[])) if isinstance(x,dict) and 'id' in x} if isinstance(G['maps']['Nexus'],dict) else {}
    tid=lambda e:str(P[e]['talk']); W={b for l in K['lines'].values() for b,_ in l['w']}; have=set(os.listdir(LIVE+'../voice'))|set(os.listdir(O+'voice')); R_={}; CMD=set(); CND=set()
    for e in WHO:
        p=PP[e]; t=K['talks'].get(tid(e)) or K['talks'].get(e); P[e]['head']='npc_'+e if e in H else ''; P[e]['body']=CRE.get(e,'knight')
        for st in (t or {}).get('states',{}).values():
            CMD|={d['do'] for d in st['do']+st['leave']+[y for n in st['next'] for y in n['do']]}
            def c(x):
                if isinstance(x,list) and x:
                    if isinstance(x[0],str): CND.add(x[0])
                    for y in x: c(y)
            for n in st['next']: c(n['c'])
        gaps=[]
        if not t: gaps.append('no conversation')
        for k,w in (p.get('wears') or {}).items():
            if k!='ring' and str(w['id']) not in G['wep'] and str(w['id']) not in G['arm']: gaps.append('%s %s not in game.json'%(k,w['id']))
        R_[e]=dict(name=p['name'],body=CRE.get(e,'human'),face=H.get(e),states=len((t or {}).get('states',{})),gaps=gaps)
    N=J(LIVE+'ev.json'); L=set(re.findall(r'(?<![\w.])(\d{3,8})(?![\w.])','\n'.join(FF[x] for x in seen)))
    out=dict(note='people, talk, level: same layout as ppl.json people / talk.json / ev.json levels[map]',people=P,bodies={},talk=K,level=dict(obj=[],reg=lv['reg']),level_objects_without_mesh=lv['obj'],event_text={k:v for k,v in N['text'].items() if k in L},facts=R_,left_out=OUTSIDE,heads=H,clips=cl,knight_clips=J(O+'nexus_moves.json'),talk_commands=sorted(CMD),talk_conditions=sorted(CND),script_verbs_missing=miss)
    json.dump(out,open(V+'nexus_people.json','w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
    print(len(P),'people;',len(K['talks']),'conversations,',len(K['lines']),'lines,',len(W),'voice files, missing',sorted(W-have)[:9],'| same line other text in live file',[k for k in K['lines'] if k in old['lines'] and old['lines'][k]!=K['lines'][k]],'| new voices',len(os.listdir(O+'voice')),sum(os.path.getsize(O+'voice/'+f) for f in os.listdir(O+'voice'))>>20,'MB')
    print('commands',sorted(CMD)); print('conditions',sorted(CND)); print('regions',len(lv['reg']),'objects',len(lv['obj'])); [print(e,r['name'],'|',r['body'],'| head',bool(r['face']),'| talk states',r['states'],'| gaps',r['gaps']) for e,r in R_.items()]
if __name__=='__main__':
    for n,f in(('face',faces),('moves',moves),('creatures',creatures),('data',data)):
        if n in DO: print('====',n,flush=True); f()
    print('FINISHED')
