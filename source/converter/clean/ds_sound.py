import sys,os,re,json,copy,time,wave,hashlib,glob,shutil,collections
import numpy as np
import snd_build as SB
R='E:/DemonsSouls/source/nexus_ue/'; T=R+'tools/'; TMP=R+'out/snd_tmp/'; DS=R+'NexusUE/Content/Ds/'
class No:
    def __init__(s,r): s.r=r
    def search(s,n): return None if n in('bg_tut_3_dragongod_lava_far_a','bg_tut_3_dragongod_lava_far_b') else s.r.search(n)
SB.NO=No(SB.NO)
real_audio,real_entry=SB.audio,SB.entry; BK={}; CNT=[0]
class Take(SB.Out):
    def __init__(s,stub): super().__init__(); s.stub=stub; s.log=[]
    def save(s,group,name,take,a,sr):
        if s.stub: CNT[0]+=1; h='s%d_%d'%(os.getpid(),CNT[0])
        else:
            p=(np.clip(a,-1,1)*32767).round().astype(np.int16); h=hashlib.md5(p.tobytes()+b'%d %d'%(sr,p.shape[1])).hexdigest(); f=TMP+h
            if not os.path.exists(f):
                with wave.open(f+'.%d'%os.getpid(),'wb') as q: q.setnchannels(p.shape[1]); q.setsampwidth(2); q.setframerate(sr); q.writeframes(p.tobytes())
                try: os.replace(f+'.%d'%os.getpid(),f)
                except OSError: os.remove(f+'.%d'%os.getpid())
        s.log.append((h,group,name,take)); return '#'+h
def bank(b):
    if b not in BK: BK.clear(); SB._C.clear(); BK[b]=SB.Bank(SB.B+b+'.bnk')
    return BK[b]
def one(a):
    b,g,names,stub=a; bk=bank(b); out=[]; seen=set(); SB.judge=lambda a,sr:(0.,0.,0.)
    SB.audio=(lambda bk,w,rate:(np.zeros((480,1),np.float32),48000,None)) if stub else real_audio; todo=list(names)
    while todo:
        n=todo.pop(0)
        if n in seen or n not in bk.N: continue
        seen.add(n); SB.O=o=Take(stub); x=real_entry(bk,n,g); out.append((n,x,o.log,o.J,o.bad))
        if stub and x is not None: todo+=[q for q in x.get('children',[])+x.get('first',[])+x.get('then',[])+[c[2] for s in x.get('select',[]) for c in s['cases'] if c[2]] if q not in seen and not SB.NO.search(q)]
    return b,g,out
def names(b,ok): N=bank(b).N; return [n for n in N if ok(n) and not SB.NO.search(n) and not n.startswith(('_','$')) and not (n[0]=='r' and n[1:] in N)]
def tokens(v,m):
    if isinstance(v,str): return m.get(v,v) if v[:1]=='#' else v
    if isinstance(v,list): return [tokens(x,m) for x in v]
    if isinstance(v,dict): return {k:tokens(x,m) for k,x in v.items()}
    return v
def build(E,move):
    def entry(bk,n,g,var={}):
        k=(bk.path,g,n)
        if k not in E: return None
        x,log,J,bad=E[k]; o=SB.O; m={}
        for h,group,name,take in log:
            if h not in o.H:
                q=re.sub(r'[^a-z0-9_]+','_',name.lower()).strip('_') or 'x'; r='%s/%s_%d.wav'%(group,q,take)
                while r in use: take+=1; r='%s/%s_%d.wav'%(group,q,take)
                o.H[h]=r; use.add(r); o.n+=1
            m['#'+h]=o.H[h]
        o.bad+=bad; o.lv.append(('x',0.,0.,0.)); o.J.update(tokens(copy.deepcopy(J),m)); return tokens(copy.deepcopy(x),m)
    use=set(); SB.entry=entry; SB.report=lambda miss:None; SB.build(); return SB.O
def pack(write):
    if write: [os.remove(DS+'Data/'+n) for n in('snd.json','snd_moves.json','snd_places.json') if os.path.exists(DS+'Data/'+n)]
    s=open(T+'snd_pack.py',encoding='utf8').read(); a="M={}\nfor w,C in MV.items():"; assert a in s
    s=s.replace(a,"for w_,C_ in MV.items(): have[who.get(w_,w_)]|={k for k in C_ if CLIP.match(k)}\n"+a); 
    def sub(a,b):
        nonlocal s
        assert a in s,a; s=s.replace(a,b)
    sub("if 'intro' in e:","if 'bus' in e: o['x']=e['bus']\n        if 'intro' in e:")
    sub("want.discard(None); base=","want|={n for n in J if n.startswith(('cons_','mg_cons_','bg_tut_3_','amb_tut_02_','pl_warp','int_archstone','npc_death','vo_avt_brth_tense','_vo_avt_brth_tense','obj_banner_burning','sys_loading_fog')) or J[n]['group']=='magic'};want|=WALK;want.discard(None); base=")
    m=open(T+'snd_more.py',encoding='utf8').read(); m=m[m.index("P=L(D+'snd_places.json')"):m.index("W={'snd.json':live")].replace("P=L(D+'snd_places.json'); ","").replace("ue=lambda p:","ue2=lambda p:").replace("at=ue(","at=ue2(").replace("L(R0+'export_bol/snd/places.json')['levels']","PL")
    a=m.index("al=")if m.startswith("al=") else 0; sub("WRITE_=0","WRITE_=0\n"+m[a:]+"\nfor k,v in {'cons_archstone_shard':'mg_cons_archstone_shard','cons_nexial_binding':'mg_cons_nexial_binding','cons_black_eye_stone':'mg_cons_black_eye_stone','cons_red_eye_stone':'mg_cons_red_eye_stone','cons_blue_eye_stone':'mg_cons_blue_eye_stone','cons_white_eye_stone':'mg_cons_white_eye_stone'}.items():\n    if k not in alias and k not in C and v in C: alias[k]=v\nfor k in('cons_turpentine_buff_start','cons_black_turpentine_buff_start','cons_white_sticky_stuff_buff_start'):\n    if k not in C and k+'_local' in C: alias.setdefault(k,k+'_local')\n")
    b=R+'out/next/links/boxsnd.json'; W={r['snd'] for x in json.load(open(b,encoding='utf8')) for r in x['rows'] if r.get('snd')} if os.path.exists(b) else set()
    g={'__name__':'pack','__file__':T+'snd_pack.py','WALK':W}; exec(compile(s if write else s[:s.index('WRITE_=0')],'snd_pack','exec'),g); return g
def main():
    from multiprocessing import Pool
    NP=int(sys.argv[1]) if len(sys.argv)>1 else int(os.environ.get('DS_NP') or os.cpu_count()); t0=time.time(); say=lambda x: print('%6.1f s %s'%(time.time()-t0,x),flush=True); os.makedirs(TMP,exist_ok=True); os.makedirs(DS+'Data',exist_ok=True)
    jobs=[(b,g,names(b,ok)) for b,g,ok in SB.jobs() if os.path.exists(SB.B+b+'.bnk')]; say('%d banks'%len(jobs))
    with Pool(NP) as P:
        cut=lambda L,k:[L[i:i+k] for i in range(0,len(L),k)]
        A=P.map(one,[(b,g,n,True) for b,g,n in jobs],chunksize=1); E={(SB.B+b+'.bnk',g,n):(x,l,J,bad) for b,g,o in A for n,x,l,J,bad in o}; build(E,False); say('names %d'%len(E))
        SB.places(); SB.moves(); SRC=json.load(open(SB.OUT+'snd.json',encoding='utf-8')); g=pack(False); C=set(g['C']); say('needed %d of %d'%(len(C),len(SRC)))
        need={re.split('[@~]',n)[0] for n in C}
        if os.environ.get('DS_DEMO')!='1': need|={re.split('[@~]',n)[0] for n,x in SRC.items() if x.get('group')=='boletaria'}
        todo=list(need)
        raw=collections.defaultdict(list)
        for (b,g_,n),v in E.items(): raw[n].append(v[0])
        for n in list(C):
            if 'like' in SRC.get(n,{}): todo.append(re.split('[@~]',SRC[n]['like'])[0])
        need=set()
        while todo:
            n=todo.pop()
            if n in need: continue
            need.add(n)
            for x in raw.get(n,[]):
                if x: todo+=[q for q in x.get('children',[])+x.get('first',[])+x.get('then',[])+[c[2] for s in x.get('select',[]) for c in s['cases'] if c[2]]]
        big={'music':1,'ambience':1}; W=[(b,g_,q,False) for b,g_,o in A for q in cut([n for n,*_ in o if n in need],big.get(g_,12))]; W.sort(key=lambda a:a[1] not in big); say('to decode: %d names in %d lots'%(sum(len(w[2]) for w in W),len(W)))
        for b,g_,o in P.imap_unordered(one,W,chunksize=1):
            for n,x,l,J,bad in o: E[SB.B+b+'.bnk',g_,n]=(x,l,J,bad)
    say('decoded'); O=build(E,True); inv={v:k for k,v in O.H.items()}
    for h,r in O.H.items():
        if h[0]!='s' and os.path.exists(TMP+h): os.makedirs(os.path.dirname(SB.OUT+r),exist_ok=True); os.replace(TMP+h,SB.OUT+r)
    SB.places(); SB.moves(); say('tables'); s=shutil.copyfile; shutil.copyfile=lambda a,b:os.replace(a,b); pack(True); shutil.copyfile=s; say('ready'); print('not decoded',O.bad[:9])
if __name__=='__main__': main()
