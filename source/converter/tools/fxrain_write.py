import json,os,sys,shutil,time
from PIL import Image
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; X=R+'export_fx2/'; T=R+'out/fxmiss/tex/'; os.makedirs(T,exist_ok=True)
def im(n,s=1024): return np.asarray(Image.open(X+n+'.png').convert('RGBA').resize((s,s)),np.float32)/255
def save(n,a): Image.fromarray((np.clip(a,0,1)*255+.5).astype('uint8'),'RGBA').save(T+n+'.png')
def lin(a): return np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
def srgb(a): return np.where(a<=.0031308,a*12.92,1.055*np.clip(a,0,None)**(1/2.4)-.055)
L=im('raindrop_lighting_2x2_v01_pfx'); S=im('rain_drops_2x2_detail_pfx'); cells=[L[:512,:512],L[:512,512:],L[512:,:512]]
o=S.copy()
for k,(y,x) in enumerate(((0,0),(0,512),(512,0),(512,512))): o[y:y+512,x:x+512,:3]=srgb(lin(S[y:y+512,x:x+512,:3])*lin(cells[k%3][...,:3]))
GAIN=1/float(lin(o[...,:3]).max()); o[...,:3]=srgb(lin(o[...,:3])*GAIN); print('drop picture x %.3f, taken out of the opacity again'%GAIN); save('rain_drop_lit_2x2_pfx',o)
a=im('mist01_2x2_pfx',2048); t=im('rain_tile01_pfx',1024); t=np.tile(t,(2,2,1)); b=np.dstack([srgb(lin(a[...,:3])*lin(t[...,:3])),a[...,3]*t[...,3]]); save('rain_sheet_2x2_pfx',b)
a=im('dustmote_camera01_pfx',512); t=np.tile(im('dustmote_pfx',512),(1,1,1)); save('rain_mote_2x2_pfx',np.dstack([srgb(lin(a[...,:3])*lin(t[...,:3])),a[...,3]*t[...,3]]))
PIC={'splat_05_a_4x4_pfx.png':'splat_05_a_4x4_pfx','dustmote_camera01_pfx.png':'rain_mote_2x2_pfx','raindrop_lighting_2x2_v01_pfx.png':'rain_drop_lit_2x2_pfx','mist01_2x2_pfx.png':'rain_sheet_2x2_pfx'}
RATE={}
PART={'camera_rain_level1':('Storms',['Storms41']),'camera_rain_level2':('Storms',['Storms42']),'camera_rain_level3':('Storms',['Storms43']),'camera_rain_valley':('Valley',['Valley51','Valley52'])}
import re
SOFT=lambda v:1e4/v if v else 0
out={'Storms':[],'Valley':[]}; n={}; OVER={}
for r in json.load(open(R+'out/fxmiss/rain.json')):
    f=r['effect']; 
    if f not in RATE: continue
    i=n.get(f,0); n[f]=i+1
    if r['name'] in('focused_rain_parent','focused_drops') or not r.get('curves'): continue
    kind=2 if r['name'].startswith('focused rain') else 1 if 'splash' in r['name'] else 0; C=[c for c in r['curves'] if c['w'] and c['op']]; m=min(C,key=lambda c:abs(c['t']-.5))
    lit=1 if r['lit'][0] in(2,3) else 0; add=(m['add'] or [0]*7)[3]; l=r['life']; mo=m['op'][3] or 1
    d1=max(1,r['depth'][-1]); full=min((10,20,30),key=lambda q:abs(q-d1)); lo={10:2,20:2,30:8}[full]; hx=full*1.0264*2/3*100; hy=full*.57735*2/3*100
    nf=re.search(r'depth_m\*([\d.e-]+) \+ (-?[\d.e-]+)',r.get('near_fade') or ''); na,nb=(nf[1],nf[2]) if nf else (0,1)
    fall=-r['v0'][1][3]*100 if kind==0 else 0; sm=m['w'][3]; s0,s1=(m['w'][0]/sm,m['w'][-1]/sm) if kind else (1,1)
    keys=[]; g=GAIN if r['texture'].startswith('raindrop_lighting') else 1
    for c in C:
        o_=c['op'][3] if c['seen']>.5 else 0; q=[c['rgb'][j][3] for j in range(3)]; mx=max(q)
        if lit and mx>1: q=[v/mx for v in q]; o_*=mx/g
        elif lit and g!=1: o_/=g
        if o_>1: OVER[(f,r['name'])]=max(OVER.get((f,r['name']),0),o_)
        keys.append('%.3g %.4g %.4g %.4g %.4g %.4g %.4g'%(c['t'],c['w'][3]*100,c['h'][3]*100,min(1,o_),*q))
    for p in PART[f][1]: out[PART[f][0]].append('R %s %d %s %d %d %d %.3g %d %g %.4g %.4g %g %g %.4g %.4g %.4g %.3g %.3g %s %s %g %.3g %.3g %d %s'%(p,kind,PIC[r['texture']],r['cols'],r['rows'],lit,add,r['max_alive'],RATE[f][i],l[0],l[-1],lo*100,full*100,hx,hy,fall,m['op'][1]/mo,m['op'][5]/mo,na,nb,SOFT(r.get('soft_fade_cm')),s0,s1,len(keys),' '.join(keys)))
os.makedirs(R+'out/fxmiss/stage',exist_ok=True); A,Z='# >>> rain (tools/fxrain_write.py)','# <<< rain'
for w,rows in out.items():
    B='\n'.join([A]+rows+[Z])+'\n'; open(R+'out/fxmiss/stage/rain_%s.txt'%w,'w',newline='').write(B); print(w,len(rows))
    if os.environ.get('LIVE')=='1':
        p=D+'fxp_%s.txt'%w; s=open(p,encoding='utf8',newline='').read(); os.makedirs(R+'out/bak_fight/fxw',exist_ok=True); shutil.copyfile(p,R+'out/bak_fight/fxw/fxp_%s_rain_%s.txt'%(w,time.strftime('%H%M')))
        e='\r\n' if '\r\n' in s else '\n'; s=re.sub(re.escape(A)+r'.*?'+re.escape(Z)+r'\r?\n?','',s,flags=re.S)
        if not s.endswith('\n'): s+=e
        open(p,'w',encoding='utf8',newline='').write(s+B.replace('\n',e)); print('live',p)

for k,v in OVER.items(): print('opacity held at 1, wanted %.2f:'%v,*k)
