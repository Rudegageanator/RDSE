import json,re,collections,math
B='E:/DemonsSouls/source/nexus_ue/'; J=json.load(open(B+'export_fx2/fx.json',encoding='utf8')); P=json.load(open(B+'export_fx2/placements.json',encoding='utf8'))
OT={e:json.load(open(B+'export_%s/others.json'%e,encoding='utf8'))['fx'] for e in('tut','bol')}
SOFT=lambda d:(lambda v:1e4/v if v>0 else 0)(d.get('soft_fade_cm') or 0)
def mm(x,d=(0,0)): return (x['min'],x['max']) if isinstance(x,dict) and x.get('min') is not None else d
num=lambda x:(x.get('mean') or 0) if isinstance(x,dict) else (x or 0)
MD=json.load(open('E:/DemonsSouls/source/nexus_ue/export_fx2/models.json'))
def model_rows(f,e,d,n,gap=1,drag=2,S=None):
    g=re.sub(r'_[0-9a-f]{8}$','',d['model'].split('/')[-1][:-5]); q=MD.get(f+'|'+e)
    if not q or re.search('^arrow_|spear|flaming_bottle',g): return None
    ax=0
    for a,j in((0,1),(1,3),(2,2)):
        if all(abs(m[a][a]-1)<.01 for m in q['first']): ax=j; break
    q0,q1=mm(d.get('model_turn_deg_per_s')); q0,q1=(0,0) if q1<1 else (q0,q1)
    if g.startswith('vfx_'): q0,q1=(q0,q1) if 'ivy' in g else (0,0)
    S=S or [mm((d.get('start_cm') or {}).get(a)) for a in 'xyz']; V=[mm((d.get('start_velocity_cm_s') or {}).get(a)) for a in 'xyz']; l0,l1=mm(d['life_s'],(1,1)); lm=num(d['life_s']) or 1; sd=mm(d.get('sideways_cm_over_life')); G=(1-math.exp(-drag*lm))/drag
    if sd[1]-sd[0]<.3*max(V[0][1]-V[0][0],V[1][1]-V[1][0])*G: V=[(0,0)]*3
    pk=max(max(z[1:]) for z in q['size']) or 1; mo=d['curves']; r=lambda t:min(mo,key=lambda k:abs(k['t']-t)).get('move') or [0,0,0]
    av=sum(q['peak'])/2 or 1; ks=[[z[0],1,1,1,z[1],z[3],z[2],*r(z[0])] for z in q['size']]
    row=[1,1,1,0,1,n,l0,l1,*[x for a in S for x in a],*[x for a in V for x in a],q['peak'][0]/av,q['peak'][1]/av,0,0,0,0,q0,q1,0,1,0,40,50,drag,-1,0,gap,len(ks)]+[x for k in ks for x in k]
    return ['E @'+g+' '+' '.join('%.4g'%float(x) for x in row),'Z %d'%ax]
def ripple_row(d,n,gap=1,drag=2,S=None):
    S=S or [mm((d.get('start_cm') or {}).get(a)) for a in 'xyz']; l0,l1=mm(d['life_s'],(1,1)); ks=[]; w=10; c=1
    for k in d['curves']:
        if 'w' in k: w=k['w']; c=sum(k['rgb'][:3])/3
        ks.append([k['t'],w,w,(k.get('op') or 0)*c,1,1,1,0,0,0])
    return 'E ~ '+' '.join('%.4g'%float(x) for x in [1,1,0,0,1,n,l0,l1,*[x for a in S for x in a],0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,1,0,25,30,drag,-1,0,gap,len(ks)]+[x for k in ks for x in k])
SM=json.load(open(B+'export_fx2/start_meshes.json',encoding='utf8'))['meshes']; NM=[0]
NOSHAPE={tuple(k.split('|')) for k,v in json.load(open(B+'out/meshread.json')).items() if v=='IGNORES SHAPE'}|{('m08_fire_braizer','fire large low')}
out=[]; skip=collections.Counter(); used=set(); tex=set()
def emit(cid,c,door=False):
    fx=J[c['fx']]; n0=len(out); out.append('C '+cid); bs=c.get('box_scale') or [1,1,1]; box=[bs[0]*50,bs[2]*50,bs[1]*50]; drag=(c.get('values') or {}).get('drag') or (fx.get('parameters') or {}).get('drag') or 2
    if re.search('boss_soul|portal|executioner|_reveal|crow_swarm',c['fx']): skip[c['fx']+' (scripted)']+=1; out.pop(); return
    if c['fx']=='generic_dustmote_emitter':
        d={**fx['emitters']['dustmotes'],**(c['emitters'].get('dustmotes') or {})}; v=c.get('values') or {}; k=max((q for q in d['curves'] if 'w' in q),key=lambda q:q['op']); t=d['texture'][:-4]; tex.add(t)
        out.append('D %s %d %.3g %.3g %.3g %.3g %.3g %.3g %.4g %.4g %.4g'%(t,int(v.get('total_particles_max_1000',1000)),k['w'],*k['rgb'],num(d['peak_opacity']) or k['op'],500,*box)); used.add(cid); return
    ems=dict(fx['emitters']); par=None
    for e,b in ems.items():
        d={**b,**(c['emitters'].get(e) or {})}; e=e.strip()
        if e in('parent','movement','movement '): par=d; continue
        if 'height field' in (d.get('pass_') or '') and 'icro' in e:
            lm=num(d['life_s']) or 1; n=num(d['rate_per_s'])*lm; gap=1
            if 0<n<1: gap=1/n; n=1
            if n>0: out.append(ripple_row(d,int(min(round(n),d['max_alive'])),gap,drag)); print('ripple',cid,e,n,gap)
            continue
        if d.get('model'):
            lm=num(d['life_s']) or 1; n=num(d['rate_per_s'])*lm; gap=1
            if d.get('child_of_parent') and par: n*=max(1,num(par['rate_per_s'])*(num(par.get('life_s')) or 1)+num(par.get('burst')))
            if 0<n<1: gap=1/n; n=1
            st=d.get('start_cm') or {}; S=[mm(st.get(a)) for a in 'xyz']; S=[(-box[i],box[i]) if max(abs(a),abs(b))>.55*box[i] and max(abs(a),abs(b))<=1.1*box[i] and box[i]>60 else (a,b) for i,(a,b) in enumerate(S)]; g=model_rows(c['fx'],e,d,int(min(round(n),d['max_alive'])),gap,drag,S); print('model',cid,e,n,gap,S)
            if g and n>0: out.extend(g)
            continue
        if not d.get('texture') or d.get('model'): skip[c['fx']+' / '+e+' (model)']+=1; continue
        t=d['texture'][:-4]
        dist='distortion' in (d.get('pass_') or '')
        if ('distort' in t and not dist) or 'height field' in (d.get('pass_') or '') or d.get('model'): continue
        if 'distort' in e.lower() and 'candle' not in c['fx'] and not dist: continue
        cu=[k for k in (d.get('curves') or []) if 'op' in k]; full=[k for k in cu if 'w' in k]
        if not full: skip[c['fx']+' / '+e]+=1; continue
        gap=1; l0,l1=mm(d['life_s'],(1,1)); lm=num(d['life_s']) or 1; r=num(d['rate_per_s']); bu=num(d.get('burst')); mx=d['max_alive']
        st=d.get('start_cm') or {}; S=[mm(st.get(a)) for a in 'xyz']; child=d.get('child_of_parent')
        if child and par:
            if par.get('start_mesh') and not d.get('start_mesh'): d={**d,'start_mesh':par['start_mesh']}
            pr=num(par['rate_per_s']); pl=num(par.get('life_s')) or 1; n=pr*(r*pl+bu)*lm; S=[mm((par.get('start_cm') or {}).get(a)) for a in 'xyz']
        else:
            n=r*lm
            if 0<n<1: gap=1/n; n=1
            elif n<=0: n=bu if bu and mx<=3 else 0
        if door: n=max(r*lm,num(d.get('burst')) if not isinstance(d.get('burst'),dict) or 'mean' in d['burst'] else 1)
        n=int(min(max(round(n),1 if n>0 else 0),mx,9000 if door else 1500))
        if n<=0: skip[c['fx']+' / '+e+' (one-shot)']+=1; continue
        S=[(-box[i],box[i]) if max(abs(a),abs(b))>.55*box[i] and max(abs(a),abs(b))<=1.1*box[i] and box[i]>60 else (a,b) for i,(a,b) in enumerate(S)]
        mi=-1; off=(0,0,0); w0='' if (c['fx'],e) in NOSHAPE and not child else d.get('start_mesh') or ''
        if '/vfx_m02_' in w0 and at.get(cid,(0,0,0))!=(0,0,0):
            q=SM[w0] if w0 in SM else next(v for k,v in SM.items() if k.split('/')[-1]==w0.split('/')[-1]); pts=next(v for v in q.values() if isinstance(v,list) and len(v)>20); ce=[sum(p[i] for p in pts)/len(pts) for i in range(3)]; pl=at[cid]
            if max(abs(ce[i]-pl[i]) for i in range(2))<1500: off=pl
            else: w0=''
        if w0:
            q=SM.get(d['start_mesh']) or next((v for k,v in SM.items() if k.split('/')[-1]==d['start_mesh'].split('/')[-1]),None)
            if q:
                pts=q if isinstance(q,list) else q.get('points_cm') or q.get('points') or next(v for v in q.values() if isinstance(v,list) and len(v)>20); pts=pts[::3]; mi=NM[0]; NM[0]+=1
                out.append('M '+' '.join('%.1f'%x for a in pts for x in ((a[0]-off[0])*bs[0],(a[1]-off[1])*bs[2],(a[2]-off[2])*bs[1]))); ms=max(abs(a[i]-off[i]) for a in pts for i in range(3))*max(bs)
                S=[(0,0)]*3
            else: skip[c['fx']+' / '+e+' (no start mesh)']+=1
        V=[mm((d.get('start_velocity_cm_s') or {}).get(a)) for a in 'xyz']; w=d['width_cm']; wv=((w['min'] or 0)/(w['mean'] or 1),(w['max'] or 1)/(w['mean'] or 1)) if w.get('mean') else (1,1)
        pk=max(k.get('w',0) for k in full) or 1; wv=tuple(x*(w['mean'] or pk)/pk if pk else x for x in wv)
        nf=re.search(r'depth_m\*([\d.e-]+) \+ (-?[\d.e-]+)',d.get('near_fade') or ''); na,nb=(float(nf[1]),float(nf[2])) if nf else (0,1)
        dl=d.get('distance_limit') or {}; d0,d1=(dl.get('full_up_to_m') or 60),(dl.get('none_from_m') or 80)
        f0,f1=mm(d.get('sheet_fps')); g0,g1=mm(d.get('first_frame')); q0,q1=mm(d.get('roll_deg_per_s')); face=d.get('faces_camera'); face=1 if door or face is None or face>.5 or d.get('lit_by_scene') else 0
        ks=[]; last=full[0]
        for k in cu:
            if 'w' in k: last=k
            s=k if 'w' in k else (full[0] if k['t']<=full[0]['t'] else last); rgb=s.get('rgb') or [1,1,1]; ks.append([k['t'],s['w'],s['h'],k['op'],*rgb[:3],*(k.get('move') or s.get('move') or [0,0,0])])
        if len(ks)>16: ks=ks[::2]+([ks[-1]] if len(ks)%2==0 else [])
        row=[d['cols'],d['rows'],int(bool(d.get('lit_by_scene'))),min(1,d.get('additive_share') or 0),face,n,l0,l1,*[x for a in S for x in a],*[x for a in V for x in a],*wv,f0,f1,g0,g1,q0,q1,na,nb,SOFT(d),d0,d1,drag,mi,ms if mi>=0 else 0,gap,len(ks)]+[x for k in ks for x in k]
        if door:
            q=sorted((float(a),b) for a,b in d['opacity_by_camera_distance'].items()); both='ulr' in e or 'card' in e
            if both: q=[(abs(a),b) for a,b in q]; q.sort()
            row+=[int('card' in e),int(both),len(q)]+[x for a in q for x in a]
        tex.add(t); out.append('E '+('%' if dist else '')+t+' '+' '.join('%.4g'%float(x) for x in row))
    if len(out)==n0+1: out.pop()
    else: used.add(cid)
at={}
for p in P['placements']: t=OT[p['map']][p['i']]['t']; at[p['config']]=(t[9]*100,t[11]*100,t[10]*100)
ids=sorted({p['config'] for p in P['placements']})
for cid in ids: emit(cid,P['configs'][cid])
n=0; seen=set()
for p in P['placements']:
    if p['config'] not in used or 'voidwalk' in p['fx'] and 0: continue
    f=OT[p['map']][p['i']]; assert f['n']==p['n'] or 1; t=f['t']; V=lambda a:(a[0],a[2],a[1])
    key=(p['map'],p['fx'],tuple(round(x) for x in t[9:12]));
    if key in seen or p['fl']&1 and not p['fl']&4: continue
    seen.add(key)
    out.append('P %s %s %.1f %.1f %.1f '%('Tutorial' if p['map']=='tut' else 'Boletaria',p['config'],t[9]*100,t[11]*100,t[10]*100)+' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in V(a))); n+=1
for k,d in json.load(open(B+'export_fx2/fogdoors.json',encoding='utf8')).items():
    if k[0]=='_' or 'seal_break' in k: continue
    J[k]={'emitters':{a:b for a,b in d['emitters'].items() if 'distortion' not in a}}; emit(k,{'fx':k,'emitters':{}},True); p=d['placement']; o=d['door_opening_cm']; l=d['light'][0]
    out.append('O %s %s '%(k,'Tutorial' if p['map'][:3]=='m08' else 'Boletaria')+' '.join('%.5g'%v for v in [*p['unreal_cm'],*p['front_direction_unreal'],o['width'],o['height'],l['candela'],*l['color_linear'],l['range_cm'],l['pos_cm'][2]]))
open(B+'NexusUE/Content/Ds/Data/fxp.txt','w',newline='\n').write('\n'.join(out)+'\n'); json.dump(sorted(tex),open(B+'export_fx2/used_tex.json','w'))
print('configs',len(used),'placements',n,'lines',len(out),'pictures',len(tex)); print('skipped',dict(skip))
