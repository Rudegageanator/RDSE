import sys; sys.argv=['x']
from fx2_game import *
A=json.load(open(OUT+'axes.json')); J=json.load(open(OUTF))['effects']
for f,x in A.items():
    for e in emitters(f):
        o=x.get(e['name'])
        if not o or o['mode']!='ribbon': continue
        static(e); env(e); T={'u':.5,'start':5000,'par':par(e),'scale':(1.,1.,1.),'burst_index':-1,'cam':6.}
        m,g=spawn(e,20.,T,seed=1,idx=0); P0=pstate(g); L=fl(P0[32]); _,t=track(e,20.,T,seed=1,idx=0,dt=L/40,maxs=L*.99)
        o['ribbon']=[[round(y[0]/L,3),round(100*y[2]['ax'][0],2),round(y[2]['op'],3)] for y in t if y[2]]; print(f,len(o['ribbon']))
for f,x in J.items():
    for n,o in x['emitters'].items():
        if 'ripple' in n and (o.get('faces_camera') is None or o['faces_camera']<.5) and n not in A.get(f,{}): A.setdefault(f,{})[n]=dict(mode='plane',axis=[0,1,0],x=[1,0,0],local=False,fades=False,spins=False,by_kin='like the other ripples')
json.dump(A,open(OUT+'axes.json','w'),indent=1)
