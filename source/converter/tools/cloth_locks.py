import re,struct,glob
R='E:/DemonsSouls/data/other/scripts/cp11/'; D0,D1=2.0,45.0
SUB=struct.pack('<I',0xb28443ab); TAG={k:struct.pack('<I',v) for k,v in dict(file=0x9125d206,master=0x7b112574,lt=0xdb966a67,lr=0x74f112c8,fade=0x686df958,d0=0x24e6fe7f,d1=0x5255c7e1).items()}
def var(b,p):
    v=s=0
    while 1:
        c=b[p]; p+=1; v|=(c&127)<<s; s+=7
        if c<128: return v,p
def field(x,k):
    i=x.find(TAG[k])
    if i<0: return None
    n,p=var(x,i+4); return x[p:p+n]
def text(v):
    if not v: return None
    n,p=var(v,0); return v[p:p+n].decode('latin1') or None
def names(v):
    if not v or len(v)<2: return []
    n=struct.unpack_from('<H',v)[0]; p=2; o=[]
    for _ in range(n): k,p=var(v,p); o.append(v[p:p+k].decode('latin1')); p+=k
    return o
def number(v): return struct.unpack_from('<f',v)[0] if v and len(v)>=4 else None
def scan(path):
    b=open(path,'rb').read()
    for m in re.finditer(re.escape(SUB),b):
        try: n,p=var(b,m.end())
        except IndexError: continue
        if not 40<=n<=20000: continue
        x=b[p:p+n]; f=text(field(x,'file'))
        if not f or not f.endswith('.chkt'): continue
        yield f.split('/')[-1],dict(master=text(field(x,'master')),lt=names(field(x,'lt')),lr=names(field(x,'lr')),fade=text(field(x,'fade')),d0=number(field(x,'d0')),d1=number(field(x,'d1')))
def table():
    T={}
    for g in ('characters','parts','objects','weapons','entities'):
        for p in glob.glob(R+g+'/**/*.cgpr',recursive=True):
            for f,c in scan(p):
                t=T.setdefault(f,{})
                for k in ('master','fade'):
                    if c[k]: t[k]=c[k]
                for k in ('lt','lr'):
                    for n in c[k]:
                        if n not in t.setdefault(k,[]): t[k].append(n)
                for k in ('d0','d1'):
                    if c[k] is not None: t[k]=max(t.get(k,0),c[k])
    return T
if __name__=='__main__':
    T=table(); print(len(T),'cloth files'); [print(f,T[f]) for f in sorted(T) if len(T[f])>1]
