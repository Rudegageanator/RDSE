import sys,os,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd,tae,R
def events(b):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); o={}
    for k,p in tae(b).items():
        n=u('I',p)[0]; e=u('Q',p+16)[0]; ev=[]
        for i in range(n):
            a,c,d=u('QQQ',e+i*32); ty,q=u('QQ',d); ev.append((u('f',a)[0],u('f',c)[0],ty,u('i',q)[0] if q+4<=len(b) else 0))
        o[k]=ev
    return o
def main(out):
    L=[]
    for c in sorted(os.listdir(R)):
        F=[R+c+'/'+x for x in sorted(os.listdir(R+c)) if x.endswith('.anibnd')] if c=='c0000' else [R+'%s/%s.anibnd'%(c,c)]
        if not c.startswith('c') or not os.path.exists(F[0]): continue
        for n,b in sorted({n:b for f in F for n,b in bnd(f).items()}.items()):
            if not n.endswith('.tae'): continue
            if not n.isascii(): print('left out (name not plain letters):',ascii(n),'in',c); continue
            for k,ev in sorted(events(b).items()):
                w=[(s,e) for s,e,ty,a in ev if ty==0 and a==23]
                if w: L.append('%s %d %.3f %.3f'%(n[:-4],k,min(x[0] for x in w),max(x[1] for x in w)))
    os.makedirs(os.path.dirname(out),exist_ok=True); open(out,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'clips of',len({x.split()[0] for x in L}),'creatures ->',out)
if __name__=='__main__': main(sys.argv[1] if len(sys.argv)>1 else 'E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/aiwin.txt')
