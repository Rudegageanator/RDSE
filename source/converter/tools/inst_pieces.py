import sys,os,re,struct,collections,json,glob; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
import cgpr
W='E:/DemonsSouls/data/other/scripts/worlds/'; T=bytes.fromhex('bbab82ad30'); S=bytes.fromhex('118e52280c'); VAL='2196abb4'
def value(q):
    o=4; n,o=cgpr.varint(q,o); assert struct.unpack_from('<H',q,o)[0]==1 or True; k=q.find(bytes.fromhex('b2315805'),o,o+12)
    if k<0: return None
    n,o=cgpr.varint(q,k+4); e=o+n; c=struct.unpack_from('<H',q,o)[0]; o+=2
    for _ in range(c):
        h=q[o:o+4].hex(); n,o=cgpr.varint(q,o+4)
        if h==VAL: return struct.unpack_from('<4f',q,o)
        o+=n
    return None
def pieces(p):
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b); out=[]
    for name,fl,ix,par in E:
        ms=[c[i] for i in ix if c[i][0]=='fae88582']
        if not ms: continue
        t,s=(1,0,0,0,1,0,0,0,1,0,0,0),(1,1,1)
        for i in ix:
            h,p2,z=c[i]
            if h=='c1a69458':
                q=b[p2:p2+z]; k=q.find(T); j=q.find(S)
                if k>=0: t=struct.unpack_from('<12f',q,k+5)
                if j>=0: s=struct.unpack_from('<3f',q,j+5)
        for h,p2,z in ms:
            q=b[p2:p2+z]; m=re.search(rb'\$/[ -~]*?\.cmdl',q); out.append((m.group(0).decode() if m else '',t,s,name,value(q)))
    return out
key=lambda r,n,t: (r,n,tuple(round(float(x),2)+0.0 for x in t))
if __name__=='__main__':
    files={os.path.basename(f)[:-5]:f for f in glob.glob(W+'*/**/*.cgpr',recursive=True)}; print('room files',len(files)); memo={}; OUT={}; bad=collections.Counter()
    for f in sorted(glob.glob(R+'export*/scene.json'))+[R+'export_void/tut/m08_02/scene.json']:
        ex=os.path.dirname(f.replace('\\','/'))[len(R):]; I=json.load(open(f,encoding='utf8')).get('inst',[]); got={}; no=collections.Counter(); z=collections.Counter()
        for r in dict.fromkeys(i['r'] for i in I):
            if r not in files: no['no room file '+r]+=1; continue
            d=collections.defaultdict(list)
            try:
                for m,t,s,n,v in pieces(files[r]): d[key('',n,t)].append((os.path.basename(m)[:-5],v))
            except Exception as x: no['unreadable '+r+repr(x)[:60]]+=1; continue
            memo[r]=d
        for j,i in enumerate(I):
            d=memo.get(i['r'])
            if d is None: no['room']+=1; continue
            L=d.get(key('',i['n'],i['t']),[]) if 'n' in i else []
            if not L:
                L=[x for k,v in d.items() if k[2]==key('','',i['t'])[2] for x in v]
            L=[x for x in L if x[0]==i['m'] or re.sub(r'_[0-9a-f]{8}$','',x[0])==re.sub(r'_[0-9a-f]{8}$','',i['m']) or i['m'].startswith(x[0])] or L
            if not L: no['piece not found']+=1; continue
            vs={x[1] for x in L}
            if len(vs)>1: no['two values for one piece']+=1
            v=L[0][1]
            if v is None: z['own none = 1']+=1
            else: got[j]=[round(x,6) for x in v]; z['zero' if not any(v) else 'other']+=1
        OUT[ex]=got; print(ex,len(I),dict(z),dict(no))
    json.dump(OUT,open(R+'out/inst_pieces.json','w'))
