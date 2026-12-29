import sys,os,re,json,glob,struct
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; TMP=R+'out/snd_gap/'; O='E:/DemonsSouls/data/other/'; AN='E:/DemonsSouls/data/animations/characters/'
for q in(R+'tools',R+'clean',R+'out'):
    if q not in sys.path: sys.path.append(q)
FFX='$/CP11DEMONSSOULS/SFX/OUTPUTDATA/MAIN/EFFECT/F%07d.FFX'
OWN={601,22614,22634,22636,22643}
METRES=0xfe233a59
HANDS=('c2110',)
L=lambda f:json.load(open(f,encoding='utf-8'))
def save(f,x):
    os.makedirs(D,exist_ok=True); open(D+f+'.part','w',encoding='utf-8',newline='').write(json.dumps(x,separators=(',',':'),ensure_ascii=False)); os.replace(D+f+'.part',D+f)
def blows():
    from tae_data import bnd,tae,R as CH
    G=L(D+'game.json'); A=G['alias']; new={}; have={}
    for f in glob.glob(AN+'c*/animation/**/*.cani',recursive=True):
        m=re.search(r'/characters/(c\d{4})[^/]*/.*/a(\d\d)_(\d{4})\w*\.cani$',f.replace('\\','/'))
        if m: have.setdefault(m[1],set()).add(int(m[2])*10000+int(m[3]))
    for c,M in sorted(G['moves'].items()):
        f=CH+'%s/%s.anibnd'%(c,c)
        if c[:1]!='c' or not os.path.exists(f): continue
        for n,b in bnd(f).items():
            if not n.endswith('.tae'): continue
            for i,p in tae(b).items():
                if not 3000<=i%10000<4000 or str(i) not in M or i in have.get(c,()): continue
                q=struct.unpack_from('<Q',b,p+0x28)[0]
                if q+16>len(b) or struct.unpack_from('<Q',b,q)[0]!=0: continue
                r=struct.unpack_from('<4i',b,struct.unpack_from('<Q',b,q+8)[0])[2]
                if r>=0 and r!=i and r in have.get(c,()) and A.get(c,{}).get(str(i))!=r: A.setdefault(c,{})[str(i)]=r; new.setdefault(c,{})[i]=r
    print('blows that borrow the movement of another one',sum(map(len,new.values())),new)
    if 53005 not in new.get('c2110',{}) and str(53005) not in A.get('c2110',{}): print('LEFT OUT the throws of the scale miners')
    save('game.json',G); T=[]
    for c in HANDS:
        for n,b in bnd(CH+'%s/%s.anibnd'%(c,c)).items():
            if not n.endswith('.tae'): continue
            for i,p in sorted(tae(b).items()):
                if str(i) not in G['moves'].get(c,{}): continue
                k=struct.unpack_from('<I',b,p)[0]; e=struct.unpack_from('<Q',b,p+16)[0]
                for j in range(k):
                    d=struct.unpack_from('<Q',b,e+32*j+16)[0]; t,q=struct.unpack_from('<2Q',b,d)
                    if t==2 and q+12<=len(b):
                        m,_,y=struct.unpack_from('<3i',b,q)
                        if m>0: T.append('%s %d %d %d'%(c,i,y,m))
    open(D+'shotdmy.txt','w',encoding='utf8',newline='\n').write('\n'.join(T)+'\n'); print('throws that leave the hands',len(T))
def fields(b,o,e):
    from cgpr import varint
    n=struct.unpack_from('<H',b,o)[0]; o+=2; r={}
    for _ in range(n):
        h=b[o:o+4].hex(); z,p=varint(b,o+4); r.setdefault(h,(p,p+z)); o=p+z
        if o>e: raise ValueError('fields')
    return r
def named(f):
    import cgpr
    b=open(f,'rb').read(); c,E,_=cgpr.entities(b); r=[]
    for n,fl,ix,pa in E:
        q=pa; up=''
        while q>=0: up+=E[q][0]+'/'; q=E[q][3]
        if 'Destruct' in up: continue
        for i in ix:
            h,p,z=c[i]
            if h!='9c2ef44b': continue
            y,o=cgpr.varint(b,p+4); F=fields(b,o,o+y)
            if '947e6e93' not in F or '08839d4c' not in F or not b[F['08839d4c'][0]]: continue
            N=fields(b,*F['947e6e93'])
            if '1cb7c72f' not in N: continue
            x,j=cgpr.varint(b,N['1cb7c72f'][0]); s=b[j:j+x].decode('latin1')
            if s and not s.startswith('hap') and s not in r: r.append(s)
    return r
def near_far(bk,n):
    p=bk.p(bk.N[n])
    if bk.S[p+0x10] or not bk.S[p+4]&0x40: return None
    o=bk.gx+bk.q(p+0x18); z=struct.unpack_from('<I',bk.S,o)[0]; x=bk.S[o:o+z]; H=lambda k:struct.unpack_from('<H',x,k)[0]; I=lambda k:struct.unpack_from('<I',x,k)[0]; at=lambda k:k+I(k)
    if I(0x50)!=METRES: return None
    a,_,b=struct.unpack_from('<3f',x,0x70); cv=at(0x30); nd=at(0x38); F=[]
    def gain(k,u):
        d=cv+0x18*k; m=H(d+2); e=struct.unpack_from('<%df'%m,x,at(d+8)); j=next((j for j in range(m) if u<=e[j]),m-1); c=struct.unpack_from('<4f',x,at(d+16)+16*j)
        return ((c[0]*u+c[1])*u+c[2])*u+c[3]
    for m in re.finditer(rb'([!-~][ -~]{3,})\0',x):
        s=m.start(1); t=m[1].decode()
        if t not in bk.N or t==n: continue
        lo,hi=struct.unpack_from('<2f',x,s+260); q=nd+0x28*(I(s+288)-1)
        if I(s+288)>H(0x12): return None
        K=[H(at(q+8)+2*j) for j in range(H(q+2))]
        if any(k>=H(0x10) for k in K): return None
        U=[lo+(hi-lo)*j/12 for j in range(13)]; G=[1.]*13
        for k in K: G=[g*max(0,gain(k,u)) for g,u in zip(G,U)]
        P=[]
        if lo>0: P+=[round(a+(b-a)*lo-.01,2),0]
        for g,u in zip(G,U): P+=[round(a+(b-a)*u,2),round(g,3)]
        if hi<1: P+=[round(a+(b-a)*hi+.01,2),0]
        F.append((t,P))
    return F or None
def far_one(bk,n,C,make):
    F=near_far(bk,n)
    if not F: return False
    v=bk.f(bk.p(bk.N[n])+8); W=[]
    for t,P in F:
        if t not in C and not make(bk,t,t,'more',C): print('LEFT OUT the part',t); continue
        if set(P[1::2])!={1.}: C[t]['u']=P
        if abs(v-1)>1e-3: C[t]['v']=[round(q*v,4) for q in C[t]['v']] if isinstance(C[t]['v'],list) else round(C[t]['v']*v,4)
        W.append(t)
    if W: C[n]={'w':W}
    return bool(W)
def shots():
    import fx2_ids as I,snd_build as S,ds_sndmore as M
    F=set()
    for l in open(D+'fxg.txt',encoding='utf8'):
        if l.startswith('B '): q=l.split(); F|={int(q[2]),int(q[3])}
    K=I.raw('cp11effects.crmp'); W={}
    for x in sorted(F-OWN):
        p=K.get(I.fnv(FFX%x)) if x>0 else None
        if not p or not p.endswith('.cgpr') or '/debug/' in p: continue
        f=O+p[2:].replace('****','_cmn')
        if not os.path.exists(f): print('LEFT OUT the effect',x,p); continue
        try: n=named(f)
        except Exception as e: print('LEFT OUT the sounds of',x,repr(e)[:80]); continue
        if n: W[x]=n
    live=L(D+'snd.json'); C,al=live['c'],live['alias']; os.makedirs(TMP,exist_ok=True); S.OUT=TMP; S.O=S.Out(); M.S=S
    gap={n for v in W.values() for n in v if n not in C and n not in al}; got=set()
    for f in sorted(glob.glob(S.B+'**/*.bnk',recursive=True)):
        f=f.replace('\\','/')
        if '/avatar' in f or '/dialogue/' in f or '/vibration/' in f or gap<=got: continue
        with open(f,'rb') as h: a=struct.unpack('<8I',h.read(32)); h.seek(a[2]); t=h.read(a[3])
        if not any(b'\0'+n.encode()+b'\0' in t or n.encode()+b'\0' in t for n in gap-got): continue
        bk=S.Bank(f)
        for n in sorted(gap-got):
            if n not in bk.N: continue
            try: ok=far_one(bk,n,C,M.make) or M.make(bk,n,n,'more',C)
            except Exception as e: ok=False; print('LEFT OUT the sound',n,repr(e)[:80])
            if ok: got.add(n)
    for n in sorted(gap-got): print('no waves for',n)
    T=[]
    for x,v in sorted(W.items()):
        for n in v:
            e=C.get(al.get(n,n))
            if e: T.append('%d %s %d'%(x,al.get(n,n),1 if e.get('l') or re.search('(loop|_lp|travel)$',n) else 0))
    os.makedirs(D,exist_ok=True); open(D+'shotsnd.txt','w',encoding='utf8',newline='\n').write('\n'.join(T)+'\n'); save('snd.json',live)
    print('effects of shots with sounds',len(W),'sounds new',len(got),'rows',len(T)); return bool(T)
def main():
    blows(); return 0 if shots() else 1
if __name__=='__main__': sys.exit(main())
