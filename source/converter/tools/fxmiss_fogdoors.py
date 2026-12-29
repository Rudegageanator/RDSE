import json,re,os,math,shutil
B='E:/DemonsSouls/source/nexus_ue/'; DD=B+'NexusUE/Content/Ds/Data/'
src=open(B+'tools/fxp_export.py',encoding='utf8').read(); exec(src[:src.index('\nat={}')+7])
D=json.load(open(B+'out/fxmiss/fogdoors2.json',encoding='utf8')); EV=json.load(open(DD+'ev.json',encoding='utf8'))['levels']; OB=json.load(open(DD+'objects.json',encoding='utf8'))
LIVE=os.environ.get('LIVE')=='1'; bad=[]
LAMP=json.load(open(B+'export_fx2/fogdoors.json',encoding='utf8'))['fd_m08_01_first_door']['light'][0]
for M in('Nexus','Stonefang','Latria','Storms','Valley','Boletaria'):
    out.clear(); done=[]
    W={'m01':'Nexus','m02':'Boletaria','m03':'Storms','m04':'Latria','m05':'Valley','m06':'Stonefang'}; objs=list(EV[M]['obj']); objs+=[dict(id=-1,n='?',pos=q['placement']['unreal_cm'],yaw=0,k=k) for k,q in D.items() if k[0]!='_' and q.get('placement') and W[k[3:6]]==M]
    for o in objs:
        d=OB.get(o['n']) or {}; b=d.get('effect_by_ent') or d.get('effect_by_entity') or {}; k=b.get(str(o['id'])) or d.get('effect') or (d.get('effects') or {}).get(str(o['id'])) or ''; k=o.get('k') or k.split('/')[-1].replace('.cprt','')
        if o['id']<0 and k in done: continue
        if not k.startswith('fd_') or k not in D: continue
        q=D[k]; p=q.get('placement'); yaw=math.radians(o['yaw']); f=(round(math.sin(yaw),5)+0.,round(-math.cos(yaw),5)+0.,0.); at=o['pos']; how='object'
        if p and math.dist(p['unreal_cm'],o['pos'])<300:
            g=p['front_direction_unreal']; print(M,o['id'],k,'both: apart %.0f cm, front msb %s, by yaw %s'%(math.dist(p['unreal_cm'],o['pos']),g,f)); at,f=p['unreal_cm'],g; how='map file'
        l=(q.get('light') or [LAMP])[0]; w=q['door_opening_cm']; n=len(out)
        J[k]={'emitters':{a:e for a,e in q['emitters'].items() if 'distortion' not in a and e.get('curves')}}; miss=[a for a,e in q['emitters'].items() if not e.get('curves')]
        nm=k.replace(' ','_')+('' if not any(x==k for x in done) else '_%d'%o['id']); done.append(k); J[nm]=J[k]
        if not J[k]['emitters']: bad.append(k); continue
        emit(nm,{'fx':nm,'emitters':{}},True)
        out.append('O %s %s '%(nm,M)+' '.join('%.6g'%v for v in [*at,*f,w['width'],w['height'],l['candela'],*l['color_linear'],l['range_cm'],l['pos_cm'][2]])); print('  ',M,o['id'],nm,how,'layers',sum(x.startswith('E ') for x in out[n:]),'left out',miss)
    if not out: continue
    P=DD+'fxp_%s.txt'%M; raw=open(P,'rb').read().decode('utf8'); nl='\r\n' if '\r\n' in raw else '\n'; blk='# >>> fogdoors (tools/fxmiss_fogdoors.py)\n'+'\n'.join(out)+'\n# <<< fogdoors\n'
    open(B+'out/fxmiss/fogdoors_%s.txt'%M,'w',newline='\n').write(blk)
    if LIVE:
        bk=B+'out/bak_fight/fxw/fxp_%s.txt'%M; os.path.exists(bk) or shutil.copy(P,bak:=bk); T=re.sub(r'\n?# >>> fogdoors.*?# <<< fogdoors\n?','\n',raw.replace('\r\n','\n'),flags=re.S).rstrip('\n')+'\n'+blk; open(P,'wb').write(T.replace('\n',nl).encode('utf8'))
print('without layers',bad); print('pictures',sorted(t for t in tex if not os.path.exists(DD+'../fxp/T_%s.uasset'%t)) or 'all there')
