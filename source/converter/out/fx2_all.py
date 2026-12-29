from fx2_one import *
import math,json,sys
fl=lambda x:struct.unpack('<f',struct.pack('<I',x&0xffffffff))[0]; u=lambda x:struct.unpack('<I',struct.pack('<f',x))[0]
GRID={'loot_core_v5_nocore_8x8_pfx':(8,8),'fire_small01_blue_4x4_v2_pfx':(4,4),'loot_trail_glow_v5_2x2_01_pfx':(2,2),'loot_trail_glow_v5_2x2_02_pfx':(2,2),'loot_trail_tail_v5_1x8_01_pfx':(1,8)}
CAM=(0,0,3.0)
def base(m,e,n=1,evel=None):
    c,r=GRID.get(e['tex'][0][:-5],(1,1)) if e['tex'] else (1,1)
    m.u(2,0,0); m.u(4,8096,1000); m.u(4,8108,u(1.0)); m.vs(4,8144,10); m.f(10,0,c*1.0); m.f(10,4,r*1.0); m.f(10,8,1/c); m.f(10,12,1/r); m.f(10,64,0.0); m.f(10,68,1.0)
    for o,v in zip((7600,7604,7608,7612,7616,7620,7624,7628,7632,7636,7640,7644),(1,0,0,0, 0,1,0,0, 0,0,1,0)): pass
    for o,v in ((7608,0),(7624,0),(7640,1.0),(7612,CAM[0]),(7628,CAM[1]),(7644,CAM[2]),(7600,1.0),(7620,1.0)): m.f(4,o,v)
    for k in range(0,16): m.f(4,48+4*k,0.0); m.f(4,112+4*k,0.0)
    m.f(4,108,1.0); m.f(4,96,0.0); m.f(4,124,1.0); m.f(4,140,1.0); m.f(4,60,1); m.f(4,76,1); m.f(4,92,1)
    m.u(4,0,m.now); m.u(3,0,1); m.u(3,16,0); m.u(3,20,1000)
def go(e,stage,now,part=None,eage=None,rnd=None,pre=None,parent=None):
    m=setup(e,now=now); m.now=int(round(now*1000)); base(m,e); m.u(4,0,m.now); m.u(6,196,(getattr(go,"start",5000)))
    for o,v in (part or {}).items(): m.u(8 if stage==2 else 25,o,v)
    if rnd is not None: rnd(m)
    if pre: pre(m)
    m.st={}; s=[0]*256; s[1]=1<<8; v=[0]*256; prog(e['prog']+'_%d'%stage)['run'](s,v,m.LD,m.ST,lambda q:[.5]*4,{},m.AT); g={}
    for (k,o),x in m.st.items(): g.setdefault(k,{})[o]=x
    return m,g
def quad(g):
    q=next((x for x in g.values() if 124 in x or 112 in x),None)
    if not q: return None
    f=lambda o:fl(q.get(o,0)); L=lambda o:math.sqrt(sum(f(o+4*i)**2 for i in range(3)))
    return dict(pos=[round(f(i),4) for i in(0,4,8)],rgb=[round(f(16+i),2) for i in(0,4,8)],a=round(f(28),4),hx=round(L(32),4),hy=round(L(48),4),rot=round(math.degrees(math.atan2(f(36),f(32))),1),uv=[round(f(o),4) for o in(64,68,72,76,80,84,112)])
if 0:
    for f in('loot_core_blue_v5','loot_souls_yellow_v5','loot_souls_blue_v5'):
        for e in emitters(f):
            print('=====',f,e['i'],e['name'],e['prog'],e['tex']); c=[struct.unpack_from('<f',e['raw'],0x40+4*k)[0] for k in range(struct.unpack_from('<I',e['raw'],0)[0]//4)]
            print('  cb',{4*k:round(x,4) if abs(x)<1e7 and (abs(x)>1e-6 or x==0) else '#' for k,x in enumerate(c) if x!=0})
            try:
                m,g=go(e,1,10.0); print('  spawn writes',{k:{o:round(fl(x),4) if abs(fl(x))>1e-20 else x for o,x in q.items()} for k,q in g.items()}); print('  spawn other reads',[k for k in m.log if k[0] not in('CB','CTX','USR','LIST') and not(k[0]=='FRM' and k[1]<8092)][:30])
            except Exception as x: print('  ERR',type(x).__name__,x)
