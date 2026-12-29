import sys,os,glob,json,struct,re
import numpy as np
from PIL import Image
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; G=R+'export_light/gobo/'
want=set()
for f in glob.glob(D+'look_*.txt'):
    for l in open(f,encoding='utf8'):
        if l.startswith('L '):
            a=l.split()
            if len(a)>=31 and a[24]!='-': want.add(a[24])
for k,f in json.load(open(D+'film.json',encoding='utf8')).items():
    for r in f.get('lamp') or []:
        a=r[2].split()
        if len(a)>=31 and a[24]!='-': want.add(a[24])
for e in json.load(open(D+'bshadow.json',encoding='utf8'))['lamps']:
    if e.get('gobo'): want.add(e['gobo'])
out=b''; n=0; miss=[]; col=[]
for w in sorted(want):
    p=G+w+'.png'
    if not os.path.exists(p): miss.append(w); continue
    a=np.asarray(Image.open(p).convert('RGB')).astype(np.float64)/255; a=np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
    m=a.reshape(-1,3).mean(0)
    if m.max()>0 and (m.max()-m.min())/m.max()>.08: col.append((w,[round(x,3) for x in m]))
    y=a@np.array([.2126,.7152,.0722]); h,v=y.shape; assert h%64==0 and v%64==0,(w,y.shape)
    y=y.reshape(64,h//64,64,v//64).mean((1,3)); b=w.encode(); rec=struct.pack('<B',len(b))+b
    while True:
        rec+=np.clip(np.round(y*65535),0,65535).astype('<u2').tobytes()
        if y.shape[0]==1: break
        y=(y[0::2,0::2]+y[1::2,0::2]+y[0::2,1::2]+y[1::2,1::2])/4
    out+=rec; n+=1; print('%-46s mean %.3f'%(w,y[0,0]))
o=(D if '--live' in sys.argv else R+'out/next/main/src/Content/Ds/Data/')+'gobo.bin'
open(o,'wb').write(b'DSGL'+struct.pack('<I',n)+out); print(n,'gobos',os.path.getsize(o),'bytes; missing',miss,'; coloured',col)
