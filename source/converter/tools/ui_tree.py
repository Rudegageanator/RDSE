import cgpr,re,struct,sys,json
D='E:/DemonsSouls/data/other/ui/scripts/_cmn/'
def rec(d,o=0):
    t=d[o:o+4].hex(); z,p=cgpr.varint(d,o+4); n=struct.unpack_from('<H',d,p)[0]; q=p+2; F=[]
    for _ in range(n):
        h=d[q:q+4].hex(); l,r=cgpr.varint(d,q+4)
        if r+l>len(d): break
        F.append((h,d[r:r+l])); q=r+l
    return t,F,q
def val(v):
    if len(v)==4:
        f=struct.unpack('<f',v)[0]; i=struct.unpack('<i',v)[0]
        return round(f,3) if 1e-4<abs(f)<1e6 else i if abs(i)<1e6 else v.hex()
    if len(v)==1: return bool(v[0])
    s=[m.group().decode() for m in re.finditer(rb'[ -~]{5,}',v)]
    if s: return s[:6]
    if len(v)%4==0 and len(v)<=64: return [val(v[i:i+4]) for i in range(0,len(v),4)]
    return v.hex()[:60]
def load(n):
    b=open(D+n+'.cgpr','rb').read(); c,e,o=cgpr.entities(b); T=[]
    for nm,fl,ix,par in e:
        C=[]
        for j in ix:
            if j>=len(c): continue
            H,p,z=c[j]
            try: t,F,_=rec(b[p:p+z]); C.append((H,t,F))
            except Exception: C.append((H,'?',[]))
        T.append(dict(name=nm,flags=fl,par=par,comps=C))
    return T
def show(n,pat=None,out=sys.stdout,skip=('0bfd6155',)):
    T=load(n); dep=[]
    for i,t in enumerate(T): dep.append(0 if t['par']<0 else dep[t['par']]+1)
    for i,t in enumerate(T):
        if pat:
            r=i
            while T[r]['par']>=0: r=T[r]['par']
            if not re.search(pat,T[r]['name']): continue
        print('  '*dep[i]+'%d "%s"'%(i,t['name']),file=out)
        for H,ty,F in t['comps']:
            if H in skip: continue
            if H=='c1a69458':
                m=[x for h,x in F if len(x)>=48]
                if m:
                    v=struct.unpack('<12f',m[0][:48]); 
                    if v!=(1,0,0,0,1,0,0,0,1,0,0,0) : print('  '*dep[i]+'   XF',[round(x,3) for x in v],file=out)
                continue
            print('  '*dep[i]+'   %s %s '%(('BOX' if H=='fbb2f37b' else H),ty)+'; '.join('%s=%s'%(h,str(val(x))[:170]) for h,x in F),file=out)
if __name__=='__main__': show(sys.argv[1],sys.argv[2] if len(sys.argv)>2 else None)
