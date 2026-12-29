import re
def read(m,R='E:/DemonsSouls/source/nexus_ue/out/lvl/'):
    A=[]; a=None; st=[]
    for l in open(R+m+'.t3d',encoding='utf-16' if open(R+m+'.t3d','rb').read(2) in(b'\xff\xfe',b'\xfe\xff') else 'utf-8',errors='replace'):
        l=l.strip()
        if l.startswith('Begin Actor '): a=dict(cls=re.search(r'Class=(\S+)',l)[1].split('.')[-1],name=re.search(r'Name="?([^\s"]+)',l)[1],p={},c={}); st=[]; A.append(a)
        elif l=='End Actor': a=None
        elif a is None: continue
        elif l.startswith('Begin Object '):
            n=re.search(r'Name="([^"]+)"',l); n=n[1] if n else '?'; st.append(n); o=a['c'].setdefault(n,dict(cls='',p={})); c=re.search(r'Class=(\S+)',l)
            if c: o['cls']=c[1].split('.')[-1]
        elif l=='End Object': st and st.pop()
        elif '=' in l:
            k,v=l.split('=',1); (a['c'][st[-1]]['p'] if st else a['p'])[k]=v
    return A
def vec(s,d=(0,0,0)): 
    if not s: return d
    return tuple(float(x) for x in re.findall(r'=(-?[\d.eE+-]+)',s))
