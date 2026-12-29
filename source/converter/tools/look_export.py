import json,re,sys,os
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); _cwd=os.getcwd(); import gobo_export as GE; os.chdir(_cwd)
J=json.load(open('export_light/light.json',encoding='utf8'))['levels']
DEF={'SunProperties':dict(Intensity=1.,EnableSun=1.),'SkyProperties':dict(Intensity=1.),'ColorGrading':dict(ColorFilter=[1,1,1],Saturation=1.,ExposureBias=0.,Contrast=1.,Gamma=1.,Shadow=[0,0,0],Midtone=[.5,.5,.5],Highlight=[1,1,1]),
 'CameraProperties':dict(EV=0.),'TonemapSettingProperties':dict(MinEV=0.,MaxEV=32.),'FogSettingProperties':{'#da1753ec':0.,'#f6e18cfe':0.,'#56f9e48c':.01,'ScatterColor':[1,1,1],'Absorption':.1,'Density':.01,'AmbientLight':[0,0,0]},
 'FogDirectionality':{'ScatterDirectionality':.4},'BloomProperties':dict(Threshold=1.,Strength=1.)}
EN={'ColorFilter':'EnableColorFilter','Saturation':'EnableSaturation','ExposureBias':'EnableExposureBias','Contrast':'EnableContrast','Gamma':'EnableGamma','Shadow':'EnableShadowMidtoneHighlight','Midtone':'EnableShadowMidtoneHighlight','Highlight':'EnableShadowMidtoneHighlight'}
KEY={('SunProperties','Intensity'):'sun',('SkyProperties','Intensity'):'sky',('CameraProperties','EV'):'cam',('TonemapSettingProperties','MinEV'):'min',('TonemapSettingProperties','MaxEV'):'max',('FogSettingProperties','#da1753ec'):'fh',('FogSettingProperties','#f6e18cfe'):'fa',('FogSettingProperties','#56f9e48c'):'fk',('FogSettingProperties','ScatterColor'):'fcol',('FogSettingProperties','Density'):'fden',('FogSettingProperties','Absorption'):'fabs',('FogSettingProperties','AmbientLight'):'famb',('FogDirectionality','ScatterDirectionality'):'fdir',('BloomProperties','Threshold'):'bt',('BloomProperties','Strength'):'bs',
 ('ColorGrading','ColorFilter'):'filter',('ColorGrading','Saturation'):'sat',('ColorGrading','ExposureBias'):'bias',('ColorGrading','Contrast'):'con',('ColorGrading','Gamma'):'gam',('ColorGrading','Shadow'):'sh',('ColorGrading','Midtone'):'mid',('ColorGrading','Highlight'):'hi'}
S=lambda v:' '.join('%.6g'%float(x) for x in v)
PART={'m03_00':40,'m03_01':41,'m03_02':42,'m03_03':43,'m04_00':31,'m04_01':32,'m04_02':33,'m05_00':51,'m05_01':52,'m05_02':53,'m06_00':21,'m06_01':22,'m06_02':23}
def run(Map,levels):
    out=[]
    for n,lv in enumerate(levels):
        D=J[lv]
        for r in D['render_volumes']:
            if not r.get('used_in_play',True): continue
            row={}
            for b,d in r['settings'].items():
                if b not in DEF or (b!='ColorGrading' and not d.get('EnableOverride')): continue
                for k,df in DEF[b].items():
                    if (b,k) not in KEY or (b=='ColorGrading' and not d.get(EN[k])): continue
                    v=d.get(k,df); row[KEY[b,k]]=v[:3] if isinstance(v,list) else [v]
                    if k=='Intensity' and b=='SunProperties': row['gobo']=[d.get('GoboAlpha',1)]
            g=r['settings'].get('ColorGrading') or {}
            if g.get('EnableShadowMidtoneHighlight') and any(k in g for k in('#4301193e','#983918fe','#770b4b3c')): row['off']=[g.get(k,0.) for k in('#4301193e','#983918fe','#770b4b3c')]
            pt=PART.get(lv) if r['file'].startswith(lv+'_') else None
            if pt: row['part']=[pt]
            out.append('V %d %s %s %s %s %s | %s'%((0 if lv in PART else n*100)+r['priority'],S(r['center_cm']),S(r['size_cm']),S(r['axis_x']),S(r['axis_y']),S(r['fade_cm']),' | '.join(k+' '+S(v) for k,v in row.items())))
        s=D['sun'][0]; m=max((r for r in D['render_volumes'] if r.get('used_in_play',True)),key=lambda r:r['size_cm'][0] if r['size_cm'][0]<9e5 else 0)
        out.append('U %s %s %s %s'%(S([s['lux'],*s['color']]),S(s['light_travels']),S(m['center_cm']),S(m['size_cm']))+' '+D['sky_dome']['clouds'])
        o=D['sky_dome']; out.append('D %s %g %g %s'%(o['key'],o['material_nits_per_texture_1'],o['ue_yaw_deg'],S([float('%.4g'%a) for a in o['upper_half_mean_strength_1']])))
        for b in D['fog_boxes']: break
        LL=json.load(open('export_light/'+D['lights_file'],encoding='utf8')); GE.lamp_extras(lv,LL)
        for l in LL:
            if l.get('at_origin') or l['candela']<=.02: continue
            fire=bool(re.search('fire|torch|brazier|candle|furnace|lantern',l['name'],re.I)); e=l['ev_adjust'] or {}; cone=l['cone_full_deg'] or 90; pen=l['penumbra']; pen=10 if pen is None else pen
            out.append('L %d %d %d %d %d %s %s'%(l['kind']=='spot',{'inverse_square':0,'none':1,'linear':2}[l['falloff']],bool(l['shadow']),bool(l['affects_fog']),fire,S([*l['pos_cm'],*(l['dir'] or [0,0,-1]),*l['color'],l['candela'],l['radius_cm'],cone/2,max(0,(cone-pen)/2),l['flicker_low'] or 0,e.get('ReferenceEV') or 0,e.get('MinEV') or 0,e.get('MaxEV') or 0]),l['name'].replace(' ','_'))+' %s %s %s'%(l['gobo'] or '-',S(l['ay']),S(l['az'])))
        for g in D['gi_emissive_boxes']:
            if g['disabled']: continue
            k=(g['brightness'] or 0)*(1 if g['units']=='#0a13977a' else 1000)
            if k*max(g['color'])<50: continue
            out.append('G %s'%S([*g['center_cm'],*g['size_cm'],*[c*k/3.14159 for c in g['color']]]))
    open('NexusUE/Content/Ds/Data/look_%s.txt'%Map,'w',newline='\n').write('\n'.join(out)+'\n'); print(Map,{k:sum(o[0]==k for o in out) for k in 'VULGDB'})
run('Tutorial',['m08_00','m08_01']); run('Boletaria',['m02_00'])
