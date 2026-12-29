import json,sys,os,re
import numpy as np
D='NexusUE/Content/Ds/Data/'; N=json.load(open('tools/lv_names.json')); N.update(m02_00='Boletaria',m02_01='Boletaria12',m08_00='-',m08_01='-',m08_02='-')
SRC={'Tutorial':[('light.json','m08_00'),('light.json','m08_01')],'TutorialDragon':[('light_m08_02.json','m08_02')],'Boletaria':[('light.json','m02_00'),('light_m02_01.json','m02_01'),('light_m02_02.json','m02_02'),('light_m02_03.json','m02_03')],
     'Stonefang':[('light_Stonefang.json',k) for k in('m06_00','m06_01','m06_02')],'Latria':[('light_Latria.json',k) for k in('m04_00','m04_01','m04_02')],'Storms':[('light_Storms.json',k) for k in('m03_01','m03_02','m03_03')],'Valley':[('light_Valley.json',k) for k in('m05_00','m05_01','m05_02')]}
KEEP={'Storms':{'fog_vanguard_area','fog_vanguard_ground','fog_vanguard_ground_02','fog_vanguard__wall_left_01','fog_mountains7','fog_mountains8','fog_well','fog_towers_back_01'}}
APPSHARE=.08; APPROVED={'Storms':[('Storms41','shrine_03_ground_main_03',.0526,(.0473,.04694,.04676),APPSHARE),('Storms41','Box',.00266,(.00228,.00218,.00213),APPSHARE)]}
S=lambda v:' '.join('%.6g'%x for x in v)
def rows(w,log=print):
    J={}; L=[]; C=json.load(open('export_light/fogboxes_common.json')).get(w,[])
    for f,k in SRC[w]:
        J.setdefault(f,json.load(open('export_light/'+f,encoding='utf8'))['levels']); L+=[dict(b,part='void' if b['room'].endswith('_void') else N[k]) for b in J[f][k]['fog_boxes']]
    L+=[dict(b,part='-') for b in C]; out=[]; had={}; st=dict(off=0,alpha0=0,kept_out=0,twice=0)
    for i,b in enumerate(L):
        s=b['settings']
        if b['disabled']: st['off']+=1; continue
        if s.get('BlendAlpha',1)<=0: st['alpha0']+=1; continue
        if b['name'] in KEEP.get(w,()): st['kept_out']+=1; continue
        k=(b['name'],b['room'],tuple(round(x) for x in b['center_cm']+b['size_cm']))
        if k in had and had[k]!=b['part']: st['twice']+=1; continue
        ax,ay,az=b['axis_x'],b['axis_y'],b['axis_z']; cr=[ax[1]*ay[2]-ax[2]*ay[1],ax[2]*ay[0]-ax[0]*ay[2],ax[0]*ay[1]-ax[1]*ay[0]]
        if sum(p*q for p,q in zip(cr,az))<0: ax=[-x for x in ax]; st['turned']=st.get('turned',0)+1
        had[k]=b['part']; f=b['fade_fraction_ue_xyz']; add=b['blend']=='add'; pr=s.get('BlendPriority',50); near,fade,far=s.get('#39017e2a',0),s.get('#13e315bf',0),int(bool(s.get('#9c7d4946',0)))
        assert s.get('BlendAlpha',1)==1,(b['name'],s['BlendAlpha'])
        out.append(((1,0,-i) if add else (0,-pr,-i),'B %d %s %s %g %g %g %d %g %s'%(add,S([*b['center_cm'],*b['size_cm'],*ax,*ay,*(max(.01,x) for x in(f[0],f[1],*f[2])),b['fade_power'],b['extinction_per_m'],*b['scatter_per_m']]),b['name'].replace(' ','_'),pr,near,fade,far,s.get('NoiseAmount',0),b['part'])))
    for pt,nm,ext,sc,gs in APPROVED.get(w,()):
        b,=[b for b in L if b['name']==nm]; f=b['fade_fraction_ue_xyz']; out.append(((2,0,0),'B 1 %s approved_%s 50 0 0 0 0 %s %g'%(S([*b['center_cm'],*b['size_cm'],*b['axis_x'],*b['axis_y'],*(max(.01,x) for x in(f[0],f[1],*f[2])),b['fade_power'],ext,*sc]),nm,pt,gs)))
    out.sort(key=lambda q:q[0]); R=[r for _,r in out]; log('%-15s %3d boxes: %d replace, %d add; left out: %s'%(w,len(R),sum(r[2]=='0' for r in R),sum(r[2]=='1' for r in R),st)); return R
def sky(w):
    R=[]
    for f,k in SRC[w]:
        if k=='m08_01': continue
        z=np.load('out/gi/%s_all.npz'%k,allow_pickle=True); v=z['irr6'][z['reserved']].mean(1)*1000; v=v[v.max(1)>.05]; v=np.median(v,0) if len(v) else np.zeros(3); R.append('K %s %s'%(S(v),N[k]))
    return R
if __name__=='__main__':
    for w in SRC:
        R=rows(w); p=D+'look_%s.txt'%w; a=open(p,encoding='utf8',newline='').read().replace('\r\n','\n').rstrip('\n').split('\n'); n=[l for l in a if not l.startswith(('B ','K '))]; K=sky(w); print('   ',' | '.join(K)); t='\n'.join(n+K+R)+'\n'
        q=p if '--live' in sys.argv else 'out/look_%s_fog.txt'%w; open(q,'w',newline='\n',encoding='utf8').write(t); print('   ->',q,'had',sum(l.startswith('B ') for l in a),'B rows, has',len(R))
