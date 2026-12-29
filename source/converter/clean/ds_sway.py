import sys,os,re,glob
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; WO='E:/DemonsSouls/data/other/scripts/worlds/'; AN='E:/DemonsSouls/data/animations/'; OT='E:/DemonsSouls/data/other/'
for q in(R+'tools',R+'clean'):
    if q not in sys.path: sys.path.append(q)
import brk_props as BP
SENSOR,ENTER,MOVE=0xae8061e6,0x97b23ad7,0xcb0f01df
f6=lambda v:' '.join('%.6g'%x for x in v)
def place(x):
    t,s=BP.xform(x); u=lambda a:(a[0],a[2],a[1]); return [100*q for q in u(t[9:12])],u(t[0:3]),u(t[6:9]),u(t[3:6]),s
def clips(model):
    import cani,char_skel as CS,numpy as np
    d,n=model; b=open(OT+d+'_cmn/'+n+'.caws','rb').read(); sk=CS.load(AN+d+'_cmn/'+n+'.cskl'); N=[str(q) for q in sk['name']]; O=[]
    for m in re.finditer(rb'(Shake\d+)[^$]{1,24}(\$/[ -~]*?\.cani)',b):
        c=cani.load(AN+m[2].decode()[2:].replace('/****/','/_cmn/')); q,t=np.nan_to_num(c['quat']),100*np.nan_to_num(c['trans']); q=np.where((q*q).sum(-1,keepdims=True)<.5,np.array([0,0,0,1.]),q); K=list(range(0,c['n'],2))
        K+=[c['n']-1]*(K[-1]!=c['n']-1); O.append('C %s %d %g'%(m[1].decode().lower(),len(K),c['fps']/2))
        for k,w in enumerate(N):
            a=np.degrees(2*np.arccos(np.clip(np.abs(q[:,k,3]),0,1))).max(); r=np.linalg.norm(t[:,k],axis=-1).max()
            if a>.02 or r>.02: O.append('b %s %s'%(re.sub(r'\s','_',w),f6(x for f in K for x in(-q[f,k,0],-q[f,k,2],-q[f,k,1],q[f,k,3],t[f,k,0],t[f,k,2],t[f,k,1]))))
    return O
def world(w,level):
    O=[]; M=set()
    for p in sorted(glob.glob(WO+level+'/*/_cmn/*.cgpr')):
        if p.endswith('_low.cgpr') or b'BoxShake' not in open(p,'rb').read(): continue
        T=BP.tree(p); G={}
        for x in T:
            G[x.g]=x
            for c in x.c: G[c.g]=x
        for x in T:
            for c in x.c:
                if c.cls!=SENSOR: continue
                for part,ev,g,m,pay in c.links():
                    k=re.search(rb'shake\d+',pay or b''); t=G.get(g)
                    if part or not k or t is None: continue
                    P,X,Y,Z,s=place(x); B=place(t)[0]; O.append('P %s %s %s %s %s %s %s'%(k[0].decode(),f6(B),f6(P),f6(X),f6(Y),f6(Z),f6([50*s[0],50*s[2],50*s[1]])))
                    for y in t.c: M|={(q[1].decode(),q[2].decode()) for q in re.finditer(rb'\$/([\w/]+?/)\*\*\*\*/(\w+)\.caws',y.b[y.o:y.e])}
    C=[l for m in sorted(M) for l in('M '+m[1],*clips(m))]; assert len(O)>40 and sum(c[0]=='C' for c in C)>20,(w,len(O),len(C))
    with open(D+'sway_%s.txt'%w,'w',encoding='ascii',newline='\n') as h: h.write('\n'.join(C+O)+'\n')
    print(w,len(M),'bridges,',len(O),'places to step on,',sum(c[0]=='C' for c in C),'movements')
if __name__=='__main__': world('Valley','m05_00_00_00')
