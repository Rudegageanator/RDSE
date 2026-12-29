import sys,os,re,json,glob,struct,collections,shutil
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; SND=R+'NexusUE/Content/Ds/snd2/'; T=R+'tools/'; TMP=R+'out/snd_gap/'
sys.path[:0]=[p for p in(T,) if p not in sys.path]
import snd_build as S
L=lambda f:json.load(open(f,encoding='utf-8')); CLIP=re.compile(r'a(\d\d)_(\d{4})$')
def ix(l,x):
    if x not in l: l.append(x)
    return l.index(x)
def pack(e):
    c=dict(f=[x[:-4] for x in e['files']],v=e.get('vols') or e['vol'],**({'x':e['bus']} if 'bus' in e else {}))
    for a,b in(('near','n'),('far','r'),('every','e'),('vol_db','d'),('max','m'),('chance','c'),('start','t')):
        if e.get(a): c[b]=e[a]
    if e.get('pitch',[1,1])!=[1.,1.]: c['p']=e['pitch']
    if e.get('loop'): c['l']=1
    if e.get('intro'): c['i']=e['intro'][:-4]
    if isinstance(e.get('delay'),list): c['q']=e['delay']
    return c
def make(bk,q,n,group,C):
    S.O.J={}; e=S.entry(bk,q,group)
    if not e or not e.get('files'): return False
    for nm,g in {n:e,**S.O.J}.items():
        if not g.get('files'): continue
        c=pack(g); w=list(S.O.J) if nm==n else []
        if w: c['w']=w
        C.setdefault(nm,c)
        for f in g['files']+([g['intro']] if g.get('intro') else []): d=SND+f; os.makedirs(os.path.dirname(d),exist_ok=True); shutil.copyfile(S.OUT+f,d)
    return True
def creator(C):
    bk=S.Bank(S.B+'common/common_sys.bnk'); q=sorted(n for n in bk.N if n.startswith('vo_preview_avt')); k=0
    for n in q:
        if n in C: continue
        try: ok=make(bk,n,n,'menu',C)
        except Exception as x: ok=False; print(repr(x)[:80])
        k+=bool(ok)
        if not ok: print('LEFT OUT the voice',n)
    if len(q)!=6: print('LEFT OUT voices of the creator:',6-len(q))
    print('voices of the creator',k)
def heel(C):
    bk=S.Bank(S.B+'enemies/c5010_towerknight/c5010_towerknight.bnk'); k=0
    for n in('_c5010_soul_foot_dmg_','c5010_foot_damage_metal','c5010_soul_foot_dmg_lp','char_c5010_foot_armor_break'):
        C.pop(n,None)
        try: ok=make(bk,n,n,'more',C)
        except Exception as x: ok=False; print(repr(x)[:80])
        k+=bool(ok)
        if not ok: print('LEFT OUT the sound',n)
        elif n.endswith('_lp'): C[n]['l']=1
    print('sounds of the ankles',k); return k
def alone(what=creator):
    live=L(D+'snd.json'); os.makedirs(TMP,exist_ok=True); os.makedirs(D,exist_ok=True); S.OUT=TMP; S.O=S.Out(); what(live['c'])
    open(D+'snd.json.part','w',encoding='utf-8',newline='').write(json.dumps(live,separators=(',',':'),ensure_ascii=False)); os.replace(D+'snd.json.part',D+'snd.json')
def main():
    live=L(D+'snd.json'); C=live['c']; mv=L(D+'snd_moves.json'); P=L(D+'snd_places.json'); n0=len(C); os.makedirs(TMP,exist_ok=True); S.OUT=TMP; S.O=S.Out(); known=lambda n:n in C or n in live['alias']
    DIRS=[R+'export_bol/snd/',R+'export_b12/game/snd/']+sorted(x.replace('\\','/')+'/' for x in glob.glob(R+'export_m0*/game/snd')); CAT={}; use=collections.defaultdict(list)
    for d in DIRS:
        if not os.path.exists(d+'snd.json'): print('LEFT OUT the catalogue',d); continue
        for k,v in L(d+'snd.json').items(): CAT.setdefault(k,v)
    for d in reversed(DIRS):
        if not os.path.exists(d+'moves.json'): continue
        for w,Cl in L(d+'moves.json').get('clips',{}).items():
            for k,evs in Cl.items():
                m=CLIP.match(k)
                if m:
                    for q in evs: use[q[1]].append(({'player':'knight'}.get(w,w),str(int(m[1])*10000+int(m[2])),q[0],q[2] or ''))
    gap={n.lower():n for n in use if n[0]!='@' and n not in CAT and not known(n)}; got=[]; none=[]; fs=[f.replace('\\','/') for f in sorted(glob.glob(S.B+'**/*.bnk',recursive=True))]
    for f in fs:
        if '/avatar' in f or('/dialogue/' in f and '/dialogue/en/' not in f): continue
        try: b=open(f,'rb').read().lower()
        except OSError as x: print('LEFT OUT the bank',f,repr(x)); continue
        if not any(q.encode() in b for q in gap if q not in got): continue
        del b
        try: bk=S.Bank(f)
        except Exception as x: print('LEFT OUT the bank',f,repr(x)); continue
        for q in bk.N:
            if q.lower() not in gap or q.lower() in got: continue
            try: ok=make(bk,q,gap[q.lower()],'people' if '/dialogue/' in f else 'more',C)
            except Exception as x: none.append((q,repr(x)[:60])); continue
            if ok: got.append(q.lower())
            else: none.append((q,'only a switch'))
    print('names of the clips that no catalogue has',len(gap),'found in the banks',len(got),'; in no bank (silent in the original too)',len(gap)-len(got),'; LEFT OUT' if any(x!='only a switch' for _,x in none) else '; only switches',none[:9])
    rows=collections.Counter(); al=live['alias']
    for n,L_ in use.items():
        if n[0]=='@' or not known(n): continue
        i=None
        for w,k,t,b in L_:
            K=mv['m'].get(w)
            if K is None: continue
            e=K.setdefault(k,[]); nm=al.get(n,n); i=ix(mv['names'],nm) if i is None else i; bn=mv['bones']
            if not any(mv['names'][e[j+1]] in(n,nm) and abs(e[j]-t)<.002 and(bn[e[j+2]] if e[j+2]>=0 else '')==b for j in range(0,len(e),3)): e+=[t,i,ix(bn,b)]; rows[w]+=1
    print('sounds put into the clips',sum(rows.values()),dict(rows))
    f=R+'out/merged_worlds_snd/pack/snd_moves.json'
    if os.path.exists(f):
        b=L(f); a=0
        for w,Cl in b['m'].items():
            if not re.match(r'o\d{4}$',w): continue
            for k,ev in Cl.items():
                e=mv['m'].setdefault(w,{}).setdefault(k,[]); have={(round(e[j],3),mv['names'][e[j+1]],mv['bones'][e[j+2]]) for j in range(0,len(e),3)}
                for j in range(0,len(ev),3):
                    q=(ev[j],b['names'][ev[j+1]],b['bones'][ev[j+2]])
                    if (round(q[0],3),q[1],q[2]) not in have: e+=[q[0],ix(mv['names'],q[1]),ix(mv['bones'],q[2])]; a+=1
        print('sounds put into the moves of doors and machines',a)
    else: print('LEFT OUT the moves of the doors and machines of the later worlds: no',f)
    import hashlib; sha=lambda t:hashlib.sha1(('ds:'+t.lower()).encode()).hexdigest()[:12]; X=json.load(open(R+'clean/body_recipe.json'))['moves']['knight']; M=L(R+'export_bol/snd/moves.json')['clips']['player']; by={}
    for k in M:
        s=k.split('|')[0]; m=re.match(r'(?:bp|a)(\d\d\d?)_',s)
        if m: by.setdefault(sha('characters/c0000_main/animation/a%s/_cmn/%s.cani'%(m[1],s)),k)
    K=mv['m']['knight']; new=0; lost=collections.Counter(); dumb=0
    for n,h in X.items():
        m=re.match(r'(?:fem|heavy)_movesa(\d{2,3})_(\d{4})$',n)
        if not m: continue
        key=str(int(m[1])*10000+int(m[2])); ev=M.get(by.get(h,''))
        if K.get(key): continue
        if not ev: dumb+=1; continue
        r=[]
        for t,a,b in ev:
            if a[0]!='@' and not known(a): lost[a]+=1; continue
            r+=[t,ix(mv['names'],al.get(a,a)),ix(mv['bones'],b or '')]
        if r: K[key]=r; new+=1
    print('clips of the second way of walking with sounds',new,'; without any in the original',dumb,'; names no bank has',dict(lost))
    w=S.Caws('c0000_main'); SIG={b'hap_fog_through':'pl_fog_through',b'audio_glb_archstone_warp':'pl_warp_leave'}; hit=collections.Counter()
    def says(x,k,d=0): h,a,p,z=w.o[x]; return k in w.b[a:z] or(d<3 and any(w.G.get(g) is not None and says(w.G[g],k,d+1) for _,g in w.ref[x]))
    for i in range(len(w.o)):
        r=collections.defaultdict(list); [r[h].append(w.G.get(g)) for h,g in w.ref[i]]; cl=[x for x in r['bd96a5a8'] if x is not None]
        if not cl or not r['bdb6a3ab']: continue
        c=re.search(rb'(a\d\d_\d{4})(_long)?\.cani',w.ob(cl[0])[1].get('726eaa19',b''))
        if not c: continue
        for x in r['bdb6a3ab']:
            for sig,n in SIG.items():
                if x is None or not known(n) or not says(x,sig): continue
                q=w.ob(x)[1].get('04e4e4df',b''); t=round(struct.unpack('<f',q)[0],4) if len(q)==4 else 0.; k=c[1].decode(); k=str(int(k[1:3])*10000+int(k[4:])+(6 if c[2] else 0))
                e=K.setdefault(k,[]); y=ix(mv['names'],n)
                if y not in e[1::3]: e+=[t,y,ix(mv['bones'],'spine')]; print(n,'in clip',k,'at',t,'s')
                hit[n]+=1
    for n in SIG.values(): hit[n] or print('LEFT OUT',n,': no clip of the player gives its signal')
    bk=S.Bank(S.B+'cutscene_music/cutscene_music.bnk')
    for n in('pr_bad_ending_credit_music','pr_good_ending_credit_music'):
        if n in C: continue
        if n not in bk.N or not make(bk,n,n,'film',C): print('LEFT OUT',n); continue
        t=min(v[0] for p in S.run(bk,bk.N[n])[0] for v in p['v'])
        if t>.01: C[n]['t']=round(t,3)
        for q in('n','r'): C[n].pop(q,None)
        print('staff roll',n,C[n])
    bk=S.Bank(S.B+'music/music.bnk')
    for m in sorted({x.lower() for f in glob.glob(D+'ev_*.lua') for x in re.findall(r'BP_StartMusic\s*\(\s*"([Mm]\d+)"',open(f,encoding='utf8',errors='replace').read())}):
        if m in('m09','m10') or known(m+'_theme'): continue
        for n in(m+'_theme',m+'_outro'):
            try: ok=n in bk.N and make(bk,n,n,'music',C)
            except Exception as x: ok=False; print(n,repr(x)[:80])
            print('music of a script',n,C[n]) if ok else print('LEFT OUT the music' if n.endswith('_theme') else 'no ending of its own:',n)
    import clip_links as CL
    for W in sorted(P):
        f=D+'scene_%s.txt'%W
        if not os.path.exists(f): continue
        N=sorted({l.split()[-1] for l in open(f,encoding='utf8') if l.startswith('H ')}); w0={'Boletaria':'m02','Storms':'m03','Latria':'m04','Valley':'m05','Stonefang':'m06','Tutorial':'m08','Nexus':'m01'}.get(W)
        if not N or not w0: continue
        F=[p.replace('\\','/') for p in sorted(glob.glob(CL.W+w0+'_0?_00_00/**/*.cgpr',recursive=True))]; key=[struct.pack('<I',CL.fnv(n+s)) for n in N for s in('_start','_end')]; F=[p for p in F if any(k in b for b in[open(p,'rb').read()] for k in key)]
        if not F: print('LEFT OUT',W,'nothing in the rooms listens to',N); continue
        RM=CL.Rooms(*[p[len(CL.W):] for p in F]); amb=P[W]['amb']; on=P[W].setdefault('on',[]); told=[]
        for n in N:
            go={(h.dst[0],h.dst[1].i):h for h in RM.on(n+'_start') if h.dst}; stop={(h.dst[0],h.dst[1].i) for h in RM.on(n+'_end') if h.dst}
            for q,h in go.items():
                s=next(iter(re.findall(r"'#2fc7b71c': '([^']+)'",str(RM.comp(h.dst[1])))),None)
                if not s or not known(s): continue
                t=RM.place(h.dst[1])[0]; at=[t[9]*100,t[11]*100,t[10]*100]
                for a in[a for a in amb if a[0]==s and all(abs(a[1+i]-at[i])<15 for i in range(3))]: amb.remove(a); on.append([*a[:4],'while:'+n,a[4]] if q in stop else [*a[:4],n+'_start']); told.append((s,on[-1][4]))
        print(W,'sounds that wait',told if told else 'none','; asked for',N)
    f=D+'snd_walk.json'
    if os.path.exists(f):
        for n in sorted({r[0] for m,V in L(f).items() if m!='c' for v in V for q in(v[17],v[18]) for r in q}):
            e=CAT.get(n) or {}; c=C.get(n)
            if c is None or 'a' not in c: continue
            for q in e.get('layers',[])[1:]:
                x=CAT.get(q) or {}
                if q not in C and x.get('files'):
                    C[q]=pack(x)
                    for g in x['files']:
                        s=next((d+g for d in DIRS if os.path.exists(d+g)),None)
                        if s: os.makedirs(os.path.dirname(SND+g),exist_ok=True); shutil.copyfile(s,SND+g)
                        elif not os.path.exists(SND+g): print('LEFT OUT the wave',g)
                if q in C and q!=c['a'] and q not in c.get('w',[]): c.setdefault('w',[]).append(q); print('second layer',n,'+',q)
    bk=S.Bank(S.B+'common/common_consumables.bnk')
    for n,c in C.items():
        if c.get('b',[0])[0]!='player_use_item' or n not in bk.N: continue
        k=round(bk.f(bk.p(bk.N[n])+8),4)
        if abs(c.get('k',1)-k)>.001: print('factor of',n,c.get('k',1),'->',k); c['k']=k
        if c.get('k')==1: del c['k']
    V=[]
    for b in('cutscene_sfx/cutscene_sfx','cutscene_music/cutscene_music'):
        bk=S.Bank(S.B+b+'.bnk')
        for n in bk.N:
            m=re.match(r'scn(\d{6})_(?:sfx|music)$',n)
            if not m: continue
            try: Q=S.run(bk,bk.N[n])[0]
            except Exception as x: print('LEFT OUT the volume of',n,repr(x)[:60]); continue
            for p in Q:
                for v in p['v']: w=str(v[2][2]).lower(); k='music' if n.endswith('music') else '3oa' if '_3oa_' in w else 'lfe' if '_lfe_' in w else None; k and abs(v[3]-1)>.01 and V.append('scn%s_%s.wav %g'%(m[1],k,round(v[3],3)))
    open(D+'film_vol.txt','w',newline='\n').write(''.join(x+'\n' for x in sorted(set(V)))); print('tracks of films with a volume of their own',len(set(V)))
    creator(C); heel(C)
    miss=sorted({f for c in C.values() for f in c.get('f',[])+([c['i']] if 'i' in c else []) if not os.path.exists(SND+f+'.wav')}); print('sounds before',n0,'now',len(C),'; waves missing',len(miss),miss[:9]); [print('LEFT OUT the wave',f) for f in miss]
    for n,x in(('snd.json',live),('snd_moves.json',mv),('snd_places.json',P)): open(D+n+'.part','w',encoding='utf-8',newline='').write(json.dumps(x,separators=(',',':'),ensure_ascii=False)); os.replace(D+n+'.part',D+n)
if __name__=='__main__': alone() if sys.argv[1:2]==['creator'] else alone(heel) if sys.argv[1:2]==['heel'] else main()
