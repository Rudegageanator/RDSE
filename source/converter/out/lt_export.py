import sys,os,json,math,struct,glob,numpy as np; sys.path.append('E:/DemonsSouls/source/nexus_ue/tools')
import lt_dump as L,lt_vol as V,lt_lights as Q,lt_ibl as I
O='E:/DemonsSouls/source/nexus_ue/export_light/'; GI='E:/DemonsSouls/data/lighting/globalillumination/worlds/'
LEV={'m08_00':('m08_00','worlds/m08_00_00_00/**/*.cgpr',['m08_00_00_00']),'m08_01':('m08_01','worlds/m08_01_00_00/**/*.cgpr',['m08_01_00_00']),'m02_00':('m02','worlds/m02_00_00_00/**/*.cgpr',['m02_00_00_00'])}
r3=lambda v,n=3:None if v is None else [round(float(x),n) for x in v] if hasattr(v,'__len__') else round(float(v),n)
ue=lambda p:[round(p[0]*100,1),round(p[2]*100,1),round(p[1]*100,1)]; uv=lambda a:[round(a[0],4),round(a[2],4),round(a[1],4)]
S2L=lambda x:x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
L2S=lambda x:12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055
def comps(w,cls,sub):
    for p in L.files(w):
        for x in (T:=L.B.tree(p)):
            for c in x.c:
                a=L.late(c)
                if a[0]==cls and (sub is None or a[1]==sub):
                    q=x; dis=False
                    while 1:
                        dis|=bool(q.fl&1)
                        if q.p<0: break
                        q=T[q.p]
                    yield os.path.basename(p)[:-5],x,dis,a[2]
def fog_global(f,h=0.):
    D=f['Density']*.01; c=f['ScatterColor']; k=math.exp(-f['#56f9e48c']*h); s=[D*a*k for a in c[:3]]; e=D*(c[2]/3+f['Absorption'])*k
    return dict(scatter_per_m=[round(a,6) for a in s],extinction_per_m=round(e,6),albedo=[round(a/e,3) for a in s] if e>0 else None,height_falloff_per_m=f['#56f9e48c'])
FD=V.DEF['FogSettingProperties']
def fog_vol(v):
    f=(v['set'].get('FogSettingProperties') or {})
    if not f.get('EnableOverride'): return None
    return dict(fog_global({k:f.get(k,FD[k]) for k in FD}),at='height 0; multiply scatter and extinction by exp(-height_falloff_per_m * UE_Z/100)',ambient_nits=None)
BD={'ScatterColor':[1,1,1,1],'Absorption':.1,'ExtinctionModifier':1.,'Density':1.,'NoiseAmount':0.,'#462b11a6':.5,'#472b1339':.5,'#442b0e80':.5,'#64ccf73d':0.,'FadeFalloff':1.}
def fog_box(d):
    g=lambda k:d.get(k,BD[k]); D=g('Density')*.01; c=g('ScatterColor'); s=[D*a for a in c[:3]]; e=D*(g('Absorption')+sum(c[:3])/3)*max(.01,g('ExtinctionModifier')); fy=g('#472b1339'); b=g('#64ccf73d')
    return dict(scatter_per_m=[round(a,6) for a in s],extinction_per_m=round(e,6),albedo=[round(a/e,3) for a in s] if e>0 else None,blend='add' if d.get('BlendMode')=='#f1690e6a' else 'replace',fade_fraction_ue_xyz=[g('#462b11a6'),g('#442b0e80'),[round(fy*(1-b),3),round(fy*(1+b),3)]],fade_power=g('FadeFalloff'),ambient_nits=None)
def vol_row(v):
    A=v['rot']; return dict(name=v['name'],file=v['file'],flags=v['fl'],used_in_play=not(v['fl']&5 or v['cutscene']),priority=v['priority'],center_cm=ue(v['pos']),size_cm=[round(v['size'][0]*100,1),round(v['size'][2]*100,1),round(v['size'][1]*100,1)],axis_x=uv(A[0:3]),axis_y=uv(A[6:9]),axis_z=uv(A[3:6]),fade_cm=[round(v['fade'][0]*100),round(v['fade'][2]*100),round(v['fade'][1]*100)],settings=v['set'],fog=fog_vol(v))
import skydome as SD
out={}; lights_all={}; boxes={}; stats_cache={}
for lev,(vk,w,giw) in LEV.items():
    vs=V.volumes(vk); rows=Q.rows(lev); act=[r for r in rows if not r['disabled'] and not r['cut'] and r['t']]; lights_all[lev]=act; lj=[]
    for r in act:
        c=r['color']; mx=max(c) or 1; cd=r['candela']*mx; b=r['bri_kind']; lo=None if r['bri_min'] is None or not r['brightness'] else r['bri_min']/r['brightness']
        lj.append(dict(name=r['name'],room=r['room'],kind=r['kind'],pos_cm=ue(r['t'][9:]),dir=uv([-a for a in r['t'][6:9]]) if r['kind']=='spot' else None,color=r3([a/mx for a in c]),candela=r3(cd,2),flicker_low=r3(lo,2) if b!='const' else None,units=r['units'],raw_brightness=r3(r['brightness'],2),radius_cm=r3((r['range_m'] or 0)*100,1),falloff={'#58e3fbf7':'none','#59afed54':'linear'}.get(r['att'],'inverse_square'),cone_full_deg=r['cone'],penumbra=r['penumbra'],shadow=bool(r['shadow']),affects_fog=bool(r['fog']),gi={'#d9c0a09f':1,'#efdac3e0':2,'#77b18fc2':0}.get(r['gi']),excludes=r['excl'],gobo=r['gobo'],at_origin=lev=='m08_00' and max(abs(a) for a in r['t'][9:])<6,ev_adjust={k:r['evadj'].get(k) for k in('ReferenceEV','MinEV','MaxEV')} if r['evadj'].get('Enable') else None,used_evaluators=r['uses_evaluators']))
    json.dump(lj,open(O+f'lights_{lev}.json','w'),indent=0)
    sun=[]
    for f,x,dis,d in list(comps(w,'Light','Sun'))+([] if lev!='m02_00' else [q for q in comps('sky/**/*boletarian*.cgpr','Light','Sun')]):
        t,s=L.B.xform(x); c=(d.get('#fd4b7b3d') or {}).get('Color',[1,1,1,1]); sun.append(dict(file=f,flags=x.fl,lux=d.get('Brightness'),color=r3(c[:3]),light_travels=uv([-a for a in t[6:9]]),cloud_gobo=d.get('GoboTexture')))
    fog=[]
    for f,x,dis,d in comps(w,'FogVolume','Box'):
        t,s=L.B.xform(x); fog.append(dict(name=x.n,room=f,disabled=dis,center_cm=ue(t[9:]),size_cm=[round(s[0]*100,1),round(s[2]*100,1),round(s[1]*100,1)],axis_x=uv(t[0:3]),axis_y=uv(t[6:9]),axis_z=uv(t[3:6]),settings=d,**fog_box(d)))
    em=[]
    for f,x,dis,d in comps(w,'GlobalIllumination','Emissive'):
        t,s=L.B.xform(x); em.append(dict(name=x.n,room=f,disabled=dis,center_cm=ue(t[9:]),size_cm=[round(s[0]*100,1),round(s[2]*100,1),round(s[1]*100,1)],color=r3(d.get('Color',[1,1,1])[:3]),brightness=d.get('Brightness',1.),units=d.get('BrightnessUnits')))
    bx=[];arr=[]
    for f,x,dis,d in comps(w,'IBL','LocalBox'):
        p=I.find(d.get('Common',{}).get('Asset') or 'x.ctxr'); t,s=L.B.xform(x)
        if not p or not t: continue
        if p not in stats_cache: stats_cache[p]=I.stats(p)
        m,ir,_,_=stats_cache[p]; ir=ir[[0,1,4,5,2,3]]*1000
        bx.append(dict(name=x.n,room=f,disabled=dis,center_cm=ue(t[9:]),size_cm=[round(s[0]*100,1),round(s[2]*100,1),round(s[1]*100,1)],axis_x=uv(t[0:3]),axis_y=uv(t[6:9]),axis_z=uv(t[3:6]),priority=(d.get('Local') or {}).get('Priority'),ambient_nits=r3(m*1000),six_nits=[r3(q) for q in ir],dds=p.replace('\\','/'),_t=t,_s=s)); arr.append(list(ue(t[9:]))+[s[0]*100,s[2]*100,s[1]*100]+list(m*1000)+list(ir.reshape(-1)))
    boxes[lev]=bx; np.save(O+f'ambient_boxes_{lev}.npy',np.array(arr,'f4'))
    P=[];nm=[]
    for g in giw:
        for f in sorted(glob.glob(GI+g+'/**/*.cgpd',recursive=True)):
            b=open(f,'rb').read(); n=struct.unpack_from('<I',b,4)[0]; a=np.frombuffer(b,'<f4',4*n,12).reshape(-1,4); k=len(nm); nm.append(os.path.basename(f)); a=a[2:]; P.append(np.c_[a[:,0]*100,a[:,2]*100,a[:,1]*100,a[:,3]*100,np.full(len(a),k)])
    P=np.concatenate(P).astype('f4')
    A=np.zeros((len(P),4),'f4'); A[:,3]=-1
    for k in sorted((k for k in range(len(bx)) if not bx[k]['disabled']),key=lambda k:-np.prod(bx[k]['_s'])):
        t,s=bx[k]['_t'],bx[k]['_s']; d=np.c_[P[:,0],P[:,2],P[:,1]]/100-np.array(t[9:]); R=np.array(t[:9]).reshape(3,3); m=(np.abs(d@R.T)<=np.array(s)/2).all(1); A[m,:3]=bx[k]['ambient_nits']; A[m,3]=k
    P=np.c_[P,A].astype('f4')
    sky=[]
    for f,x,dis,d in list(comps(w,'IBL','Distant'))+([] if lev!='m02_00' else list(comps('sky/**/*boletarian*.cgpr','IBL','Distant'))):
        p=I.find(d['Common'].get('Asset') or 'x.ctxr')
        if p: m,ir,_,_=I.stats(p); sky.append(dict(file=f,flags=x.fl,axis_x=uv(L.B.xform(x)[0][0:3]),mean_nits=r3(m*1000),six_nits=[r3(q) for q in ir[[0,1,4,5,2,3]]*1000],dds=p.replace('\\','/')))
    np.save(O+f'probes_{lev}.npy',P)
    out[lev]=dict(render_volumes=[vol_row(v) for v in vs],sun=sun,sky_cube=sky,fog_boxes=fog,gi_emissive_boxes=em,ambient_boxes=[{k:v for k,v in q.items() if k[0]!='_'} for q in bx],probe_files=nm,probe_bounds_cm=[r3(P[:,:3].min(0),0),r3(P[:,:3].max(0),0)],lights_file=f'lights_{lev}.json',lights=len(lj))
    d=SD.dome(lev); I_=SD.strength(lev) if d else 1.
    if d: a,b=d['axis']; out[lev]['sky_dome']=dict(key=d['key'],picture=d['picture'],texture_mean_linear=d['mean'],material_nits_per_texture_1=d['nits'],sky_intensity_main_volume=I_,nits_per_texture_1=round(d['nits']*I_,2),upper_half_mean_strength_1=d['up'],ue_yaw_deg=round(math.degrees(math.atan2(b,a)),2),axis_x=[a,b,0],clouds=SD.cloud(lev),mesh='sky_base')
    print(lev,len(vs),len(lj),len(fog),len(em),len(bx),P.shape)
json.dump({'levels':out},open(O+'light.json','w'),indent=1)
