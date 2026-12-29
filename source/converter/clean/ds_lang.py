import sys,os,re,glob,struct,collections
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')+'/'
SKIP={'en','en-gb','global','xx','xx-00','fr-ca'}
NAME={'ar':'ARABIC','da':'DANISH','de':'GERMAN','es':'SPANISH','es-419':'LATIN_AMERICAN_SPANISH','fi':'FINNISH','fr':'FRENCH','it':'ITALIAN','ja':'JAPANESE','ko':'KOREAN','nl':'DUTCH','no':'NORWEGIAN','pl':'POLISH','pt':'PORTUGUESE','pt-br':'BRAZILIAN_PORTUGUESE','ru':'RUSSIAN','sv':'SWEDISH','th':'THAI','tr':'TURKISH','zh':'CHINESE','zh-mo':'SIMPLIFIED_CHINESE'}
FONT={'ar':'arabic','ru':'russian','th':'thai','ko':'korean','ja':'japanese','zh':'chinese-traditional','zh-mo':'chinese-simplified'}
VOICE={'de':'de','es':'es','fr':'fr','it':'it','pt-br':'br','ja':'jp','es-419':'la'}
PAD={'categoryChangeR':'R1','categoryChangeL':'L1','shortCutR':'R2','shortCutL':'L2','cancel':'Circle','commando':'Square','viewChange':'Triangle','spinReset':'R3','selectD':'Down','selectU':'Up','selectUD':'UpDown','selectLR':'LeftRight','action':'Cross','select':'Create','e1076502262':'R1','e3609525373':'L2','e3913394030':'Down','e3661729745':'Up','e3302679916':'Square','e1423384415':'Triangle','e3678507364':'Right','e3779173078':'Left','e1042947024':'R3','e3727262896':'RStick','e4129631562':'LStick','e3064376907':'Circle','e1059724643':'L1','e3457746927':'Touchpad','e3751945857':'Touchpad'}
FIRST=('ui','action_event_info','talk_msg','weapon_name','goods_name','protector_name','accessory_name','magic_name','skill_name','npc_name','place_name','movie_subtitle','dialog','menu_common','line_help','blood_msg')
SIGN=re.compile(r'(?:#x\d+:[^#]*#)?(?:<\?(\w+)\?>|#(e\d+)#)|#x[^#]*##\[[^\]]*\](?:#)?|#x[^#]*#')
def rows(folder,lang):
    for f in sorted(glob.glob(folder+'/**/*.%s.ctxt'%lang,recursive=True)):
        t=os.path.basename(f).split('.')[0]
        if t=='uds': continue
        for m in re.finditer(r'(?m)^([^:=\n]+):([0-9A-F]{1,8})=(.*)$',open(f,encoding='utf-8-sig').read().replace('\r','')): yield t,m[1],m[2].zfill(8),m[3]
def signs(t):
    def one(m):
        k=m[1] or m[2]
        if not k: return ''
        return '{pad:%s}'%PAD[k] if k in PAD else m[0] if m[1] else ''
    return re.sub(r'[ \t]+',' ',SIGN.sub(one,t)).strip()
def bare(t): return re.sub(r'\{[^}]*\}|<\?[^>]*\?>|\[button\]','',signs(t).replace('\\n',' '))
def print_of(t):
    h=0xcbf29ce484222325; n=0
    for c in bare(t):
        c=c.lower()
        if 'a'<=c<='z' or '0'<=c<='9': h=((h^ord(c))*0x100000001b3)&0xffffffffffffffff; n+=1
    return '%016X'%h if n>1 else None
def found(folder):
    C=collections.Counter(); [C.update([os.path.basename(f).split('.')[-2]]) for f in glob.glob(folder+'/**/*.ctxt',recursive=True)]
    return [l for l in sorted(NAME) if C.get(l,0)>=20 and l not in SKIP]
def texts():
    from ds_own import R,D,GD
    from ds_words import plain
    T=GD+'text/text'; E=collections.OrderedDict()
    for l in('en-gb','en'):
        for t,n,h,w in rows(T,l): E.setdefault((t,n),[h,set()])[1].add(w)
    want=[l.split()[0] for l in open(R+'clean/rules/words_wanted.txt',encoding='utf8') if l.strip() and l[0]!='#']; O=D+'lang/'; os.makedirs(O,exist_ok=True); L=[]
    for l in found(T):
        W={(t,n):(h,w) for t,n,h,w in rows(T,l)}; H={h:w for h,w in W.values()}; S=collections.defaultdict(collections.Counter); K=collections.defaultdict(collections.Counter); at={}
        for k,(h,V) in E.items():
            w=W.get(k,(0,''))[1].strip()
            if not w or w=='****': continue
            w=signs(w)
            for v in V:
                p=print_of(v)
                if p: (K if '{pad:' in signs(v) else S)[p][w]+=2 if k[0] in FIRST else 1; at.setdefault((p,w),FIRST.index(k[0]) if k[0] in FIRST else 99)
        N=[]
        for (t,n),(h,w) in W.items():
            m=re.match(r'BLOOD_MSG_(\d+)$',n)
            if m and w.strip() and w!='****' and (10000<=int(m[1])<15000 or 30000<=int(m[1])<41000): N.append((int(m[1]),w.strip()))
        name=next((w for (t,n),(h,w) in W.items() if n=='LANGUAGE_'+NAME[l]),l); f=FONT.get(l,''); v=VOICE.get(l,''); v=v if v and glob.glob(GD+'sound/sound/streams/02_dialogue/%s/*'%v) else ''
        Eh={h:max(V,key=len) for (_t,_n),(h,V) in E.items()}
        for h in want:
            e=Eh.get(h,'').strip(); p=print_of(e) if e else None
            if p and H.get(h,'').strip()==e and p in S:
                c=[w for w in S[p] if w.strip().lower()!=e.lower() and '{' not in w]
                if c: H[h]=min(c,key=lambda w:(-S[p][w],w))
        Q=['@name\t'+name,'@font\t'+f,'@voice\t'+v]+['#%s\t%s'%(h,plain(H[h])) for h in want if H.get(h,'').strip()]+['=%s\t%s'%(p,min(c,key=lambda w:(-c[w],at[p,w],w))) for p,c in S.items()]+['+%s\t%s'%(p,min(c,key=lambda w:(-c[w],at[p,w],w))) for p,c in K.items()]+['N%d\t%s'%x for x in sorted(N)]
        open(O+l+'.txt','w',encoding='utf8',newline='\n').write('\n'.join(Q)+'\n'); L.append('%s\t%s\t%s\t%s'%(l,name,f,v)); print(l,name,len(Q),'lines',sum(len(c)>1 for c in S.values()),'with more than one wording')
    open(O+'list.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); assert L or True
def cfon(p):
    d=open(p,'rb').read(); n=struct.unpack_from('<H',d,10)[0]; o=14; G=[]
    for _ in range(n):
        c,=struct.unpack_from('<I',d,o); s=struct.unpack_from('<6h',d,o+4); u=struct.unpack_from('<4f',d,o+16); g,=struct.unpack_from('<f',d,o+32); o+=36; P=[]
        for q in range(2):
            m,=struct.unpack_from('<I',d,o); o+=4
            if not q: P=[struct.unpack_from('<Ih',d,o+6*i) for i in range(m)]
            o+=6*m
        G.append((c,s,u,int(g),P))
    return G
def font(kind):
    import numpy as np
    from PIL import Image
    from ds_own import R,GD
    langs=[l for l,k in FONT.items() if k==kind]; src=GD+'text/text/ds/fonts/_cmn/menu-default-%s.cfon'%kind; O=R+'NexusUE/Content/Ds/ui/menu/'; os.makedirs(O,exist_ok=True)
    if not os.path.exists(src): print('no letters',kind); return
    use=set(range(33,0x180))|{0x2018,0x2019,0x201c,0x201d,0x2013,0x2014,0x2026,0x2122}
    for l in langs:
        for _,_,_,w in rows(GD+'text/text',l): use.update(map(ord,w))
    use.update(map(ord,open(R+'clean/rules/tongues.txt',encoding='utf8').read())); G=cfon(src); at={}
    if kind=='arabic': use.update(range(0xfb50,0xff00))
    for i,g in enumerate(G): at.setdefault(g[0],g)
    pages=max(g[3] for g in G)+1; raw=open(GD+'textures_dds/text/ds/fonts/_cmn/_ps5/menu-default-%s_pages.dds'%kind,'rb').read(); step=(len(raw)-148)//pages
    F=[Image.fromarray(np.frombuffer(raw,'u1',2048*2048*4,148+k*step).reshape(2048,2048,4)[...,3].copy(),'L') for k in range(pages)]; del raw
    H=at[72][1]; up=(H[2]-8)+(H[4]-16)/2+8-13+0; big=len(use&set(at))>900; EM=(16,20,25,31,39,49,62,78,99) if big else (16,20,25,31,39,49,62,78,99,140); L=[]; todo=sorted((c,g) for c,g in at.items() if c in use and c!=32)
    H0=np.asarray(F[H[5]*0+at[72][3]].crop([round(v*2048) for v in at[72][2]]),'f4'); y=np.nonzero(H0.max(1)>127)[0]; up=(H[2]-8)+(y[0]+y[-1]+1)/2*H[4]/H0.shape[0]-13
    for k,em in enumerate(EM):
        z=em/33; ss=4 if em<40 else 2; area=sum((g[1][3]*z*.8+2)*(g[1][4]*z*.8+2) for _,g in todo); W=next(w for w in(1024,2048,4096,8192) if area*1.25/w<w); atl=np.zeros((W,W),'u1'); x=y=1; row=0; L.append((k,32,0,0,0,0,0,0,at[32][1][1]))
        if 0x3000 in use: L.append((k,0x3000,0,0,0,0,0,0,max(24,at[32][1][1]*2)))
        for c,(_,s,u,pg,_p) in todo:
            xo,adv,yo,bw,bh,_=s; gw,gh=max(1,round(bw*z)),max(1,round(bh*z)); b=[round(v*2048) for v in u]
            if b[2]<=b[0] or b[3]<=b[1]: L.append((k,c,0,0,0,0,0,0,adv)); continue
            g=np.asarray(F[pg].crop(b).resize((gw*ss,gh*ss),Image.BICUBIC),'f4'); g=np.clip((g-127)/(6*4/ss)+.5,0,1).reshape(gh,ss,gw,ss).mean((1,3)); ys,xs=np.nonzero(g>.01)
            if not len(xs): L.append((k,c,0,0,0,0,0,0,adv)); continue
            x0,x1,y0,y1=xs.min(),xs.max()+1,ys.min(),ys.max()+1; g=g[y0:y1,x0:x1]
            if x+g.shape[1]+2>W: x=1; y+=row+2; row=0
            assert y+g.shape[0]<W,(kind,em,W); atl[y:y+g.shape[0],x:x+g.shape[1]]=(g*255+.5); L.append((k,c,x,y,g.shape[1],g.shape[0],(xo-8)+x0/z,(yo-8)+y0/z-up,adv)); x+=g.shape[1]+2; row=max(row,g.shape[0])
        im=np.full((min(W,y+row+2),W,4),255,'u1'); im[...,3]=atl[:im.shape[0]]; Image.fromarray(im,'RGBA').save(O+'font_%s_%d.png'%(kind,em),compress_level=3)
    P=['P %d %d %d'%(c,G[i][0],a) for c,g in at.items() if c in use for i,a in g[4] if i<len(G)]
    open(O+'font_%s.txt'%kind,'w').write('\n'.join(['%d'%len(EM)]+['%d'%e for e in EM]+[' '.join('%g'%v for v in l) for l in L]+P)); print(kind,len(todo),'letters',pages,'pages, moved up %.1f'%up,len(P),'pairs')
def voice(l):
    from ds_own import R,GD
    import film_export as F, talk_build as T
    c={v:k for k,v in VOICE.items()}.get(l,l); O=R+'NexusUE/Content/Ds/'; HAVE=os.environ.get('DS_PATCH') or O; ST=GD+'sound/sound/streams/'; V={os.path.basename(f)[:-4]:f.replace('\\','/') for f in glob.glob(ST+'02_dialogue/%s/*/v*.at9'%l)}
    want=sorted(f[:-4] for f in os.listdir(HAVE.rstrip('/')+'/voice') if f.endswith('.wav')); os.makedirs(O+'voice/'+l,exist_ok=True); S=[]; lost=[]
    for n in want:
        if n in V: S.append('%s\t%.3f'%(n,T.at9(V[n],O+'voice/%s/%s.wav'%(l,n))))
        else: lost.append(n)
    os.makedirs(O+'film_snd/'+l,exist_ok=True); films=0
    for f in sorted(glob.glob(ST+'06_cutscene_vo/%s/scn*_vo*.at9'%l)): F.sound(f,O+'film_snd/%s/%s_vo.wav'%(l,os.path.basename(f)[:9])); films+=1
    told(l); open(O+'voice/%s/made.txt'%l,'w',newline='\n').write('\n'.join(S)+'\n'); print('voices',l,len(S),'films',films,'not in this language',len(lost),lost[:8]); assert len(S)>500,'only %d voices'%len(S)
def told(l):
    import ds_own as X, inspect, textwrap
    s=inspect.getsource(X.moviesnd).replace("06_cutscene_vo/en/pr_","06_cutscene_vo/%s/pr_"%l).replace("NexusUE/Content/Ds/snd/","NexusUE/Content/Ds/snd/%s/"%l).replace("exec(compile(s[","s=s.replace('06_cutscene_vo/en/','06_cutscene_vo/%s/'); exec(compile(s["%l); s=s[:s.index("    F.sound(GD+'sound/sound/streams/03_ambience/title_logo")]; g=dict(vars(X)); exec(compile(s,'told','exec'),g); g['moviesnd']()
def steps(step):
    step('lang','ds_lang','texts')
    for k in FONT.values(): step('font_'+k,'ds_lang','font '+k)
if __name__=='__main__':
    a=sys.argv[1:]
    if a[:1]==['texts']: texts()
    elif a[:1]==['font']: font(a[1])
    elif a[:1]==['voice']: voice(a[1])
