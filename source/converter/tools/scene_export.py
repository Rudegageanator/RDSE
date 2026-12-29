import json,os,re,sys,pickle,collections,numpy as np
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']; os.chdir(B+'out'); EX=B+'export_fx2/'; DT=B+'NexusUE/Content/Ds/Data/'; CO=B+'NexusUE/Content/'
rd=lambda p:json.load(open(p,encoding='utf8')); G=rd(EX+'gameplay_fx.json')['effects']; FX=rd(EX+'fx.json'); SF=rd(EX+'scene_fx.json')['effects']; DR=rd(EX+'dragon_fx.json')['effects']; note=[]
src=open(B+'tools/fxg_export.py',encoding='utf8').read(); g={'__file__':B+'tools/fxg_export.py','__name__':'x'}; exec(src[:src.index('UNMEASURED_=0')],g)
E={}; cp=lambda x:json.loads(json.dumps(x))
for f,v in SF.items(): E['scene_'+f]=cp(v)
def steady(v,drop=r'parent|distortion|flare_fog|flare_ultralow'):
    o={}
    for n,d in v['emitters'].items():
        if re.search(drop,n) or not any('w' in k for k in d.get('curves') or []) or not d.get('rate_per_s'): continue
        d=cp(d); d['burst']=None; d['child_of_parent']=False; d.pop('rate_per_s_by_effect_age',None); r=d['rate_per_s']; d['rate_per_s']=r['mean'] if isinstance(r,dict) else r; o[n]=d
    return dict(v,emitters=o)
for f,v in DR.items():
    if 'impact' not in f: E['scene_'+f]=steady(v)
    note.append((f,'layers without a visible particle in the simulation',[n for n,d in v['emitters'].items() if 'parent' not in n and not any('w' in k for k in d.get('curves') or [])]))
E['scene_red_dragon_ground_fire']=steady(max((v for f,v in sorted(DR.items()) if 'impact' in f),key=lambda v:max((d.get('samples') or [0,0])[1] for n,d in v['emitters'].items() if n.strip()=='fire')))
v=cp(FX['m02_00_flowerpots_flareup_01'])
for d in v['emitters'].values():
    b=d.get('burst') or 0; r=d.get('rate_per_s'); r=r['mean'] if isinstance(r,dict) else r or 0; d['rate_per_s']=r or None; d['burst']=[[0.0,b]] if b else None
E['scene_flowerpot_flareup']={'emitters':{n:d for n,d in v['emitters'].items() if not n.endswith('burst')}}; E['scene_flowerpot_flareup_start']={'emitters':{n:d for n,d in v['emitters'].items() if n.endswith('burst')}}
st=G['breakable_burn_controller_static_01']['emitters']
def perunit(name,par):
    from fx2_rates import cont; import fx2_place as FP; f='breakable_burn_controller_static_01'; e=next(e for e in FP.emitters(f) if e['name'].strip()==name.strip()); P=FP.par(e); q=FP.table(e)[par]
    for k in range(q[1]//4): P[q[0]+4*k]=FP.u(1.)
    return cont(e,1.,cam=1.,T={'u':.5,'start':5000,'par':P,'scale':(1.,1.,1.),'burst_index':-1})[0][1]
whole=lambda c,n:next(d['rate_per_s'] for m,d in G['breakable_burn_controller_'+c]['emitters'].items() if m.strip()==n.strip())
for k,a,b,c in(('fire','fire_new','embers ','orange_01'),('magic','fire - blue_new','embers - blue','blue_01')):
    for n,r in(('static',(perunit(a,'burn_color'),perunit(b,'burn_color'))),('piece',(whole(c,'fire' if k=='fire' else a)/12,whole(c,b)/12))):
        o={}
        for q,x in zip((a,b),r):
            d=cp(next(v for m,v in st.items() if m.strip()==q.strip())); d['rate_per_s']=x; d['burst']=None; o[q.strip()]=d
        E['scene_burn_%s_%s'%(n,k)]={'emitters':o}
bn=G['breakable_burn_controller_banner_01']['emitters']
for k,sel in(('fire',lambda q:'blue' not in q),('magic',lambda q:'blue' in q)):
    o={}
    for q,v in bn.items():
        if not sel(q): continue
        d=cp(v); d['rate_per_s']=(d.get('rate_per_s') or 0)/12; d['burst']=None; o[q.strip()]=d
    E['scene_burn_banner_%s'%k]={'emitters':o}
g['J']={'effects':E}; a=src.index("for e,f in J['effects'].items():"); exec(src[a:src.index('KITS_=0')],g); fx=g['out']
ok={l[4:] for l in fx if l[:2]=='C '}; note.append(('layers left out of fxg_scene',g['skip'])); note.append(('effects with nothing to show',sorted(set(E)-ok)))
open(DT+'fxg_scene.txt','w',newline='\n').write('\n'.join(fx)+'\n')
PLACES_=0
P=lambda t,off=0:'%.1f %.1f %.1f'%(t[0]*100,t[2]*100,t[1]*100-off); ax=lambda t:' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in(a[0],a[2],a[1])); ONE='1 0 0 0 1 0 0 0 1'
O={'Nexus':[],'Tutorial':[],'Boletaria':[]}; NM={'nex':'Nexus','tut':'Tutorial','bol':'Boletaria'}; A=pickle.load(open('sc_all.pkl','rb')); seen=set(); n=collections.Counter()
for x in A:
    if not x['t'] or not x['fx']: continue
    m=NM[x['map']]; off=48000 if m=='Nexus' else 0; p=x['t'][9:12]
    if 'candle_flame01' in x['fx'] and not(x['fl']&1 and not x['fl']&4):
        k=(m,*[round(v,3) for v in p])
        if k not in seen: seen.add(k); O[m].append('V %s %.3g'%(P(p,off),sum(x['s'])/3)); n[m+' candle flames']+=1
    q=re.search('red_dragon_impact_(resting|bol)',x['fx'])
    if q and ('sec08' in x['room'] or 'sec09' in x['room']): O[m].append('I %d %s'%(q[1]=='bol',P(p))); n['ground fires']+=1
    q=re.match(r'flowerpot flareup0?(\d)',x['n'] or '')
    if q: O[m].append('F %s %s %s'%(q[1],P(p),ax(x['t']))); n['flower pots']+=1
import lt_dump as L
SL=rd(B+'export_tut/slots.json'); seen=set()
for m,pat,want in(('Tutorial','worlds/m08_01_00_00/**/m08_01_everywhere.cgpr',r't2_torch_01|t1_brazier_0[12]|candle_01_[bcfgh]|firewood_log_01_9ccfa313|firewood_log_05_28f4972f'),('Boletaria','worlds/m02_00_00_00/**/m02_00_sec01_pit_shared.cgpr',r't2_torch_01|t2_stone_blocks_03_c')):
    for f in L.files(pat):
        for x in L.B.tree(f):
            for c in x.c:
                a,b,q=L.comp(c); z=re.search(r'/(%s)\.cmdl'%want,str(q))
                if a!='Model' or not z or x.n=='Simulated': continue
                t,s=L.B.xform(x); k=(z[1],*[round(v,2) for v in t[9:12]])
                if k in seen: continue
                seen.add(k); h=next((h for h in(m,'Tutorial','Boletaria') if os.path.exists(CO+'%s/SM/%s/%s/StaticMeshes/%s.uasset'%(h,z[1],z[1],z[1]))),None)
                if not h: note.append(('no mesh',z[1])); continue
                d=CO+'%s/SM/%s/%s/Materials'%(h,z[1],z[1]); ms=SL.get(z[1]) if h=='Tutorial' else [y[:-7] for y in sorted(os.listdir(d))]
                mp=[next(('/Game/%s/MI/%s'%(w,y) for w in(m,'Boletaria','Tutorial') if os.path.exists(CO+'%s/MI/%s.uasset'%(w,y))),'-') for y in ms]
                if '-' in mp: note.append(('no material',z[1],ms))
                O[m].append('T /Game/%s/SM/%s/%s/StaticMeshes/%s.%s %s %s %.4g %.4g %.4g %s'%(h,z[1],z[1],z[1],z[1],P(t[9:12]),ax(t),s[0],s[2],s[1],' '.join(mp))); n[m+' '+z[1]]+=1
for i,v in enumerate(rd(EX+'scene_break.json')['places']):
    k=v.get('fire') or v.get('magic')
    if not k: continue
    t=k[1]; b=v.get('brk'); s=lambda r:'- 0 0 0 %s 1'%ONE if not r else '%s %s %s %.3g'%(r[0],P(r[1][9:12]),ax(r[1]),sum(r[2])/3); O['Boletaria'].append('R %d %d %s %s'%(i,'static' in k[0],s(k).split(' ',1)[1],s(b))); n['breakable '+k[0].split('_')[-2]+(' + '+b[0] if b else '')]+=1
bo=O['Boletaria']; J=lambda who,c,t,l,e,bone='-',sp='L',p=(0,0,0),a=ONE,s=1:bo.append('J %s %d %.4g %.4g %s %s %s %s %s %.3g'%(who,c,t,l,e,bone,sp,P(p),a,s))
import clip_links as CL; from collections import namedtuple
RM=CL.Rooms('m02_00_00_00/**/*.cgpr'); LONG=3.
axM=lambda M: ' '.join('%g'%(round(float(v),4)+0.) for a in(M[0],M[2],M[1]) for v in(a[0],a[2],a[1]))
for c,L in CL.events('c5120_bluedragon').items():
    for e in L:
        for m in e['msg']:
            for h in RM.on(m):
                f=h.dst and h.act==CL.PLAY and RM.fx(h.dst[1])
                if f and f.startswith('tailhit'): t,q=RM.place(h.dst[1]); J('c5120',c,e['t']+h.delay,LONG,f,'-','W',t[9:12],ax(t))
for w in('o2121','o2122'):
    for e in CL.events(w)[1]:
        if not e['fx']: continue
        f=e['fx'].rsplit('.',1)[0]; dust=f.endswith('_dust'); J(w,1,e['t'],e['len'] or LONG,'scene_'+f,e['bone'] if dust else '-','L',(0,0,0) if dust else e['at'],axM(e['turn'].T))
GT=CL.Rooms('../cp11/objects/_cmn/o2221_gate_giant.cgpr'); g_=next(x for T in GT.T.values() for x in T if (GT.fx(x) or '').startswith('door_bottom_dust')); J('o2221',1,next(e['t'] for e in CL.events('o2221')[1] if e['msg']),LONG,GT.fx(g_),p=GT.place(g_)[0][9:12])
for ev,p_,x,y,m,d in RM.links:
    if y and m==CL.PLAY and (RM.fx(y[1]) or '').startswith('carcass_husk_destruction'):
        k=next((v['#b53fbd67'] for a,b,v in RM.comp(x) if b=='LegacyEventRelay'),None)
        if k: t,q=RM.place(y[1]); J('#%d'%k,-1,d,LONG,RM.fx(y[1]),'-','W',t[9:12],ax(t))
import fx2_dragon as Q, char_skel as K, glob
S=K.load(glob.glob(Q.D+'_cmn/*.cskl')[0]); H=K.world(K.mats(S['scale'][None],S['quat'][None],S['trans'][None]),S['parent'])[0][S['name'].index('c5130_head')]
for c,q_ in sorted(CL.breaths().items()):
    (t0,l),(l0,ll),(d0,dl)=q_['breath'],q_['light'],q_['hurt']; h,w,li=Q.poses(str(c)); r=[]
    for t in np.arange(t0,max(t0+l,l0+ll,d0+dl)+.1,.1):
        i=min(len(h)-1,int(round(t*30))); M=H@np.linalg.inv(h[i]); u=lambda p:(M@np.append(np.asarray(p)[:3],1))[:3]; a=u(h[i][:3,3]); b=u(li[i]@np.array([0,0,-16.,1])); y=b-a; y/=np.linalg.norm(y); q=u(li[i][:3,3]); z=u(w[i][:3,3]); U=lambda v:'%.4g %.4g %.4g'%(v[0],v[2],v[1]); r.append('%.4g %s %s %s'%(t,U(y),U(q*100),U(z*100)))
    bo.append('A c5130 %s %.4g %.4g %s %.4g %.4g %.4g %.4g %s %d '%(c,t0,l,'scene_'+q_['fx'],l0,ll,d0,dl,'%.4g %.4g %.4g'%(H[0,3]*100,H[2,3]*100,H[1,3]*100),len(r))+' '.join(r))
for c,L in sorted(CL.events('c5130_reddragon').items()):
    for e in L:
        for m in e['msg']:
            z=re.search(r'_fire_0(\d)$',m)
            if z and any(h.dst and (h.dst[1].n or '').startswith('flowerpot flareup') for h in RM.on(m)): bo.append('Z c5130 %d %.4g %.4g %s'%(c,e['t'],e['len'],z[1]))
        if e['track'].startswith('AudioLogic') and e['msg'] and e['msg'][0].endswith('_start'): bo.append('H c5130 %d %.5g %.5g %s'%(c,e['t'],e['len'],e['msg'][0][:-6]))
for ed,m in(('export_tut','Tutorial'),('export_bol','Boletaria')):
    for f in rd(B+ed+'/others.json')['fx']:
        if 'burn_controller_banner' in f.get('fx',''): O[m].append('N %s'%P(f['t'][9:12])); n[m+' banners']+=1
for m,l in O.items(): open(DT+'scene_%s.txt'%m,'w',newline='\n').write('\n'.join(l)+'\n'); print(m,len(l),dict(collections.Counter(x[0] for x in l)))
for k,v in sorted(n.items()): print('  ',v,k)
for x in note: print('!',x)
tx={l.split(' ')[1] for l in fx if l[:2]=='E '}; print('pictures missing',[t for t in tx if t[0] not in '@~' and not os.path.exists(CO+'Ds/fxp/T_%s.uasset'%t)]); md={t[1:] for t in tx if t[0]=='@'}; print('models',md)
