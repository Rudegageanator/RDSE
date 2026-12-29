import sys,os,struct,json,glob,re,random,hashlib,ctypes,wave,collections
import numpy as np
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import talk_build as T, cgpr
D='E:/DemonsSouls/data/'; B=D+'sound/sound/banks/'; SD=D+'sound/sound/streams/'; OUT='E:/DemonsSouls/source/nexus_ue/export_bol/snd/'
TICK=240.; SR=48000
def voice_for(f):
    m=re.search(r'avatar/vo_avt(\d\d)\.bnk$',f.replace('\\','/')); V=('01','04','09','12','18','19')
    if not m or m[1] not in V or os.path.exists(f): return f
    k=V.index(m[1])//3*3
    for n in V[k:k+3]+V[3-k:6-k]:
        g=f[:-6]+n+'.bnk'
        if os.path.exists(g): print('not in the game folder: vo_avt%s.bnk, the voice %s stands for it'%(m[1],n)); return g
    return f
class Bank:
    def __init__(s,f):
        f=voice_for(f); b=open(f,'rb').read(); s.path=f; s.n=os.path.basename(f)[:-4]; s.a=a=struct.unpack_from('<8I',b,0); s.size=len(b)
        S=s.S=b[a[2]:a[2]+a[3]]; s.W=b[a[4]:a[4]+a[5]]; s.tail=b[a[6]:]; q=s.q=lambda o:struct.unpack_from('<Q',S,o)[0]
        s.cnt=struct.unpack_from('<7H',S,0x1b8); s.sp,s.wt,s.ht,s.s0,s.gr=[q(0x120+8*i) for i in range(5)]; s.gx,s.gd=q(0x160),q(0x168); s.N={}
        for i in range(s.cnt[0]): s.N.setdefault(s.name(i),i)
    def p(s,i): return s.q(s.sp+8*i)
    def name(s,i): p=s.p(i); return s.S[p+0xbc:s.S.index(b'\0',p+0xbc)].decode('latin1')
    def f(s,o): return struct.unpack_from('<f',s.S,o)[0]
    def grains(s,i):
        p=s.p(i); go=s.gr+s.q(p+0x18)
        for k in range(s.S[p+0x10]):
            o=go+16*k; yield s.S[o+3],s.S[o:o+3],struct.unpack_from('<I',s.S,o+4)[0],s.gd+s.q(o+8)
    def cs(s,o): return s.S[o:s.S.index(b'\0',o)].decode('latin1')
    def graph(s,i):
        p=s.p(i)
        if s.S[p+0x10] or not s.S[p+4]&0x40: return []
        o=s.gx+s.q(p+0x18); x=s.S[o:o+struct.unpack_from('<I',s.S,o)[0]] if o+4<=len(s.S) else b''; me=s.name(i); out=[]
        for m in re.finditer(rb'([!-~][ -~]{3,})\0',x):
            t=m[1].decode()
            for j in range(4):
                if t[j:] in s.N:
                    if t[j:]!=me and t[j:] not in out: out.append(t[j:])
                    break
        return out
    def choice(s,i):
        p=s.p(i); o=s.gx+s.q(p+0x18); x=s.S[o:o+struct.unpack_from('<I',s.S,o)[0]]; by={0x560e88e0:'player_use_item'}.get(struct.unpack_from('<I',x,0x50)[0]) if len(x)>0x80 else None
        if not by: return None
        a,_,b=struct.unpack_from('<3f',x,0x70); row=[]
        for m in re.finditer(rb'([!-~][ -~]{3,})\0',x):
            l,h=struct.unpack_from('<2f',x,m.start(1)+260); row.append([round(a+l*(b-a)+.5),round(a+h*(b-a)-.5),m[1].decode()])
        return dict(by=by,cases=sorted(row)+[['else',None,None]])
    def wave(s,x):
        w=s.q(s.wt+8*x)
        if w>=len(s.W): return None
        h=struct.unpack_from('<I',s.W,w)[0]; n=s.W[w+8:w+8+h].split(b'\0')[0].decode('latin1')
        if x>=s.cnt[5]: r=stream(n); return ('file',r,n) if r else None
        return ('ram',w,n)
    def check(s):
        S=s.S; a=s.a; c=s.cnt; e=[]; t=lambda n,v: None if v else e.append(n)
        t('head',a[:3]==(3,3,0x20) and a[7]==0x30 and S[:4]==b'SBlk'); t('end',a[6]+48==s.size and s.tail[:4]==b'ZLSD'); t('blocks',a[2]+a[3]<=a[4] and a[4]+a[5]<=a[6])
        t('waves',c[3]==c[5]+c[6]); t('wave table',s.ht-s.wt==8*2*c[3] or s.ht-s.wt==8*c[4]); t('sound table',s.wt-s.sp==8*c[1])
        t('grains',sum(S[s.p(i)+0x10] for i in range(c[0]))==c[2]); t('index',all(struct.unpack_from('<H',S,s.p(i)+2)[0]==i for i in range(c[0])))
        for i in range(c[0]):
            for k,_,_,d in s.grains(i):
                if k&127 in(1,0x2d): t('wave index',struct.unpack_from('<I',S,d+0x54)[0]<c[3])
                if k&127 in(5,8): t('child index',struct.unpack_from('<i',S,d+12)[0]<c[0])
        return sorted(set(e))
_st={}
def stream(n):
    if not _st:
        for f in glob.glob(SD+'**/*.*',recursive=True):
            r=os.path.relpath(f,SD).replace('\\','/').lower(); _st[r]=f; b=os.path.basename(r)
            if '02_dialogue/' not in r or '/en/' in r: _st.setdefault('*'+b,f)
    n=n.lower(); return _st.get(n) or _st.get('*'+os.path.basename(n))
_L=T._L; _C={}
def riff(b):
    ck=T.chunks(b); fm=ck[b'fmt ']; tot,_,dl=struct.unpack('<3I',ck[b'fact'][:12]); n,sr=struct.unpack_from('<HI',fm,2); d=ck[b'data']
    h=ctypes.c_void_p(_L.Atrac9GetHandle()); assert _L.Atrac9InitDecoder(h,fm[44:48])==0; i=T.I(); _L.Atrac9GetCodecInfo(h,ctypes.byref(i)); assert i.ch==n,(i.ch,n)
    nb=len(d)//i.sf; out=np.zeros((nb*i.nf,i.fs*n),np.int16); buf=ctypes.create_string_buffer(d+b'\0'*64,len(d)+64); base=ctypes.addressof(buf); u=ctypes.c_int(); k=0; dec=_L.Atrac9Decode
    for s in range(nb):
        p=base+s*i.sf
        for _ in range(i.nf):
            r=dec(h,ctypes.c_void_p(p),ctypes.c_void_p(out.ctypes.data+k*i.fs*n*2),ctypes.byref(u)); assert r==0,(s,hex(r)); p+=u.value; k+=1
    _L.Atrac9ReleaseHandle(h); a=out.reshape(-1,n)[dl:dl+tot]; assert len(a)==tot,(len(a),tot); lp=None; s=ck.get(b'smpl')
    if s and struct.unpack_from('<I',s,28)[0]: x,y=struct.unpack_from('<2I',s,44); lp=(x-dl,min(tot,y+1-dl))
    return a,sr,lp
def audio(bk,w,rate):
    key=(w[1] if w[0]=='file' else (bk.path,w[1]))
    if key in _C: return _C[key]
    if w[0]=='file':
        b=open(w[1],'rb').read(); b=b[b.find(b'RIFF'):]
        if T.chunks(b)[b'fmt '][2]==16:
            t=OUT+'_.wav'; T.at9(w[1],t); q=wave.open(t); a=np.frombuffer(q.readframes(q.getnframes()),np.int16).reshape(-1,1); sr=q.getframerate(); q.close(); os.remove(t); lp=None
        else: a,sr,lp=riff(b)
    else:
        o=w[1]; h=struct.unpack_from('<I',bk.W,o)[0]; r=bk.W.find(b'RIFF',o,o+h+400)
        if r>=0: a,sr,lp=riff(bk.W[r:r+8+struct.unpack_from('<I',bk.W,r+4)[0]])
        else:
            z=struct.unpack_from('<10i',bk.W,o+8+h); assert z[3]==1 and z[4]==16 and rate,('plain',bk.n,w,z); e=o+8+h+40; a=np.frombuffer(bk.W,np.int16,z[6],e).reshape(-1,1); sr=int(round(rate)); lp=(z[8],z[9]) if z[9]>z[8]>=0 else None
    a=a.astype(np.float32)/32768
    if a.shape[1]==4: a=np.stack([a[:,0]+.7071*a[:,2],a[:,1]+.7071*a[:,3]],1)
    elif a.shape[1]==8: a=np.stack([a[:,0]+.7071*(a[:,2]+a[:,4]+a[:,6]),a[:,1]+.7071*(a[:,2]+a[:,5]+a[:,7])],1)
    elif a.shape[1] not in(1,2): a=a[:,:1]
    if len(a)<SR*30: _C[key]=(a,sr,lp)
    return a,sr,lp
VARS=dict(voiceEnabled=1.,foleyEnabled=1.,armor_class=1.)
MUTE=('hap','pad_'); REG={}
def run(bk,i,take=0,var={},force=False):
    rnd=random.Random(i*1000003+take*7919); info=dict(choices=1,sel=[],ext=set(),skip=collections.Counter(),rand=0); V=dict(VARS,**var); reg=collections.defaultdict(int,REG); GR=reg; parts=[]; pick=[0]
    def cond(d,lr):
        S=bk.S; a,b,c,e=S[d:d+4]
        if c==0xff: return True
        if c==0xfe: return False
        x,y=struct.unpack_from('<ii',S,d+8); n=bk.cs(d+0x10) if a in(2,3) else ''; m=bk.cs(d+0x10+(len(n)+1 if n else 0)) if b in(2,3) else ''
        val=lambda k,v,n,o:(lr[v] if v>=0 else GR[v]) if k<2 else V.get(n,0.) if k<4 else v if k==4 else bk.f(o)
        x=val(a,x,n,d+8); y=val(b,y,m,d+12); return [x<y,x>y,abs(x-y)<=e/100*max(abs(x),abs(y)),x<=y,x>=y,abs(x-y)>e/100*max(abs(x),abs(y))][c]
    def choose(n):
        info['choices']=max(info['choices'],n); pick[0]+=1
        return take%n if pick[0]==1 else (take*(pick[0]*2-1)+pick[0]*3)%n if n>1 else 0
    def prog(i,g,t,part,depth,lr,pb,t0):
        S=bk.S; G=list(bk.grains(i)); me=bk.name(i); k=0; loops=[]; jumps=0; span=[t,t]; first=len(part['v']); steps=0
        if depth>12: return t
        if not G:
            for n in bk.graph(i)[:1]: t=prog(bk.N[n],g*bk.f(bk.p(bk.N[n])+8),t,part,depth+1,lr,pb,t0)
            return t
        marks={a[0]:j for j,(kd,a,_,_) in enumerate(G) if kd==0x23}
        stop=next((j for j,(kd,_,_,_) in enumerate(G) if kd==0x2b),len(G)); stack=[]; wl=wh=0.; mark_w={}
        def voice(kd,a,d,t):
            x=struct.unpack_from('<I',S,d+0x54)[0]; w=bk.wave(x)
            if not w: info['skip']['empty wave']+=1; return
            pr,vr,pl,ph=S[d+4],S[d+5],S[d+6],S[d+7]; lo=-(pr+pb[0])/100*pl+pb[1]*pl; hi=(pr+pb[0])/100*ph+pb[1]*ph
            part['v'].append((t,bk,w,g*bk.f(d+8),bool(S[d+0x14]&0x40) if kd==1 else struct.unpack_from('<i',S,d+0x84)[0]==-1,lo,hi,vr/10,bk.f(d+0x28),bk.f(d+0x2c),bk.f(d+0x30),bk.f(d+0x80) if kd==1 else 0,bk.f(d+0x50),S[bk.p(i)+0xf]))
        def step(k,t):
            kd,a,dl,d=G[k]; t+=dl/TICK
            if kd&128: return t
            if kd in(1,0x19,0x2d): voice(1 if kd!=0x2d else kd,a,d,t)
            elif kd==5:
                c=struct.unpack_from('<i',S,d+12)[0]
                if c<0: info['ext'].add(bk.cs(d+0x18) if d+0x18<len(S) else '?')
                elif not bk.name(c).startswith(MUTE) and c!=i:
                    gv,cv=bk.f(d),bk.f(bk.p(c)+8); m=S[d+8]&15; gg=gv*g*cv if m==2 else gv*cv if m==1 else gv*g; P=dict(v=[],every=None,child=bk.name(c)); prog(c,gg,t,P,depth+1,collections.defaultdict(int),[0,0.],t)
                    if P['every'] is not None: parts.append(P)
                    else: part['v']+=P['v']
            elif kd==8:
                c=struct.unpack_from('<i',S,d+12)[0]
                if c<0: info['ext'].add(bk.cs(d+0x18) if d+0x18<len(S) else '?')
                else: t=prog(c,bk.f(bk.p(c)+8)*(g/(bk.f(bk.p(i)+8) or 1)),t,part,depth+1,lr,[0,0.],t0)
            return t
        def body(j0,t,lw,hw):
            part['every']=[lw,hw]
        while k<stop and steps<3000:
            steps+=1; kd,a,dl,d=G[k]
            if kd&128: k+=1; continue
            if kd in(1,5,8,0x19,0x2d):
                nt=step(k,t)
                if kd==8: wl+=nt-t; wh+=nt-t
                else: wl+=dl/TICK; wh+=dl/TICK
                t=nt; k+=1; continue
            t+=dl/TICK; wl+=dl/TICK; wh+=dl/TICK
            if kd in(0x30,0x27):
                if kd==0x30: n,w,pr=S[d],S[d+1],S[d+0x16] if S[d+0x17] else 100
                else: n,w,pr=a[0],a[1],100
                info['choices']=max(info['choices'],n)
                if pr<100 and stack: part['pr']=min(pr,part.get('pr',100))
                elif pr<100 and not force and rnd.random()*100>=pr: info['rand']=1; info['pr']=pr; k+=1+n*w; continue
                info['rand']|=pr<100; c=choose(max(1,n))
                for q in range(w): t=step(k+1+c*w+q,t) if k+1+c*w+q<len(G) else t
                k+=1+n*w; continue
            if kd==0x3b:
                src,n,ri=S[d],S[d+1],struct.unpack_from('<b',S,d+2)[0]; nm=bk.cs(d+0x44) if src in(2,3) else 'register %d'%ri; v=V.get(nm,0.) if src in(2,3) else (lr[ri] if src==1 else GR[-ri-1]); c=n; row=[]
                for q in range(n+1):
                    if k+1+q>=len(G): break
                    kk,_,_,dd=G[k+1+q]; ch=struct.unpack_from('<i',S,dd+12)[0] if kk in(5,8) else -1; row.append([bk.f(d+4+4*q),bk.f(d+0x24+4*q),bk.name(ch) if ch>=0 else None] if q<n else [None,None,bk.name(ch) if ch>=0 else None])
                    if q<n and c==n and bk.f(d+4+4*q)<=v<=bk.f(d+0x24+4*q): c=q
                if src in(2,3) and any(r[2] for r in row) and not any(r[2] and r[2].startswith(('hap','pad')) for r in row): info['sel'].append([nm,row])
                if k+1+c<len(G): t=step(k+1+c,t)
                k+=n+2; continue
            if kd==0x10:
                a1,b1=S[d],S[d+1]
                if cond(d+4,lr):
                    for q in range(a1): t=step(k+1+q,t)
                else:
                    for q in range(b1): t=step(k+1+a1+q,t)
                k+=1+a1+b1; continue
            if kd==0xe: k+=1 if cond(d,lr) else 2; continue
            if kd==0x22:
                r=struct.unpack_from('<b',S,0)[0]; r,c,v=struct.unpack('<bbb',a); x=lr[r] if r>=0 else GR[r]; k+=1 if [x<v,x==v,x>v,x!=v,x<=v,x>=v][c] else 2; continue
            if kd==0xb: stack.append((k,t,wl,wh,len(part['v']))); k+=1; continue
            if kd in(0xc,0xd):
                if not stack: k+=1; continue
                j,tt,l0,h0,_=stack[-1]
                if cond(d,lr) and d+4<=len(S):
                    body(j,t,wl-l0,wh-h0); return t
                if kd==0xc: stack.pop()
                k+=1; continue
            if kd==0x17:
                if cond(d,lr):
                    while k<stop and G[k][0]!=0xc: k+=1
                    if stack: stack.pop()
                k+=1; continue
            if kd==0x24 or kd==0x2e:
                if kd==0x2e: n=a[1]+1 if a[1]>a[0] else a[0]+1; m=list(range(a[0],a[1]+1)) if a[1]>=a[0] else [a[0]]; m=m[choose(len(m))]
                else: m=a[0]
                if m not in marks: return t
                if marks[m]<=k:
                    l0,h0=mark_w.get(m,(wl,wh)); body(marks[m],t,wl-l0,wh-h0); return t
                k=marks[m]; continue
            if kd==0x23: mark_w[a[0]]=(wl,wh); k+=1; continue
            if kd==0x1a: m=(a[0]|a[1]<<8|a[2]<<16)/TICK; x=rnd.random()*m; t+=x; wh+=m; wl+=0; part.setdefault('cuts',[]).append((t,len(part['v']))); info['rand']=1; k+=1; continue
            if kd==0x2f:
                z,m=S[d],struct.unpack_from('<H',S,d+2)[0]/TICK
                if z==2: x=rnd.random()*m; t+=x; wh+=m; part.setdefault('cuts',[]).append((t,len(part['v'])))
                k+=1; continue
            if kd==0x1b: pb=[a[0],pb[1]]; k+=1; continue
            if kd==0x1c: pb=[pb[0],struct.unpack('<b',a[:1])[0]/100]; k+=1; continue
            if kd==0x1d: pb=[pb[0],pb[1]+struct.unpack('<b',a[:1])[0]/100]; k+=1; continue
            if kd in(0x1e,0x1f,0x20,0x21,0x28):
                r,x,y=struct.unpack('<bbb',a); q=lr if r>=0 else GR
                if kd==0x1e: q[r]=x
                elif kd==0x1f: q[r]=rnd.randint(min(x,y),max(x,y)); info['rand']=1
                elif kd==0x20: q[r]+=1
                elif kd==0x21: q[r]-=1
                else: q[r]+=x
                k+=1; continue
            if kd==0x26:
                e=max([v[0]+v[12] for v in part['v'][first:]]+[t]); wl+=e-t; wh+=e-t; t=e; k+=1; continue
            if kd==0x18: return t
            if kd not in(0,0x14,4,6,0xa,0x29,0x2a,0x36,0x37,0x39,0x3a,0x32,0x41,0x43,0x3c,0x2b,0x3d): info['skip'][hex(kd)]+=1
            k+=1
        return t
    main=dict(v=[],every=None); prog(i,bk.f(bk.p(i)+8),0.,main,0,collections.defaultdict(int),[0,0.],0.); return [main]+parts,info
class Out:
    def __init__(s): s.H={}; s.mute=[]; s.long=[]; s.J={}; s.n=0; s.bytes=0; s.bad=[]; s.lv=[]; s.warn=collections.Counter(); s.sec=0.
    def save(s,group,name,take,a,sr):
        p=(np.clip(a,-1,1)*32767).round().astype(np.int16); h=hashlib.md5(p.tobytes()+b'%d %d'%(sr,p.shape[1])).hexdigest()
        if h in s.H: return s.H[h]
        n=re.sub(r'[^a-z0-9_]+','_',name.lower()).strip('_') or 'x'; r='%s/%s_%d.wav'%(group,n,take)
        while r in s.H.values(): take+=1; r='%s/%s_%d.wav'%(group,n,take)
        os.makedirs(OUT+group,exist_ok=True)
        with wave.open(OUT+r,'wb') as q: q.setnchannels(p.shape[1]); q.setsampwidth(2); q.setframerate(sr); q.writeframes(p.tobytes())
        s.H[h]=r; s.n+=1; s.bytes+=p.nbytes+44; s.sec+=len(p)/sr; return r
def judge(a,sr):
    m=a.mean(1); r=float(np.sqrt((m*m).mean())+1e-9); n=min(len(m),1<<16); x=np.abs(np.fft.rfft(m[:n]*np.hanning(n)))**2+1e-12; return float(np.abs(a).max()),20*np.log10(r),float(np.exp(np.log(x).mean())/x.mean())
def mix(vs,mono,cut=60.,fold=None):
    t0=min(v[0] for v in vs) if fold else 0.; A=[(v,)+audio(v[1],v[2],v[11]) for v in vs]; sr=max(x[2] for x in A); gm=max(x[0][3] for x in A) or 1e-9; L=0; ch=1 if mono else max(x[1].shape[1] for x in A); R=[]
    for v,a,r,_ in A:
        if mono and a.shape[1]==2: a=a.mean(1,keepdims=True)
        if r!=sr: n=int(len(a)*sr/r); a=np.stack([np.interp(np.arange(n)*r/sr,np.arange(len(a)),a[:,c]) for c in range(a.shape[1])],1).astype(np.float32)
        o=int(max(0,v[0]-t0)*sr)
        if o>cut*sr: continue
        if len(a)/sr<v[12]*.98-.02 or len(a)/sr>v[12]*1.02+.02: O.long.append((v[2][2],round(len(a)/sr,3),round(v[12],3)))
        R.append((o,a,v[3]/gm)); L=max(L,o+len(a))
    m=np.zeros((L,ch),np.float32)
    for o,a,g in R: m[o:o+len(a)]+=a*g
    p=float(np.abs(m).max()) if len(m) else 0.
    if p>1: m/=p; gm*=p
    return m,sr,gm
def music(bk,name,i,e):
    G=list(bk.grains(i)); S=bk.S; st=lambda d:bk.wave(struct.unpack_from('<I',S,d+0x54)[0])
    def put(nm,k,w,g): a,sr,lp=audio(bk,w,0); r=O.save('music',nm,k,a,sr); O.lv.append((r,)+judge(a,sr)); return r
    if re.fullmatch(r'm\d+_theme',name):
        Q=[d for k,_,_,d in G if k==0x2d][:2]; w=[st(d) for d in Q]; g=[bk.f(bk.p(i)+8)*bk.f(d+8) for d in Q]; assert 'head' in w[0][2] and struct.unpack_from('<i',S,Q[1]+0x84)[0]==-1
        return dict(e,files=[put(name,0,w[1],1)],vol=round(g[1],4),pitch=[1,1],loop=True,intro=put(name+'_head',0,w[0],1),intro_vol=round(g[0],4))
    if re.fullmatch(r'm1[23]_intro',name): return dict(e,vol=1.,children=[name[:-5]+'theme'])
    if re.fullmatch(r'm\d+_outro',name) and len(G)==1:
        j=bk.N[name[:-5]+'theme']; H=list(bk.grains(j)); m=next(k for k,(kd,a,_,_) in enumerate(H) if kd==0x23 and a[0]==9); L=[(st(d),bk.f(bk.p(j)+8)*bk.f(d+8),dl) for k,_,dl,d in H[m:] if k==0x2d]; fs=[]; dy=[]
        for w,g,dl in L:
            r=put(name,len(fs),w,g)
            if r not in fs: fs.append(r); dy.append(round(dl/TICK,2)); e['vol']=round(g,4)
        return dict(e,files=fs,pitch=[1,1],loop=False,delay=dy)
    if 'playlist' in name:
        row=[]; cyc=[]; lp=False
        for k,a,dl,d in G:
            if k==0xb: lp=True
            if k in(5,8):
                c=struct.unpack_from('<i',S,d+12)[0]
                if c>=0 and not bk.name(c).startswith('mus_'): (cyc if lp else row).append(bk.name(c))
        return dict(e,vol=round(bk.f(bk.p(i)+8),4),first=row,then=cyc) if row or cyc else None
def entry(bk,name,group,var={}):
    i=bk.N[name]; e=dict(group=group,bank=bk.n); p=bk.p(i); S=bk.S; kids=bk.graph(i)
    if not S[p+0x10]:
        if not kids: return None
        c=bk.choice(i); e['vol']=round(bk.f(p+8),4); e['children']=kids
        if c: e['select']=[c]; del e['children']
        return e
    if group=='music':
        q=music(bk,name,i,e)
        if q: return q
    P,info=run(bk,i,0,var); n=min(10,max(info['choices'],4 if info['rand'] else 1)); runs=[(P,info)]+[run(bk,i,k,var) for k in range(1,n)]
    if info['sel']:
        for nm,row in info['sel']:
            if sum(bool(r[2]) for r in row)>1: e.setdefault('select',[]).append(dict(by=nm,cases=[[round(r[0],3) if r[0] is not None else 'else',None if r[0] is None else round(r[1],3),r[2]] for r in row]))
    for q in info['skip']: O.warn[q]+=1
    if info['ext']: e['ext']=sorted(x for x in info['ext'] if not x.startswith(('hap','pad')))
    if not e.get('ext'): e.pop('ext',None)
    if not any(v[3]>0 for R,_ in runs for q in R for v in q['v']):
        P=run(bk,i,0,var,True); runs=[P]+[run(bk,i,k,var,True) for k in range(1,n)] if any(v[3]>0 for q in P[0] for v in q['v']) else []
        if not runs: O.mute.append(name+'@'+bk.n); return e if len(e)>2 else None
        e['chance']=round(info.get('pr',100)/100,2)
    flat=group in('music','ambience','menu') ; ent=[]; shots=[]; gap=[]; loops={}
    for R,_ in runs:
        for part in R:
            part['v']=[v for v in part['v'] if v[3]>0]
            lv=[v for v in part['v'] if v[4]]; sv=[v for v in part['v'] if not v[4]]
            for v in lv: loops.setdefault((id(v[1]),v[2][1],round(v[0],2)),v)
            if not sv: continue
            if part['every'] is None: shots.append(('one',sv,None))
            else:
                cs=[c for t,c in part.get('cuts',[])]; idx=[part['v'].index(v) for v in sv]; G=collections.OrderedDict()
                for v,q in zip(sv,idx): G.setdefault(sum(c<=q for c in cs),[]).append(v)
                lo,hi=part['every']; hi*=100/part.get('pr',100)
                for g in G.values(): shots.append(('rep',g,[lo/len(G),hi/len(G)]))
    vall=[v for _,sv,_ in shots for v in sv]+list(loops.values())
    if not vall: return e if len(e)>2 else None
    pos=max(vall,key=lambda v:v[3]); mono=pos[8]>=0 and not flat
    def fill(q,fs,sv,loop):
        g=[x[1] for x in fs]; q['files']=[x[0] for x in fs]; q['vol']=round(max(g),4)
        if max(g)-min(g)>.002*max(g): q['vols']=[round(x,4) for x in g]
        v=max(sv,key=lambda v:v[3]); q['pitch']=[round(2**(v[5]/12),4),round(2**(v[6]/12),4)]; q['loop']=loop
        if v[7]: q['vol_db']=round(v[7],1)
        if v[8]>=0 and not flat: q['near']=round(v[8],2); q['far']=round(v[9],2); q['falloff']=round(v[10],2)
        q['bus']=v[13]
        return q
    def files(L,nm,fold):
        out=[]; seen=set()
        for sv in L:
            try: a,sr,g=mix(sv,mono,1e9 if group in('music','ambience') else 60.,fold)
            except (AssertionError,KeyError) as x: O.bad.append((name,[v[2][2] for v in sv],repr(x)[:120])); continue
            if not len(a): continue
            j=judge(a,sr); r=O.save(group,nm,len(out),a,sr)
            if (r,round(g,4)) in seen: continue
            seen.add((r,round(g,4))); out.append((r,g)); O.lv.append((r,)+j)
        return out
    done=False
    if loops:
        for k,v in enumerate(list(loops.values())[:8]):
            try: a,sr,lp=audio(v[1],v[2],v[11])
            except (AssertionError,KeyError) as x: O.bad.append((name,[v[2][2]],repr(x)[:120])); continue
            if mono and a.shape[1]==2: a=a.mean(1,keepdims=True)
            if lp and lp[1]-lp[0]>sr*.05 and lp[0]>=0: a=a[lp[0]:lp[1]]
            q=e if not done else dict(group=group,bank=bk.n); nm=name if not done else '%s~%d'%(name,k+1); r=O.save(group,nm,0,a,sr); O.lv.append((r,)+judge(a,sr)); fill(q,[(r,v[3])],[v],True)
            if v[0]>.01: q['start']=round(v[0],3)
            if done: O.J[nm]=q; e.setdefault('with',[]).append(nm)
            done=True
    for kind in('rep','one'):
        L=[s for s in shots if s[0]==kind]
        if not L: continue
        fs=files([s[1] for s in L][:40 if kind=='rep' else 10],name+('~shots' if done else ''),kind=='rep')
        if not fs: continue
        q=e if not done else dict(group=group,bank=bk.n); nm=name if not done else name+('~shots' if kind=='rep' else '~once'); fill(q,fs,[v for s in L for v in s[1]],False)
        if kind=='rep': q['every']=[round(min(s[2][0] for s in L),2),round(max(s[2][1] for s in L),2)]
        if done: O.J[nm]=q; e.setdefault('with',[]).append(nm)
        done=True
    ch=bk.f(p+0x20); lim=S[p+0x11]
    if 0<=ch<1: e['chance']=round(ch,3)
    if lim: e['max']=lim
    return e
ENE=['enemies/bp_crow/bp_crow','enemies/c2000_dregling/*','enemies/c2010_soldier/*','enemies/c2020_knight/*','enemies/c3110_chrystallizard/*','enemies/c5001_phalanx/*','boss/c1030_vanguard/*','boss/c5000_phalanxhoplite/*','boss/c5120_bluedragon/*','boss/c5130_reddragon/*']
NO=re.compile(r'^_?vo_avt.*(metal|cloth|stone)mask|^vo_avt.*mask$|_(snow|ice|lava)(_|$)|_remote$|^(test|beep|zz_|;|New |hap|pad_|pltest)|^r_')
def jobs():
    al=lambda n:True; has=lambda *p:(lambda n:n.lstrip('_').startswith(p)); J=[]
    J+=[('ambience/obj_bg_general','objects',al),('ambience/obj_bg_bol','boletaria',al),('ambience/obj_bg_tut','tutorial',al),('ambience/obj_bg_nex','nexus',al),('ds_se_main_new/ds_se_main_new','objects',lambda n:n=='o243200000')]
    J+=[('common/common_sys','menu',al),('common/common','common',al),('common/common_consumables','items',al),('common/common_statuseffects','status',al)]
    J+=[('player_foley/player_foley','player',al),('player_weapon/player_weapon','weapon',al),('hit/hit','hit',al),('hit','hit',al),('magic_spells/magic_miracles','magic',al),('magic_spells/magic_spells','magic',lambda n:n.endswith(('_cast','_launch','_charge','_fire'))),('magic_spells/magic_spells_buffs','magic',al)]
    for e in ENE:
        for f in sorted(glob.glob(B+e+'.bnk')): J.append((os.path.relpath(f,B).replace('\\','/')[:-4],os.path.basename(f).split('_')[0] if not 'crow' in f else 'crow',al))
    J+=[('music/music','music',has('m08','m12','m13','m09','mus_Nexus','j01')),('ambience/amb_str_general','ambience',has('amb_bol_1','amb_tut','amb_nex'))]
    for f in sorted(glob.glob(B+'**/vo_avt*.bnk',recursive=True)): J.append((os.path.relpath(f,B).replace('\\','/')[:-4],'voice_'+os.path.basename(f)[3:8],lambda n:not n.endswith('mask'))) if re.search(r'vo_avt(01|04|09|12|18|19)',f) else None
    return J
def build():
    global O
    import shutil
    O=Out(); os.makedirs(OUT,exist_ok=True); J=O.J; miss=[]; per=collections.OrderedDict()
    for b,g,ok in jobs():
        f=B+b+'.bnk'
        if not os.path.exists(f): print('no bank',b); continue
        bk=Bank(f); e=bk.check(); assert not e,(b,e); c0=O.n; s0=O.bytes; todo=[n for n in bk.N if ok(n) and not NO.search(n) and not n.startswith(('_','$')) and not (n[0]=='r' and n[1:] in bk.N)]; seen=set(); made=0
        while todo:
            n=todo.pop(0)
            if n in seen or n not in bk.N: continue
            seen.add(n); x=entry(bk,n,g)
            if x is None: miss.append(n); continue
            todo+=[q for q in x.get('children',[])+x.get('first',[])+x.get('then',[])+[c[2] for s in x.get('select',[]) for c in s['cases'] if c[2]] if q not in seen and not NO.search(q)]
            if 'children' in x: x['children']=[q for q in x['children'] if not NO.search(q)]
            if n in J and J[n]['bank']!=x['bank']:
                if J[n].get('files') or not x.get('files'): x['other']=1; n=n+'@'+bk.n
            J[n]=x; made+=1
        per[b]=(g,made,O.n-c0,(O.bytes-s0)/1e6); print('%-48s %-10s names %4d files %4d  %.0f MB'%((b,)+per[b]),flush=True); _C.clear()
    def fol(n,d=0):
        x=J.get(n)
        if not x or x.get('files') or d>6: return x
        for c in x.get('children',[])+[c[2] for s in x.get('select',[]) for c in s['cases'] if c[2]]:
            y=fol(c,d+1)
            if y and y.get('files'): return y
    for n,x in list(J.items()):
        c=[q for q in x.pop('children',[]) if q in J]
        if c:
            if len(c)==1: x['of']=c[0]
            else: x['layers' if x['group'] in('ambience','boletaria','tutorial','nexus','music') else 'one_of']=c
            x['_c']=c
    def fol(n,d=0):
        x=J.get(n)
        if not x or x.get('files') or d>6: return x
        C=x.get('_c',[])+[c[2] for s in x.get('select',[]) for c in s['cases'] if c[2]]; C=[q for q in C if q.endswith('_stone')]+C
        for c in C:
            y=fol(c,d+1)
            if y and y.get('files'): return y
    for n,x in J.items():
        if x.get('files'): continue
        y=fol(n)
        if y: x['like']=next(k for k,v in J.items() if v is y)
    for n,x in J.items():
        if 'like' in x:
            y=J[x['like']]; v=x.get('vol',1.)
            for k in('files','pitch','loop','near','far','falloff','every','vol_db','bus'):
                if k in y: x[k]=y[k]
            x['vol']=round(v*y['vol'],4)
            if 'vols' in y: x['vols']=[round(v*q,4) for q in y['vols']]
        x.pop('_c',None); x.pop('other',None)
    J={k:v for k,v in J.items() if v.get('files') or len(v)>3}
    json.dump(J,open(OUT+'snd.json','w',encoding='utf-8'),separators=(',',':'),ensure_ascii=False); report(miss)
def report(miss):
    J=O.J; lv=np.array([x[1:] for x in O.lv]); print('names',len(J),'with files',sum(bool(x.get('files')) for x in J.values()),'wav files',O.n,'seconds %.0f'%O.sec,'MB %.0f'%(O.bytes/1e6))
    print('level: peak median %.3f, rms dB 5/50/95%% %s'%(np.median(lv[:,0]),np.percentile(lv[:,1],[5,50,95]).round(1))); fl=[(x[0],round(x[3],2)) for x in O.lv if x[3]>.5]; print('spectrum like white noise (>0.5):',len(fl),fl[:10]); sl=[x[0] for x in O.lv if x[2]<-75]; print('nearly silent:',len(sl),sl[:20])
    print('not decoded',len(O.bad),O.bad[:10]); print('notes',dict(O.warn)); print('names without waves',len(miss),miss[:60])
    print('switched off in the original (volume 0 or all grains off)',len(set(O.mute)),O.mute[:40]); print('length differs from the bank',O.long)
    json.dump(dict(bad=O.bad,off=O.mute,length=O.long,silent=sl,noisy=fl,empty=miss,warn=dict(O.warn)),open(OUT+'log.json','w'),indent=0)
PLACES_=0
WD=D+'other/scripts/worlds/'
def places():
    R={}; J=json.load(open(OUT+'snd.json',encoding='utf-8')); kinds={'5c411cde':'ambient','4056ffe3':'bed','9c2ef44b':'player'}; nofile=collections.Counter()
    for lv,pat in(('boletaria',['m02_00_00_00']),('tutorial',['m08_00_00_00','m08_01_00_00','m08_02_00_00']),('nexus',['m01_00_00_00'])):
        L=[]
        for d in pat:
            for f in sorted(glob.glob(WD+d+'/**/*.cgpr',recursive=True)):
                b=open(f,'rb').read()
                try: c,E,_=cgpr.entities(b)
                except Exception as x: print('not read',f,x); continue
                for n,fl,ix,par in E:
                    C={c[j][0]:b[c[j][1]:c[j][1]+c[j][2]] for j in ix}; k=next((q for q in kinds if q in C),None)
                    if not k: continue
                    s=[C[k][m.end()+1:m.end()+1+C[k][m.end()]].decode('latin1') for m in re.finditer(rb'\x1c\xb7\xc7\x2f.',C[k],re.S)]; s=[]if not s else s
                    s=[C[k][m.end():m.end()+C[k][m.end()-1]].decode('latin1') for m in re.finditer(rb'\x1c\xb7\xc7\x2f.(.)',C[k],re.S)]; s=[q for q in s if q and q.isprintable()]
                    x=C.get('c1a69458',b''); o=x.find(bytes.fromhex('bbab82ad30')); z=x.find(bytes.fromhex('118e52280c'))
                    if not s or o<0: continue
                    t=struct.unpack_from('<12f',x,o+5); sc=struct.unpack_from('<3f',x,z+5) if z>=0 else (1,1,1); e=dict(sound=s[0],kind=kinds[k],pos=[round(v,3) for v in t[9:]],room=os.path.basename(f)[:-5])
                    if k!='9c2ef44b':
                        v=C.get('e66180ae',b''); r=v.find(bytes.fromhex('d311813a04')); r=struct.unpack_from('<f',v,r+5)[0] if r>=0 else 1.
                        if k=='4056ffe3': e['size']=[round(q,2) for q in sc]; e['rot']=[round(q,4) for q in t[:9]]
                        else: e['radius']=round(r*sc[0],2)
                    if s[0] not in J: nofile[s[0]]+=1
                    L.append(e)
        R[lv]=L; print(lv,len(L),collections.Counter(e['kind'] for e in L),'different sounds',len({e['sound'] for e in L}))
    json.dump(dict(note='original world metres (same as scene.json). bed = box of that size (full edges assumed) where the stereo bed plays; ambient = plays by itself, heard inside radius; player = sound object without its own area: started by an event or by the object (which one is not decoded)',levels=R),open(OUT+'places.json','w',encoding='utf-8'),separators=(',',':'))
    print('named in rooms but not exported',len(nofile),nofile.most_common(40))
def vi(b,o): return cgpr.varint(b,o)
def props(pl):
    k=struct.unpack_from('<H',pl,0)[0]; o=2; d={}
    for _ in range(k): h=pl[o:o+4].hex(); z,p=vi(pl,o+4); d[h]=pl[p:p+z]; o=p+z
    return d
def st(v): return v[1:].decode('latin1') if v and len(v)>1 and v[0]==len(v)-1 else None
RX=re.compile(rb'(?=(....)(.{16})\0{8}\x01\xc5\x9d\x1c\x81\xff\xff\xff\xff\0)',re.S)
class Caws:
    def __init__(s,n):
        b=s.b=open(D+'other/characters/%s/_cmn/%s.caws'%(n,n),'rb').read(); z,o=vi(b,0); o+=z; c=struct.unpack_from('<I',b,o)[0]; o+=4+(b[o+4]==0); s.o=[]
        for _ in range(c): z,p=vi(b,o+4); s.o.append((b[o:o+4].hex(),o,p,p+z)); o=p+z
        need=set(); s.ref=[]
        for h,a,p,e in s.o: r=[(m[1].hex(),m[2]) for m in RX.finditer(b,a,e)]; s.ref.append(r); need|={g for _,g in r}
        t=b[o:]; s.G={}
        for i in range(len(t)-19):
            if t[i:i+16] in need:
                x=struct.unpack_from('<I',t,i+16)[0]
                if x<c: s.G.setdefault(t[i:i+16],x)
    def ob(s,i):
        h,a,p,e=s.o[i]
        if p==e: return '',{}
        z,r=vi(s.b,p+4)
        try: return s.b[p:p+4].hex(),props(s.b[r:r+z])
        except Exception: return s.b[p:p+4].hex(),{}
    def own(s,g):
        if not hasattr(s,'_n'): import caws_events; s._n=caws_events.nodes(s)[0]; s._e=s.effects()
        L=s._n.get(g)
        if not L: return []
        r=[]
        for y in L[1:]:
            if s.o[y][0]=='e86ee867': r+=s._s.get(y,[])
        return r or (s._e.get(L[0],['',[]])[1] if re.fullmatch(r'Audio_Wpn_Whoosh_(Swing|Thrust)_RightHand',s._e.get(L[0],[''])[0]) else [])
    def effects(s):
        s._s={}
        R={}; cur=None
        for i,(h,a,p,e) in enumerate(s.o):
            t,d=s.ob(i)
            if t in('f82bbca4','7e885b05'): cur=i; R[i]=[st(d.get('1cb7c72f',b'')) or '',[]]
            elif h=='e86ee867' and cur is not None:
                x=s.b[a:e]; bo=re.search(rb'\xf4\xea\x7e\x49.(.)',x,re.S); bo=x[bo.end():bo.end()+bo[1][0]].decode('latin1') if bo else ''
                nm=[x[m.end():m.end()+x[m.end()-1]].decode('latin1') for m in re.finditer(rb'\x1c\xb7\xc7\x2f.(.)',x,re.S)]; nm=[q for q in nm if q and re.fullmatch(r'[\w $.-]+',q)]
                w=re.search(rb'weapon_whoosh_(swing|thrust)_sound',x)
                if w: nm=['weap_%s_whoosh'%w[1].decode()]
                if not nm:
                    q=[m.group().decode() for m in re.finditer(rb'[a-z][a-z0-9_]{3,}',x)]; nm=[v for v in q if 'r'+v in q][:1]
                    nm=nm or [v for v in q if re.match(r'(fs|pl|vo|mg|cons|hit|sys|lvl|wpn)_',v) and not v.endswith(('_type','_class','_form'))][:1]
                w=re.search(rb'weapon_(equip|unequip|drop)sounds?_?\w*\.cesm|weapon_(equip|unequip)_sound',x)
                if w: nm=['@weapon_'+(w[1] or w[2]).decode()]
                for n in nm:
                    if not n.startswith(('hap','pad_')) and '_' in n+('_' if len(n)>3 else ''): R[cur][1].append((n,bo)); s._s.setdefault(i,[]).append((n,bo))
        for v in R.values():
            m=re.fullmatch(r'Audio_Wpn_Whoosh_(Swing|Thrust)_RightHand',v[0])
            if m and not v[1]: v[1].append(('weap_%s_whoosh'%m[1].lower(),'r_hand'))
        return R
WHO={'player':'c0000_main','c2000':'c2000_dregling','c2010':'c2010_boletariasoldier','c2020':'c2020_boletariaknight','c3110':'c3110_chrystallizard','c5000':'c5000_phalanxhoplite','c5001':'c5001_phalanx','c5120':'c5120_bluedragon','c5130':'c5130_reddragon','c1030':'c1030_vanguard','crow':'bp_crow'}
def moves():
    J=json.load(open(OUT+'snd.json',encoding='utf-8')); R={}; NM={}; nofile=collections.Counter(); ln={n:n for n in J}; low={n.lower():n for n in J}
    for who,n in WHO.items():
        w=Caws(n); E=w.effects(); M={}; names={}; ev=0; lost=0
        for i in range(len(w.o)):
            t,d=w.ob(i)
            if t!='94f3662a': continue
            r=collections.defaultdict(list)
            for h,g in w.ref[i]: r[h].append(w.G.get(g))
            cl=[x for x in r['bd96a5a8'] if x is not None]
            if not cl: continue
            rows=[]
            for x in r['bdb6a3ab']:
                if x is None: lost+=1; continue
                _,q=w.ob(x); tm=struct.unpack('<f',q['04e4e4df'])[0] if '04e4e4df' in q and len(q['04e4e4df'])==4 else 0.
                for h,g in w.ref[x]:
                    if h=='d71b3a34': rows+=[[round(tm,4),low.get(s.lower(),s),bo] for s,bo in w.own(g)]
            if not rows: continue
            _,c=w.ob(cl[0]); m=re.search(rb'([a-z0-9_]+)\.cani',c.get('726eaa19',b'')); k=m[1].decode() if m else st(c.get('0673e00f',b'')) or '?'; nm=st(c.get('0673e00f',b'')) or ''
            if k in names and names[k]!=nm: k=k+'|'+nm
            names[k]=nm; L=M.setdefault(k,[])
            for q in rows:
                if q not in L: L.append(q)
        for L in M.values(): L.sort(); ev+=len(L)
        R[who]=dict(sorted(M.items())); NM[who]=names; u={q[1] for L in M.values() for q in L}; no=sorted(u-set(J))
        print('%-8s clips %4d events %5d sounds %3d, without file %d %s%s'%(who,len(M),ev,len(u),len(no),no[:25],' lost %d'%lost if lost else ''))
    json.dump(dict(note='character -> clip (name of the .cani; a00_3000 = set 0, clip 3000) -> [seconds, sound, bone]. clip|name = same file used twice under another name',clips=R,names=NM),open(OUT+'moves.json','w',encoding='utf-8'),separators=(',',':'))
def main():
    a=sys.argv[1:]
    if a[:1]==['check']:
        n=s=g=w=0; bad=[]
        for f in sorted(glob.glob(B+'**/*.bnk',recursive=True)):
            b=Bank(f); e=b.check(); n+=1; s+=b.cnt[0]; g+=b.cnt[2]; w+=b.cnt[3]
            if e: bad.append((b.n,e))
        print('banks',n,'sounds',s,'grains',g,'waves',w,'failed',bad); return
    if a[:1]==['info']:
        for f in glob.glob(B+'**/*%s*.bnk'%a[1],recursive=True):
            b=Bank(f)
            if a[2] in b.N:
                print(b.n,a[2],'graph',b.graph(b.N[a[2]])); P,I=run(b,b.N[a[2]])
                for p in P: print(p['every'],[(round(v[0],3),v[2][2],round(v[3],4),'loop' if v[4] else '',round(v[5],2),round(v[6],2),v[8],v[9],round(v[12],2)) for v in p['v']])
                print(I)
        return
    if not a: build()
    if not a or a[0]=='places': places()
    if not a or a[0]=='moves': moves()
if __name__=='__main__': main()
