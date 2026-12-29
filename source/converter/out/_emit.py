from fx2_move import *
def emit(e,fps=60,sec=3.,par_=None,cam=10.,amount=1.0,words=8,start=10.0):
    T=env(e,None); T['par']=dict(par_ or par(e)); T['u']=.5; dt=1/fps; iv=[0,0,u(1.0),0]; O=[]; T[0]=T[96]=(0,0,0); T[48]=T[144]=(0,0,0)
    for k in range(int(sec*fps)):
        now=start+.001+k*dt; flag=1 if k==0 else 0
        def pre(m):
            mats(T)(m); m.f(4,4,dt); m.u(6,196,10000); m.u(5,196,10000); m.f(4,7644,cam); m.u(5,208,flag); m.f(4,8116,amount); m.f(4,8,1.0/dt); m.f(3,8,1.0)
            for r_ in range(3): m.f(5,r_*20,1.)
            for q in(12,28,44): m.f(5,q,0)
            m.f(5,212,.5)
            for q,y in enumerate(iv): m.u(7,4*q,y); m.u(0x19,4*q,y)
            m.u(6,0,0)
        m,g=go(e,0,now,pre=pre); w=g.get('?1900',{}); iv=[w.get(4*i,iv[i]) for i in range(4)]; O.append((k*dt,[w.get(4*i) for i in range(words)],{k_:dict(v) for k_,v in g.items() if k_!='?1900'} if k<2 else None))
    return O
if __name__=='__main__':
    f=sys.argv[1]; i=int(sys.argv[2]); sec=float(sys.argv[3]) if len(sys.argv)>3 else 1.; fps=float(sys.argv[4]) if len(sys.argv)>4 else 60
    try: E=emitters(f)
    except StopIteration:
        import glob,fx2_run as RN; p=next(glob.iglob(RN.P+'**/%s.cprt'%f,recursive=True)); RN.F.append(os.path.relpath(p,RN.P)[:-5].replace('\\','/')); E=emitters(f)
    O=emit(E[i],fps,sec); print(E[i]['name'],{k:{a:(b if b<1e6 else fl(b)) for a,b in list(v.items())[:12]} for k,v in O[0][2].items()}); tot=0
    for t,w,_ in O[::max(1,len(O)//24)]: print('%.3f'%t,[('%d'%x if x is not None and x<100000 else '%.4g'%fl(x)) if x is not None else None for x in w[:4]])
