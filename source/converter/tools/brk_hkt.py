import struct,sys
class Tag:
    def __init__(s,path):
        b=open(path,'rb').read(); i=b.find(b'TAG0'); s.S={}
        def sec(o,e):
            while o+8<=e:
                f,=struct.unpack_from('>I',b,o); z=f&0x3fffffff; t=b[o+4:o+8].decode('latin1')
                if z<8: break
                s.S[t]=b[o+8:o+z]
                if not (f>>30)&1: sec(o+8,o+z)
                o+=z
        z,=struct.unpack_from('>I',b,i-4); sec(i-4,i-4+(z&0x3fffffff)); s.tail=b[i-4+(z&0x3fffffff):]; s.raw=b; s.D=s.S['DATA']
        s.ts=s.S['TST1'].split(b'\0'); s.fs=s.S['FST1'].split(b'\0'); s.types(); s.items()
    @staticmethod
    def pk(b,o):
        c=b[o]
        if c<0x80: return c,o+1
        k=c>>3
        if k<=0x17: n,m=2,0x3fff
        elif k<=0x1b: n,m=3,0x1fffff
        elif k==0x1c: n,m=4,0x7ffffff
        elif k==0x1d: n,m=5,0x7ffffffff
        else: n,m=8,0x7ffffffffffffff
        return int.from_bytes(b[o:o+n],'big')&m,o+n
    def types(s):
        b=s.S['TNA1']; n,o=s.pk(b,0); s.T=[None]
        for _ in range(n-1):
            i,o=s.pk(b,o); t,o=s.pk(b,o); P=[]
            for _ in range(t): a,o=s.pk(b,o); v,o=s.pk(b,o); P.append((s.ts[a].decode('latin1'),v))
            s.T.append(dict(name=s.ts[i].decode('latin1'),tmpl=P,parent=0,fmt=0,sub=0,size=0,members=[]))
        b=s.S['TBDY']; o=0
        while o<len(b):
            i,o=s.pk(b,o)
            if i==0: continue
            t=s.T[i]; t['parent'],o=s.pk(b,o); f,o=s.pk(b,o)
            if f&1: t['fmt'],o=s.pk(b,o)
            if f&2: t['sub'],o=s.pk(b,o)
            if f&4: t['ver'],o=s.pk(b,o)
            if f&8: t['size'],o=s.pk(b,o); t['align'],o=s.pk(b,o)
            if f&16: t['fl'],o=s.pk(b,o)
            if f&32:
                c,o=s.pk(b,o)
                for _ in range((c&0xffff)+(c>>16)):
                    a,o=s.pk(b,o); fl,o=s.pk(b,o); _,o=s.pk(b,o) if fl&0x80 else (0,o); of,o=s.pk(b,o); ty,o=s.pk(b,o); t['members'].append((s.fs[a].decode('latin1'),fl,of,ty))
            if f&64:
                c,o=s.pk(b,o)
                for _ in range(c): _,o=s.pk(b,o); _,o=s.pk(b,o)
            if f&128: _,o=s.pk(b,o)
    def items(s):
        b=s.S['ITEM']; s.I=[(a&0xffffff,a>>24,o,c) for a,o,c in struct.iter_unpack('<III',b)]
    def up(s,i,k):
        while i and not s.T[i][k]: i=s.T[i]['parent']
        return s.T[i][k] if i else 0
    def mem(s,i):
        L=[]
        while i: L=s.T[i]['members']+L; i=s.T[i]['parent']
        return L
    def val(s,ty,o,deep=0):
        f=s.up(ty,'fmt'); k=f&0x1f; D=s.D
        if k==2: n=(f>>13) or 8; z=s.up(ty,'size') or 1; return bool(int.from_bytes(D[o:o+z],'little'))
        if k==3: return struct.unpack_from('<Q',D,o)[0] and s.item(struct.unpack_from('<Q',D,o)[0],deep)
        if k==4: z=s.up(ty,'size'); return int.from_bytes(D[o:o+z],'little',signed=bool(f&0x200))
        if k==5: z=s.up(ty,'size'); return struct.unpack_from('<f',D,o)[0] if z==4 else (struct.unpack('<f',b'\0\0'+D[o:o+2])[0] if z==2 else struct.unpack_from('<d',D,o)[0])
        if k==6: i,=struct.unpack_from('<Q',D,o); return ('ref',i) if deep<=0 else (s.item(i,deep-1)[0] if i else None)
        if k==7: return {n:s.val(t,o+of,deep) for n,fl,of,t in s.mem(ty)}
        if k==8:
            if f&0x20: c=f>>8; t=s.up(ty,'sub'); z=s.up(t,'size'); return [s.val(t,o+z*j,deep) for j in range(c)]
            i,=struct.unpack_from('<Q',D,o); return s.item(i,deep) if i else []
        return ('?',k,s.T[ty]['name'])
    def item(s,i,deep=0):
        t,fl,o,c=s.I[i]; n=s.T[t]['name']
        if n=='char' : return s.D[o:o+c].split(b'\0')[0].decode('latin1')
        z=s.up(t,'size'); return [s.val(t,o+z*j,deep) for j in range(c)]
    def name(s,i): return s.T[s.I[i][0]]['name']
if __name__=='__main__':
    t=Tag(sys.argv[1]); print([ (i,t.name(i),c) for i,(x,f,o,c) in enumerate(t.I) if x][:40])
    print(len(t.tail),t.tail[:200].hex())
    def p(v,d=0,k=''):
        if isinstance(v,dict):
            print(' '*d+k+'{'); [p(x,d+2,n+': ') for n,x in v.items()]
        elif isinstance(v,list) and v and isinstance(v[0],(dict,list)):
            print(' '*d+k+'[%d]'%len(v)); [p(x,d+2,'') for x in v[:1]]
        else: print(' '*d+k+str(v)[:200])
    p(t.item(1,0)); 
    seen=set()
    for i in range(2,len(t.I)):
        if t.I[i][1]&0x10 and t.name(i) not in seen: seen.add(t.name(i)); print(i,t.name(i)); p(t.item(i,0),2)
