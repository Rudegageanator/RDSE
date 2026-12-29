import re,struct,os,collections,cgpr,scene
I12=scene.I12
def path(r):
    p=scene.W+r+'/_cmn/'+r+'.cgpr'; return p if os.path.exists(p) else scene.W+'_cmn/'+r+'.cgpr'
def room(r):
    b=open(path(r),'rb').read(); c,E,o=cgpr.entities(b); out=[]
    for name,fl,ix,par in E:
        ms=[c[i] for i in ix if c[i][0]=='fae88582']
        if not ms: continue
        t,s=None,(1,1,1)
        for i in ix:
            h,p,z=c[i]
            if h=='c1a69458':
                q=b[p:p+z]; k=q.find(scene.T); j=q.find(scene.S)
                if k>=0: t=struct.unpack_from('<12f',q,k+5)
                if j>=0: s=struct.unpack_from('<3f',q,j+5)
        for h,p,z in ms:
            m=re.search(rb'\$/[ -~]*?\.cmdl',b[p:p+z]); out.append((m.group(0).decode() if m else None,t,s,r,name,fl,E[par][0] if par>=0 else ''))
    return out
