from fx2_core import *
def prt(P): return {o:round(fl(v),4) if o!=28 else v for o,v in sorted(P.items())}
def part(g): 
    return next((x for k,x in g.items() if x.get(28) and 32 in x and 112 not in x),None)
def mats(T={}):
    S=T.get('scale',(1,1,1))
    def pre(m):
        for b in(0,48,96,144):
            for r in range(3):
                for c in range(4): m.f(6,b+16*r+4*c,((1.0/S[c] if b in(48,144) and S[c] else S[c]) if r==c else 0.0) if c<3 else T.get(b,(0,0,0))[r])
        if 'R' in T:
            for b in(0,48,96,144):
                for r in range(3):
                    for c in range(3): m.f(6,b+16*r+4*c,(T['R'][c][r]/S[r] if b in(48,144) else T['R'][r][c]*S[c]))
        m.f(6,212,T.get('u',1.0)); m.u(6,196,T.get('start',5000))
        for k,x in T.get('par',{}).items(): m.u(6,220+k,x); m.u(5,220+k,x)
        cz=T.get('cam',3.0)
        if 'cam' in T: m.f(4,7644,cz)
        for b,z in((7648,-cz),(7744,-cz)):
            for r in range(3):
                for c in range(4): m.f(4,b+16*r+4*c,z if (r,c)==(2,3) else (T['CR'][r][c] if c<3 else 0.0) if 'CR' in T else 1.0 if r==c else 0.0)
        if 'CR' in T:
            for r in range(3):
                for c in range(3): m.f(4,7600+16*r+4*c,T['CR'][c][r])
                m.f(4,7612+16*r,cz*T['CR'][2][r])
        m.f(4,8080,1.0264); m.f(4,8084,0.57735)
        if 'dt' in T: m.f(4,4,T['dt'])
    return pre
if __name__=='__main__':
  for i in(0,1):
    e=emitters('soul_collection')[i]; print('##',i)
    for n,T in [('id',{}),('0',{0:(10,0,0)}),('48',{48:(10,0,0)}),('96',{96:(10,0,0)}),('144',{144:(10,0,0)}),('u0',{'u':0.0}),('u.5',{'u':0.5}),('u2',{'u':2.0}),('start',{'start':9900})]:
        m,g=go(e,1,10.0,pre=mats(T)); P=part(g); print(n,P and prt(P)); q=quad(g); print('     ',q)
