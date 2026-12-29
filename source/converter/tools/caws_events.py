import sys,os,re,struct,collections,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import snd_build as SB
A=re.compile(rb'\$/[\w/*\$.-]+\.(?:cgpr|cprt|cesm|cmat|cgmt)')
def nodes(w):
    b=w.b; t=w.o[-1][3]; n=struct.unpack_from('<I',b,t+20)[0]; o=t+24; N={}; I={}
    for _ in range(n):
        g=b[o:o+16]; m=struct.unpack_from('<I',b,o+21)[0]; o+=25; q=[]
        for _ in range(m): q.append((b[o:o+16],struct.unpack_from('<I',b,o+16)[0])); o+=20
        if q: N[q[0][0]]=[x for _,x in q]
        for h,x in q: I[h]=x
    assert b[o:o+4]==b'PSWA','table end %r'%b[o:o+4]
    return N,I
def read(w,i,o):
    h,a,p,e=w.o[i]; x=w.b[a:e]
    if h=='197bd3ae': o['msg']+=[v for v in [SB.st(z) for z in SB.props(w.b[SB.vi(w.b,p+4)[1]:e]).values()] if v]
    elif h=='dbd1e059':
        g=lambda k:struct.unpack_from('<i',x,x.find(bytes.fromhex(k))+5)[0] if x.find(bytes.fromhex(k))>=0 else None
        if g('b1e2809f') is not None: o['assets'].append(('id:%d'%g('b1e2809f'),'dummy %s slot %s'%(g('199c4055'),g('46729c96'))))
    else:
        bo=[x[m.end():m.end()+m[1][0]].decode('latin1') for m in re.finditer(rb'\xf4\xea\x7e\x49.(.)',x,re.S)]
        z=[(m[0].decode(),bo[0] if bo else '') for m in A.finditer(x) if not m[0].endswith(b'.cgmt')]
        if z: o['assets']+=z
        elif bo: o['assets'].append(('(bone)',bo[0]))
        if b'\x8b\x7a\x3b\xfd' in x: o['assets'].append(('(light)',i))
def events(n):
    w=SB.Caws(n); N,I=nodes(w); M={}; f=lambda v:struct.unpack('<f',v)[0]
    for i in range(len(w.o)):
        t,d=w.ob(i)
        if t!='94f3662a': continue
        r=collections.defaultdict(list)
        for h,g in w.ref[i]: r[h].append(g)
        cl=[I[g] for g in r['bd96a5a8'] if g in I]
        if not cl: continue
        _,c=w.ob(cl[0]); m=re.search(rb'([a-z0-9_]+)\.cani',c.get('726eaa19',b'')); k=m[1].decode() if m else '?'; nm=SB.st(c.get('0673e00f',b'')) or ''; track=SB.st(d.get('0673e00f',b'')) or ''
        for g in r['bdb6a3ab']:
            x=I.get(g)
            if x is None: continue
            _,q=w.ob(x); tm=f(q['04e4e4df']) if len(q.get('04e4e4df',b''))==4 else 0.; oth={h:(f(v) if len(v)==4 else v[:24].hex()) for h,v in q.items() if h!='04e4e4df'}
            for h,g2 in w.ref[x]:
                if h!='d71b3a34' or g2 not in N: continue
                L=N[g2]; o=dict(assets=[],msg=[]); en=SB.st(w.ob(L[0])[1].get('1cb7c72f',b'')) or ''
                for y in L[1:]: read(w,y,o)
                z=dict(oth,src='own',track=track,objects=L[1:],event=L[0])
                if o['msg']: z['msg']=o['msg']
                M.setdefault((k,nm),[]).append((round(tm,4),en,o['assets'],z))
    for v in M.values(): v.sort(key=lambda z:z[0])
    return w,{},M
if __name__=='__main__':
    L=sys.argv[1:] or sorted(os.path.basename(os.path.dirname(os.path.dirname(p))) for p in glob.glob(SB.D+'other/characters/*/_cmn/*.caws') if os.path.getsize(p)<4e6 and os.path.basename(p)[:-5]==os.path.basename(os.path.dirname(os.path.dirname(p))))
    for n in L:
        try: w,_,M=events(n); print('%-28s %5d events in %4d clips; %d with effects, %d with messages'%(n,sum(map(len,M.values())),len(M),sum(bool(e[2]) for v in M.values() for e in v),sum('msg' in e[3] for v in M.values() for e in v)))
        except Exception as e: print(n,'FAILED',repr(e)[:140])
