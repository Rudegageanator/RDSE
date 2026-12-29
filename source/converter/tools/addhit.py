import sys,os,re,glob,json,struct
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, snd_build as SB, char_anim as CA, char_skel as SK, cgpr
D='E:/DemonsSouls/data/'; R='E:/DemonsSouls/source/nexus_ue/'; LIVE=R+'NexusUE/Content/Ds/Data/'
KINDS=['AdditiveDamage','AdditiveDamageGuard','AdditiveDamageGuardBreak']
def hx(s):
    v=0x811c9dc5
    for c in s.encode(): v=((v^c)*0x01000193)&0xffffffff
    return struct.pack('<I',v).hex()
NAME,TRANS,STATE,ANIM,DEST,FADE,ANIMS,SELECT,OP,VALUE,ITEM=[hx(x) for x in ('Name','Transition','AnimState','Animation','Destination','Fade','Animations','Selection','Operation','Value','Anim')]
COND,EVAL,BLENDV,BLENDCH,CHANNEL,BODY,IDLE='d7a6cb51',hx('Evaluator'),hx('BlendValue'),'eb6ed60f','cb0d9dfc','0f977a34','AdditiveDamageIdle'
CH={struct.pack('<I',v).hex():k for k,v in dict(AdditiveDamageDirOG=0x58f3f5ba,AdditiveDamageHitVelocityAngleY=0x9423b097,AdditiveDamagedRagdollBodyIndex=0x4743075e,AdditiveDamageAngleY=0xd49380fb).items()}
FACE={'c1030':'head','c2080':'head'}
REPLACE={'TentacleDamage'}
def vi(b,o):
    v=s=0
    while True:
        c=b[o]; o+=1; v|=(c&127)<<s; s+=7
        if not c&128: return v,o
def props(b,o=0):
    n=struct.unpack_from('<H',b,o)[0]; o+=2; r={}
    for _ in range(n): h=b[o:o+4].hex(); l,o=vi(b,o+4); r[h]=b[o:o+l]; o+=l
    return r,o
def typed(b): return b[:4].hex(),props(b,4)[0]
def rows(b):
    n=struct.unpack_from('<H',b,0)[0]; o=2; r=[]
    for _ in range(n): d,o=props(b,o); r.append(d)
    return r
text=lambda b:SB.st(b or b'') or ''
f32=lambda b:struct.unpack('<f',b)[0]
def when(b):
    t,d=typed(b)
    if t=='c1d31edf':
        a,c=when(d[hx('A')]),when(d[hx('B')]); return True if a is True or c is True else a|c
    if t=='1a4f92ee':
        if d[OP]!=struct.pack('<I',0x4bc5c389): raise ValueError('operation '+d[OP].hex())
        s=[typed(d[hx(k)]) for k in 'AB']; k=sorted(x[0] for x in s)
        if k==['12d2b96b','12d2b96b']: return True if s[0][1].get(VALUE)==s[1][1].get(VALUE) else set()
        body=[text(x[1][BODY]) for x in s if x[0]=='e5c58673']; ch=[CH.get(x[1][CHANNEL].hex()) for x in s if x[0]=='693ab0ee']
        if len(body)==1 and len(ch)==1: return {body[0] if ch[0]=='AdditiveDamagedRagdollBodyIndex' else '? '+body[0]}
    raise ValueError('condition '+t)
def nodes(w):
    b=w.b; t=w.o[-1][3]; n=struct.unpack_from('<I',b,t+20)[0]; o=t+24; r={}
    for _ in range(n):
        g=b[o:o+16]; m=struct.unpack_from('<I',b,o+21)[0]; o+=25; r[g]=[struct.unpack_from('<I',b,o+20*k+16)[0] for k in range(m)]; o+=20*m
    return r
def areas(n):
    r=[]
    for p in sorted(glob.glob(D+'other/scripts/cp11/characters/_cmn/'+n+'*.cgpr')):
        b=open(p,'rb').read(); c,_,_=cgpr.entities(b); a=[]
        for h,q,z in c:
            if h!='8445a79e': continue
            l,o=vi(b[q:q+z],4); d=props(b[q:q+z],o)[0]
            for e in rows(d.get('2f3836e0',b'\0\0')):
                who=[]; w=e['3478fc18']; k=struct.unpack_from('<H',w,0)[0]; o=2
                for _ in range(k): l,o2=vi(w,o); who.append(text(w[o:o2+l])); o=o2+l
                if not text(e['65b35fb3']): continue
                f,g=(np.array(struct.unpack('<3f',e[x])) for x in ('ebf3a69f','6b31de88')); f,g=f/np.linalg.norm(f),g/np.linalg.norm(g)
                a.append((who or None,text(e['65b35fb3']),text(e['a21ac9bd']),g,np.cross(g,f),e['7b77bf37']!=b'\0'))
        assert not r or [x[:3] for x in r]==[x[:3] for x in a],n
        r=a
    return r
def creature(n,more=()):
    w=SB.Caws(n); N=nodes(w); T={k:[] for k in KINDS}; S={}; files={}
    for i in range(len(w.o)):
        t,d=w.ob(i); k=text(d.get(NAME))
        if t==ANIM:
            m=re.search(rb'([\w]+)\.cani',d.get('726eaa19',b''))
            if m: files[k]=m[1].decode()
        if t==STATE and (k.startswith('AdditiveDamage') or k in more) and len(d[ANIM])>8:
            q,p=typed(d[ANIM])
            if q=='0daf2319': S[k]=dict(by='',a=[[text(p[ANIM]),0]])
            elif q=='e085b950':
                a=[]
                for r in rows(p[ANIMS]):
                    u,v=typed(r[ITEM]); a.append([text(v[ANIM]),len(a)]); assert u=='0daf2319',u
                S[k]=dict(by=CH[typed(p[SELECT])[1][CHANNEL].hex()],a=a)
            elif q=='8a42aca0':
                u,v=typed(p[BLENDCH]); S[k]=dict(by=CH[v[CHANNEL].hex()] if CHANNEL in v else text(v['10c2c6dd']),line=1,a=[[text(r[ANIM]),round(f32(r[BLENDV]),3)] for r in rows(p[ANIMS])])
            else: raise ValueError(n+' '+k+' '+q)
        if t==TRANS and k in T:
            c=d.get(COND,b'\0\0'); c=[] if c in(b'',b'\0\0') else rows(c); assert len(c)<2,(n,k,len(c))
            to=[text(w.ob(z)[1].get(NAME)) for z in N.get(d[DEST],[])]; assert len(to)==1,(n,k,to)
            T[k].append([None if not c or (x:=when(c[0][EVAL])) is True else sorted(x),'' if to[0]==IDLE else to[0]])
    on={}
    for i,k in enumerate(KINDS):
        if T[k]: on[str(i+1)]=T[k]
        elif k in S: on[str(i+1)]=[[None,k]]
    return on,S,files
q5=lambda q:[round(float(v),5)+0. for v in (-q[0],-q[2],-q[1],q[3])]
t4=lambda t:[round(100*float(v),3)+0. for v in (t[0],t[2],t[1])]
def clip(n,file,sk,skip=()):
    p=glob.glob(D+'animations/characters/%s/animation/**/%s.cani'%(n,file),recursive=True); assert p,(n,file)
    a=CA.load(p[0].replace('\\','/')); Q,X,Z=(np.asarray(a[k],float) for k in ('quat','trans','scale')); assert Q.shape[1]==len(sk['name']),(n,file,Q.shape)
    ang=np.degrees(2*np.arccos(np.clip(abs(Q[...,3]),0,1))); off=np.linalg.norm(X,axis=-1)*100; tr=[]
    for b in range(Q.shape[1]):
        r,m,z=ang[:,b].max()>0.1,off[:,b].max()>0.02,abs(Z[:,b]-1).max()>2e-3
        if not(r or m or z) or sk['name'][b] in skip: continue
        q=Q[:,b]*np.where(Q[:,b,3:]<0,-1,1); tr.append([sk['name'][b],[v for x in q for v in q5(x)] if r else [],[v for x in X[:,b] for v in t4(x)] if m else []]+([[round(float(x[k]),4) for x in Z[:,b] for k in (0,2,1)]] if z else []))
    big=sorted(((ang[:,b].max(),sk['name'][b]) for b in range(Q.shape[1])),reverse=True)[:4]
    return dict(n=int(a['n']),fps=round(float(a['fps']),3),t=tr),'%d pictures, %d bones; %s; last picture %.1f deg %.1f cm from rest'%(a['n'],len(tr),', '.join('%s %.0f deg'%(b,v) for v,b in big if v>0.5),ang[-1].max(),off[-1].max())
def below(sk,top):
    r=set(); P=sk['parent']; N=sk['name']
    for i in range(len(N)):
        k=P[i]
        while k>=0 and N[k]!=top: k=P[k]
        if k>=0: r.add(N[i])
    return r
def level(cl,sk):
    at={b:i for i,b in enumerate(sk['name'])}; bones=sorted({t[0] for c in cl for t in c['t']},key=at.get)
    for c in cl: have={t[0]:t for t in c['t']}; c['t']=[have.get(b,[b,[],[]]) for b in bones]
def shapes(ss):
    r=[]
    for s in ss:
        if s['t']=='capsule': r.append(s['a']+s['b']+[s['r']])
        elif s['t']=='sphere': r.append(s['c']+s['c']+[s['r']])
        elif s['t']=='box': F=s['frame']; r.append(F['o']+F['x']+F['y']+F['z']+s['half'])
        elif s['t']=='convex': v=np.array(s['v']); lo,hi=v.min(0),v.max(0); r.append([round(float(x),3) for x in (lo+hi)/2]+[1,0,0,0,1,0,0,0,1]+[round(float(x),3) for x in (hi-lo)/2])
    return r
def main():
    out=sys.argv[sys.argv.index('--out')+1] if '--out' in sys.argv else None; J={'rule':''.strip()}; RD=json.load(open(LIVE+'ragdoll.json',encoding='utf8'))['characters']
    for p in sorted(glob.glob(D+'other/characters/*/_cmn/*.caws')):
        n=os.path.basename(p)[:-5]
        if n!=os.path.basename(os.path.dirname(os.path.dirname(p))) or b'AdditiveDamage' not in open(p,'rb').read(): continue
        ar=[a for a in areas(n) if a[1] not in REPLACE]; on,S,files=creature(n,[a[1] for a in ar]); c=n.split('_')[0]; sk=SK.load(glob.glob(D+'animations/characters/%s/_cmn/*.cskl'%n)[0].replace('\\','/')); C={}; used=set(); print('==',n); skip=below(sk,FACE[c]) if c in FACE else ()
        for s in S.values():
            for a,_ in s['a']:
                if a not in C: C[a],rep=clip(n,files[a],sk,skip); print('   clip %-22s %s'%(a,rep)); used|={t[0] for t in C[a]['t']}; assert max((2*np.degrees(np.arccos(min(1,abs(t[1][3])))) for t in C[a]['t'] if t[1]),default=0)<60,(n,a,'no differences: the first picture is far from rest')
        for s in S.values():
            if 'line' in s: level([C[a] for a in dict.fromkeys(a for a,_ in s['a'])],sk)
        rest={b:q5(sk['quat'][i])+t4(sk['trans'][i]) for i,b in enumerate(sk['name']) if b in used}
        F=RD[c]; B=F['files'][F['default']]['bodies']; bodies=[[b['name'],b['bone'],shapes(b['shapes'])] for b in B]; have={b[0] for b in bodies}
        area=[]
        for who,to,bone,g,h,only in ar:
            assert to in S and (who is None or set(who)<=have),(to,who); area.append(dict(who=who,state=to,bone=bone,u=[round(float(v),5) for v in (g[0],g[2],g[1])],r=[round(float(v),5) for v in (h[0],h[2],h[1])],only=int(only)))
            print('   second layer: %s -> %s'%('any body' if who is None else ', '.join(who),to))
            if 'line' in S[to]:
                M=[]; at={b:i for i,b in enumerate(sk['name'])}
                def rot(q): x,y,z,w=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
                def model(dq,dt,b):
                    R,T=np.eye(3),np.zeros(3); L=[]; i=at[b]
                    while i>=0: L.append(i); i=sk['parent'][i]
                    for i in reversed(L): q,t=rot(np.asarray(sk['quat'][i],float)),np.asarray(sk['trans'][i],float); T=T+R@(t+q@dt.get(i,np.zeros(3))); R=R@q@rot(dq.get(i,(0,0,0,1)))
                    return R,T
                R0,_=model({},{},bone)
                for a,v in S[to]['a']:
                    x=CA.load(glob.glob(D+'animations/characters/%s/animation/**/%s.cani'%(n,files[a]),recursive=True)[0].replace('\\','/')); Q,X=np.asarray(x['quat'],float),np.asarray(x['trans'],float); best=None
                    for k in range(min(10,len(Q))):
                        for b in ('fat_02_jiggle','bellySword'):
                            m=model({i:Q[k,i] for i in range(Q.shape[1])},{i:X[k,i] for i in range(Q.shape[1])},b); z=model({},{},b); way=m[1]+m[0]@np.array([0,0.5,0])-z[1]-z[0]@np.array([0,0.5,0])
                            if best is None or np.linalg.norm(way)>np.linalg.norm(best[2]): best=(k,b,way)
                    w=best[2]; print('      %3.0f deg %-16s picture %d, %s goes %.0f cm: angle %.0f, right %.2f up %.2f of it'%(v,a,best[0],best[1],100*np.linalg.norm(w),np.degrees(np.arctan2(w@(R0@g),w@(R0@h)))%360,w@(R0@h)/np.linalg.norm(h)/np.linalg.norm(w),w@(R0@g)/np.linalg.norm(w)))
        for k,L in on.items():
            for who,to in L: print('   %s: %s -> %s'%(KINDS[int(k)-1],'any body' if who is None else ', '.join(who),to or 'nothing')); assert who is None or set(who)<=have,(who,have)
        for k,s in S.items(): print('   state %-26s %s %s'%(k,s['by'] or 'one clip',s['a']))
        J[c]=dict(on=on,states=S,clips=C,rest=rest,bodies=bodies if area or any(w is not None for L in on.values() for w,_ in L) else [],**(dict(area=area) if area else {}))
    t=json.dumps(J,separators=(',',':'),ensure_ascii=False)
    if out: os.makedirs(os.path.dirname(out),exist_ok=True); open(out,'w',encoding='utf8',newline='\n').write(t); print('written',out)
    print(len(J)-1,'creatures,',round(len(t)/1e6,2),'MB')
if __name__=='__main__': main()
