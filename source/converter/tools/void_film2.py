import sys,os,json,re,struct,math; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'out'); os.chdir(R+'out'); import lt_lights as Q
f=json.load(open(R+'export_void/film/film.json'))['films']['80000']; L=json.load(open(R+'export_void/film/film.json'))
S=lambda v:' '.join('%.6g'%float(x) for x in v); END=f['length']; lamp=[]
SIG={q['broadcast']:q['time'] for q in f['signals'] if not q['cut_off']}; W={int(m[1]):(a,SIG[k+'_off']) for k,a in SIG.items() for m in [re.match(r'scn080000_a(\d{4})_',k)] if m and k+'_off' in SIG}; PORTAL=SIG['vfx_voidwalk_portalstart']
pos={(l['name'],l['shot']):l for l in f['lights']}
RAW=open('E:/DemonsSouls/data/other/scripts/worlds/m08_00_00_00/m08_00_void/_cmn/m08_00_void.cgpr','rb').read()
def keys(h):
    i=RAW.find(bytes.fromhex(h[4:])[:100]); b=RAW[i:i+7+24*RAW[i+3]]; return [[round(x,4) for x in struct.unpack_from('<2f',b,7+24*i)] for i in range(b[3])]
for r in Q.rows('m08_00'):
    if 'void' not in r['room'] or not (r['cut'] or r['name'].startswith('Spot_portal')) : continue
    cv=[]; on,off=(PORTAL,END)
    if r['cut']: sh=int(r['path'][5:9]); on,off=W[sh]; p=pos[(r['name'],sh)]; at=p['pos']; d=[-x for x in p['axis_y']]
    else: continue
    if r['uses_evaluators']: cv=keys(r['E']['ColorEvaluator']['#0f48b208']['#a6d90da4'])
    col=r['color'] or [1,1,1]; cone=r['cone'] or 90; pen=r['penumbra'] or 10; fall={None:0,'#58e3fbf7':1}.get(r.get('att'),0); ex=r.get('excl') or []
    lamp.append([on,off,'L 1 %d %d %d 0 %s %s'%(fall,bool(r.get('shadow')),bool(r.get('fog')),S([*at,*d,*col,r['candela'],r['range_m']*100,cone/2,max(0,(cone-pen)/2),0,0,0,0]),r['name']),cv,int('ExcludeCharacter' in ex)]); print(lamp[-1][:2],lamp[-1][2],'keys',cv[:14],ex)
fx=[]
for e in f['effects']:
    if e.get('cut_off') or 'effect' not in e: continue
    o=e['offset']; fx.append([e['time'],e['effect'][:-5],o[0]*100,o[2]*100,o[1]*100,e['seconds'],e.get('scale'),e.get('turn_deg')]); print(fx[-1])
lg=[(e['time'],e['legacy_effect'],e['at']) for e in f['effects'] if 'legacy_effect' in e and not e['cut_off']]; step=[t for t,i,_ in lg if i==38000]; print('steps',step)
rd=lambda v,n=2:[round(x,n) for x in v]
N=dict(len=f['length'],shots=[dict(s=s['start'],l=s['length'],cam=[c[:11] for c in s['cam']]) for s in f['shots']],
 act=[dict(m=a['model'],a=a['asset'],s=a['start'],l=a['length'],p=a['pos'],r=0,**({'path':[p[1:] for p in a['path']]} if 'path' in a else {})) for a in f['actors'] if 'asset' in a],
 fade=[[int(x['kind']=='out'),x['time'],x['seconds']] for x in f['fades'] if not x['cut_off']],snd=[[os.path.basename(x['wav']),x['time']] for x in f['sounds'] if 'wav' in x],lamp=lamp,fx=fx,step=step,portal=PORTAL)
P=R+'NexusUE/Content/Ds/Data/film.json'; J=json.load(open(P)); J['80000']=N; json.dump(J,open(P,'w')); print('written',list(J),os.path.getsize(P)>>10,'KB')
print([ (a['a'][-8:],a['p'],a.get('path') and len(a['path'])) for a in N['act']])
import clip_links as CL; RM=CL.Rooms('m08_00_00_00/m08_00_void/_cmn/m08_00_void.cgpr'); TH={x.n:x for T in RM.T.values() for x in T}
def at(n): t,q=RM.place(TH[n]); return [round(v*100,1) for v in(t[9],t[11],t[10])],t,q
ax2=lambda t:[round(v,4)+0. for a in(t[0:3],t[6:9]) for v in(a[0],a[2],a[1])]
door,td,qd=at('portalSkin'); back,tb,qb=at('White BG Plane'); foot=at('footfog')[0]; show=at('potalRevealParticles')[0]
HIGH=30000; lux=next(q['Brightness'] for a,b,v in RM.comp(TH['DirectionalBoxLight']) if a=='Light' for q in v.values() if isinstance(q,dict) and 'Brightness' in q)
N['lamp'].append([0,END,'L 1 0 0 1 0 %s Box_down'%S([(door[0]+foot[0])/2,(door[1]+foot[1])/2,foot[2]+HIGH,0,0,-1,1,1,1,lux*(HIGH/100)**2,3*HIGH,50,49,0,0,0,0]),[],0])
N['body']=[['/Game/Ds/void/SM_portal',*door,*ax2(td),qd[0],qd[2],qd[1],PORTAL],['/Game/Ds/void/SM_plane',*back,*ax2(tb),round(qb[0],4),round(qb[2],4),round(qb[1],4),PORTAL]]
N['fx']+= [[0,'scn080000_voidwalk_footfog',*foot,0,None,None],[PORTAL,'scn080000_voidwalk_portal_reveal',*show,0,None,None],[PORTAL,'scn080000_voidwalk_portal_loop',*door,0,None,None]]
N['sub']=json.load(open(R+'export_void/film/sub.json')) if os.path.exists(R+'export_void/film/sub.json') else []
J['80000']=N; json.dump(J,open(P,'w')); print('with the portal, box light and',len(N['sub']),'subtitles')
