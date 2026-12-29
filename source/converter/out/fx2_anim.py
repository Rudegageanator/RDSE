import sys,re,collections,struct,json; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); sys.argv=sys.argv or ['x']
import snd_build as SB
A=re.compile(rb'\$/[\w/*\$.-]+\.(?:cgpr|cprt|cesm|cmat|cgmt)')
def read(w,i,o):
    h,a,p,e=w.o[i]; x=w.b[a:e]
    if h=='197bd3ae': o.setdefault('msg',[]).extend((v,i) for v in [SB.st(z) for z in SB.props(w.b[SB.vi(w.b,p+4)[1]:e]).values()] if v)
    elif h=='dbd1e059':
        g=lambda k:struct.unpack_from('<i',x,x.find(bytes.fromhex(k))+5)[0] if x.find(bytes.fromhex(k))>=0 else None
        if g('b1e2809f') is not None: o['assets'].append(('id:%d'%g('b1e2809f'),'dummy %s slot %s'%(g('199c4055'),g('46729c96')),i))
    else:
        bo=[x[m.end():m.end()+m[1][0]].decode('latin1') for m in re.finditer(rb'\xf4\xea\x7e\x49.(.)',x,re.S)]
        z=[(m[0].decode(),bo[0] if bo else '',i) for m in A.finditer(x) if not m[0].endswith(b'.cgmt')]
        if z: o['assets']+=z
        elif bo: o['assets'].append(('(bone)',bo[0],i))
        l=re.search(rb'\x8b\x7a\x3b\xfd',x)
        if l: o['assets'].append(('(light)',i,i))
def events(n):
    import caws_events; return caws_events.events(n)
def events_old(n):
    w=SB.Caws(n); R={}; cur=None
    for i,(h,a,p,e) in enumerate(w.o):
        t,d=w.ob(i)
        if h=='17f07717' or h=='38cd910d': pass
        elif cur is not None:
            read(w,i,R[cur]); R[cur].setdefault('kids',[]).append(i)
        if h in('17f07717','38cd910d'): cur=None
        if t in('f82bbca4','7e885b05'): cur=i; R[i]=dict(name=SB.st(d.get('1cb7c72f',b'')) or '',assets=[])

    M={}; K=collections.defaultdict(list); bad=collections.Counter()
    for g,f in w.G.items(): K[f].append(g)
    for i in range(len(w.o)):
        t,d=w.ob(i)
        if t!='94f3662a': continue
        r=collections.defaultdict(list)
        for h,g in w.ref[i]: r[h].append(w.G.get(g))
        cl=[x for x in r['bd96a5a8'] if x is not None]
        if not cl: continue
        _,c=w.ob(cl[0]); m=re.search(rb'([a-z0-9_]+)\.cani',c.get('726eaa19',b'')); k_=m[1].decode() if m else '?'; nm=SB.st(c.get('0673e00f',b'')) or ''
        for x in r['bdb6a3ab']:
            if x is None: continue
            _,q=w.ob(x); tm=struct.unpack('<f',q['04e4e4df'])[0] if '04e4e4df' in q and len(q['04e4e4df'])==4 else 0.
            oth={h:(struct.unpack('<f',v)[0] if len(v)==4 else v[:24].hex()) for h,v in q.items() if h!='04e4e4df'}
            for h,g in w.ref[x]:
                f=w.G.get(g)
                if h=='d71b3a34' and f in R:
                    q=R[f]; src='own'; y=x+1; o=dict(assets=[],msg=[],track=SB.st(d.get('0673e00f',b'')) or '')
                    while y<len(w.o) and w.o[y][0] not in('17f07717','38cd910d'): read(w,y,o); y+=1
                    if not o['assets'] and not o['msg']: o['assets'],o['msg'],src=q['assets'],q.get('msg',[]),'shared'+('' if len(K[f])<2 else ' by %d'%len(K[f]))
                    oth['src']=src; oth['track']=o['track']
                    if o['msg']: oth['msg']=[z[0] for z in o['msg']]
                    M.setdefault((k_,nm),[]).append((round(tm,4),q['name'],[z[:2] for z in o['assets']],oth))
    for v in M.values(): v.sort(key=lambda z:z[0])
    if bad: print('not matched 1:1',len(bad),bad.most_common(6))
    return w,R,M
if __name__=='__main__':
    w,R,M=events(sys.argv[1]); rx=sys.argv[2] if len(sys.argv)>2 else '.'
    for k,v in sorted(M.items()):
        o=[(t,n,[(a.split('/')[-1],b) for a,b in s],x if len(sys.argv)>3 else '') for t,n,s,x in v if (s or len(sys.argv)>3) and re.search(rx,k[0]+' '+k[1]+' '+n+' '+str(s))]
        if o: print(k,o)
