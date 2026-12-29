from fx2_stat import *
def cont(e,age=2.0,cam=3.0,T=None,par_=None,start=10.0):
    T=env(e,T); 
    if par_: T['par'].update({k:u(float(v)) for k,v in par_.items()})
    def step(iv,dt,now,flag):
        def pre(m):
            mats(T)(m); m.f(4,4,dt); m.u(6,196,int(start*1000)); m.u(5,196,int(start*1000)); m.f(4,7644,cam); m.u(5,208,flag)
            S=T.get('scale',(1,1,1))
            for r in range(3): m.f(5,r*20,S[r])
            m.f(5,212,.5)
            for i,x in enumerate(iv): m.u(7,4*i,x); m.u(0x19,4*i,x)
            T.get('pre',lambda m:0)(m); m.u(6,0,0)
        m,g=go(e,0,now,pre=pre); w=g.get('?1900',{}); return [w.get(4*i,iv[i]) for i in range(4)]
    v0=step([0,0,u(1.0),0],1e-6,start+.001,1); v1=step(v0,1e-4,start+age,0); v2=step(v1,1e-4,start+age,0)
    a=(fl(v2[0])-fl(v1[0])+.5)%1-.5
    if abs(a)<1e-7: a=0.0
    return [0,round(a/1e-4,2)],fl(v1[1])
if __name__=='__main__':
    import fx2_run as Rn
    for f in sys.argv[1:] or [x.split('/')[-1] for x in Rn.F]:
        for e in emitters(f):
            o=[]
            for age in(0.0,.3,1.0,2.7,5.1): 
                try: o.append((age,)+cont(e,age))
                except Exception as x: o.append((age,'ERR',str(x)[:40]))
            cams=[]
            for c in(1,3,6,12,25,50,90):
                try: cams.append((c,cont(e,2.0,cam=c)[0][1]))
                except Exception as x: cams.append((c,'ERR'))
            print(f,e['i'],e['name'],'max',struct.unpack_from('<I',e['raw'],0x18)[0],'\n    age:',[(a[0],a[1][1] if a[1]!='ERR' else a[2],a[2]) for a in o],'\n    camera distance:',cams)
