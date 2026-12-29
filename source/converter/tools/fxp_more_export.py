import json,os,re,sys,glob,collections,numpy as np
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']; os.chdir(B+'out'); import cmsh
M=json.load(open(B+'export_fx2/placements_m01.json',encoding='utf8')); DD='E:/DemonsSouls/data/textures_dds/'
SP=B+'export_fx2/start_meshes_m01.json'; S={}; rng=np.random.default_rng(1)
for f in M['effects'].values():
    for o in f['emitters'].values():
        m=o.get('start_mesh'); b=m and m.split('/')[-1]
        if not m or b in S: continue
        d=m.replace('$/','E:/DemonsSouls/data/models/').rsplit('/',1)[0]; q=d+'/_cmn/'+b
        if not os.path.exists(q): print('no surface',m); continue
        a=cmsh.read(q); p=a['pos'].astype(float); t=a['idx'].reshape(-1,3); A,C,D=p[t[:,0]],p[t[:,1]],p[t[:,2]]; ar=np.linalg.norm(np.cross(C-A,D-A),axis=1)/2; k=rng.choice(len(t),300,p=ar/ar.sum()); u=rng.random((300,2)); fl=u.sum(1)>1; u[fl]=1-u[fl]; x=A[k]+(C[k]-A[k])*u[:,:1]+(D[k]-A[k])*u[:,1:]
        S[b]=dict(file=q,triangles=len(t),area_m2=round(float(ar.sum()),2),points_cm=[[round(float(v)*100,1) for v in(w[0],w[2],w[1])] for w in x]); print('surface',b,len(t),S[b]['area_m2'])
json.dump(dict(meshes=S),open(SP,'w'),separators=(',',':'))
PM={'667b20b1':150,'229873cd':10,'3199b47f':500,'9355ef7a':10,'05f18ecb':6}
for c,r in PM.items():
    v=M['configs'][c]; o=M['effects'][v['fx']]['emitters']['parent']; a=S[o['start_mesh'].split('/')[-1]]['area_m2']; l=v['emitters']['parent']['life_s']['mean']; v['emitters']['parent'].update(rate_per_s=min(r*a,o['max_alive']/l),burst=0)
for c,v in M['configs'].items():
    for n in {'water_dripping_with_controls':('drips','drips round'),'souls_executioner_pit_01':('1_Parent_Orb_Yellow',)}.get(v['fx'],()):
        o=M['effects'][v['fx']]['emitters'][n]; x=v['emitters'].setdefault(n,{}); l=(x.get('life_s') or o['life_s'])['mean']; x.update(rate_per_s=min((v.get('values') or {}).get('emit_number') or o['max_alive'],o['max_alive'])/l,burst=0)
src=open(B+'tools/fxp_export.py',encoding='utf8').read(); head=src[:src.index('\nat={}')]
assert "'/vfx_m02_' in w0" in head and 'executioner|' in head
head=head.replace('executioner|','').replace('pts=pts[::3]; ','')
assert 'pts[::3]' not in head
NAME={'nex':'Nexus','tut':'Tutorial','bol':'Boletaria'}; tex=set(); have=set()
HAVE={}; _cur=None
for _l in open(B+'NexusUE/Content/Ds/Data/fxp.txt'):
    _w=_l.split(' ')
    if _w[0]=='C': _cur=_w[1].strip(); HAVE.setdefault(_cur,0)
    elif _w[0] in('E','D') and _cur: HAVE[_cur]+=1
for l in open(B+'NexusUE/Content/Ds/Data/fxp.txt'):
    w=l.split(' ')
    if w[0]=='P': have.add((w[1],w[2].split('_')[0],*[round(float(v)/5) for v in w[3:6]]))
for mp,Map in NAME.items():
    g={'__file__':B+'tools/fxp_export.py'}; exec(head,g); g['J']={**g['J'],**{k:v for k,v in M['effects'].items()}}; g['SM']={**g['SM'],**S}
    PL=[p for p in M['placements'] if p['map']==mp and not re.search('sec10_beach|sec12_oldone',p['room']) and p['fx']!='crow_swarm' and not(p['fl']&1 and not p['fl']&4)]
    g['at']={p['config']:(p['t'][9]*100,p['t'][11]*100,p['t'][10]*100) for p in PL}; g['out'].append('# more: meshes counted from here')
    for c in sorted({p['config'] for p in PL}):
        if c in HAVE:
            if HAVE[c]: g['used'].add(c)
            print('config',c,'already in fxp.txt, layers',HAVE[c]); continue
        g['emit'](c,M['configs'][c])
    n=collections.Counter(); seen=set(); V=lambda a:(a[0],a[2],a[1])
    for p in PL:
        t=p['t']; k=(p['fx'],tuple(round(x,1) for x in t[9:12]))
        if p['config'] not in g['used'] or k in seen: n['left out '+p['fx']]+=1; continue
        seen.add(k); n[p['fx']]+=1
        g['out'].append('P %s %s %.1f %.1f %.1f '%(Map,p['config'],t[9]*100,t[11]*100,t[10]*100-(48000 if mp=='nex' else 0))+' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in V(a)))
    open(B+'NexusUE/Content/Ds/Data/fxp_%s.txt'%Map,'w',newline='\n').write('\n'.join(g['out'])+'\n'); tex|=g['tex']; print(Map,sum(v for k,v in n.items() if k[:4]!='left'),dict(n)); print('   skipped layers',dict(g['skip']))
for f in('scene_fx.json','dragon_fx.json'):
    if os.path.exists(B+'export_fx2/'+f):
        for e in json.load(open(B+'export_fx2/'+f,encoding='utf8'))['effects'].values():
            for o in e['emitters'].values():
                t=(o.get('texture') or '')[:-4]
                if t and 'distort' not in t and not o.get('model') and any('w' in c for c in o.get('curves') or []): tex.add(t)
need=[t for t in sorted(tex) if not os.path.exists(B+'NexusUE/Content/Ds/fxp/T_%s.uasset'%t)]
import fx2_png
for t in need:
    if not os.path.exists(B+'export_fx2/'+t+'.png'):
        q=glob.glob(DD+'**/'+t+'.dds',recursive=True); print('picture',t,bool(q) and fx2_png.dds(q[0],B+'export_fx2/'+t+'.png')[0].size)
json.dump(need,open(B+'export_fx2/used_tex_more.json','w')); print('pictures to import',need)
