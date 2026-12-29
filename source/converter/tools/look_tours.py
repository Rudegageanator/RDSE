import json,struct,os,sys,collections,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'
SW={'Boletaria':[840,841,842],'Stonefang':[843,844,845],'Latria':[846,847,848],'Storms':[849,850,851],'Valley':[852,853,854]}
EX={'Boletaria':['export_bol','export_b12','export_m02_02','export_m02_03'],'Stonefang':['export_m06_00','export_m06_01','export_m06_02'],'Latria':['export_m04_00','export_m04_01','export_m04_02'],'Storms':['export_m03_00','export_m03_01','export_m03_02','export_m03_03'],'Valley':['export_m05_00','export_m05_01','export_m05_02'],'Tutorial':['export_tut'],'Nexus':['export']}
def bounds(ex,m,memo={}):
    if (ex,m) in memo: return memo[ex,m]
    r=None
    for e in [ex]+[x for v in EX.values() for x in v]:
        f=R+e+'/mesh/'+m+'.glb'
        if os.path.exists(f):
            b=open(f,'rb'); h=b.read(20); n=struct.unpack('<I',h[12:16])[0]; J=json.loads(b.read(n)); P=[J['accessors'][p['attributes']['POSITION']] for s in J['meshes'] for p in s['primitives']]
            r=(np.min([a['min'] for a in P],0),np.max([a['max'] for a in P],0)); break
    memo[ex,m]=r; return r
def nav(w):
    b=open(D+'nav_%s.bin'%w,'rb').read(); nv,nt=struct.unpack('<ii',b[:8]); V=np.frombuffer(b,'<f4',nv*3,8).reshape(-1,3); T=np.frombuffer(b,'<i4',nt*6,8+nv*12).reshape(-1,6)[:,:3]; return V[T].mean(1)
def pieces(w,surf):
    for ex in EX[w]:
        J=json.load(open(R+ex+'/scene.json',encoding='utf8')); SL=json.load(open(R+ex+'/slots.json')) if os.path.exists(R+ex+'/slots.json') else None
        if SL is None:
            sys.path.insert(0,R+'tools'); import lyr_all as A; SL=A.slots_of(ex+'/')
        for i in J['inst']:
            if 'x' in i or surf not in (SL.get(i['m']) or []): continue
            t=np.array(i['t'],float); b=bounds(ex,i['m']); M=t[:9].reshape(3,3); c=(b[0]+b[1])/2 if b else np.zeros(3); p=c@M+t[9:12]; s=np.linalg.norm((b[1]-b[0])@np.abs(M))/2 if b else 1.
            yield i['m'],np.array([p[0],p[2],p[1]])*100,s*100
def look(w,surf,n=2,C=None,far=(2.2,350,1400)):
    C=nav(w) if C is None else C; L=[]
    for m,p,s in pieces(w,surf):
        want=min(max(s*far[0],far[1]),far[2]); d=np.linalg.norm(C-p,axis=1); j=int(np.abs(d-want).argmin()); L.append((abs(d[j]-want)+abs(C[j][2]-p[2])*.5,m,p,s,C[j]))
    L.sort(key=lambda a:a[0]); out=[]
    for e,m,p,s,c in L:
        if all(np.linalg.norm(p-q[1])>1500 for q in out): out.append((m,p,c,e))
        if len(out)>=n: break
    r=[]
    for k,(m,p,c,e) in enumerate(out):
        eye=c+np.array([0,0,165.]); h=p-eye; q=h.copy(); q[2]=0; q/=max(np.linalg.norm(q),1); y=np.degrees(np.arctan2(h[1],h[0])); eye+=q*70
        r+=['pos %.0f %.0f %.0f %.0f'%(c[0],c[1],c[2]+110,y),'wait 3','cam %.0f %.0f %.0f %.0f %.0f %.0f'%(*eye,*p),'wait 2','shot %s_%d'%(surf[:34],k),'cam'] ; print(w,surf,m,'piece',p.round(),'seen from',c.round(),'%.0f'%e)
    if not out: print(w,surf,'NOT FOUND')
    return r
def spread(w,each):
    r=[]
    for t in SW.get(w,[]):
        L=open(R+'out/tour%d.txt'%t).read().split('\n'); P=[l for l in L if l.startswith('pos ')]
        for k in range(0,len(P),max(1,len(P)//each)): r+=[P[k],'wait 3','shot t%d_%02d'%(t,k)]
    return r
def write(n,L,first=6): open(R+'out/tour%d.txt'%n,'w',newline='\n').write('\n'.join(['god 1','wait %d'%first]+L+['end'])+'\n'); print('out/tour%d.txt'%n,sum(l.startswith('shot') for l in L),'pictures')
if __name__=='__main__':
    B=['obj_saplings_boletaria_01','obj_trees_boletaria_branches_01','obj_banner_drape_01_windoff_40f286b5','obj_banner_01_ee904496','bol_t4_deco_cards_e66c2c2a','obj_allant_banners_palace_a8de5c3f','obj_banner_drape_01_burning','obj_saplings_boletaria_01_b06ddc20']
    write(855,sum([look('Boletaria',s,2 if k<4 else 1) for k,s in enumerate(B)],[])+spread('Boletaria',4),60)
    write(856,spread('Stonefang',6))
    write(857,sum([look('Latria',s,n) for s,n in(('tol_trim_gothic_02',3),('tol_trim_gothic_02_metal_b',2),('cmn_tol_organic_creep_veins',1),('smm_tol_carpet_a',1),('obj_carpet_oldmonk_straight_windcontrol',1))],[])+spread('Latria',5))
    write(858,sum([look('Storms',s,n) for s,n in(('obj_vod_spanish_moss',2),('sos_illusory_wall',2),('obj_trees_boletaria_branches_01',2),('obj_saplings_boletaria_01',1),('brush_sos_01',1))],[])+spread('Storms',4))
    write(859,sum([look('Valley',s,n) for s,n in(('cmn_vod_netting_a',2),('lyr_vod_rope_a',2),('obj_vod_ant_a',2),('obj_vod_spanish_moss',1),('lyr_vod_fabric_a',1),('cmn_vod_ground_cloth_a',1),('cmn_vod_netting_a_floor',1))],[])+spread('Valley',4))
    write(819,sum([look('Tutorial',s,2) for s in('obj_saplings_boletaria_01','obj_trees_boletaria_branches_01','obj_banner_01_ee904496','obj_banner_drape_01_windoff_40f286b5')],[]))
