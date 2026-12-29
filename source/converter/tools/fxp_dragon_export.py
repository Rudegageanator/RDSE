import json,os,re,sys,glob,collections,numpy as np
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']; os.chdir(B+'out'); import cmsh
M=json.load(open(B+'export_fx2/placements_m08_02.json',encoding='utf8')); DD='E:/DemonsSouls/data/textures_dds/'; MAP='TutorialDragon'
SP=B+'export_fx2/start_meshes_m08_02.json'; S={}; rng=np.random.default_rng(1)
for f in M['effects'].values():
    for o in f['emitters'].values():
        m=o.get('start_mesh'); b=m and m.split('/')[-1]
        if not m or b in S: continue
        d=m.replace('$/','E:/DemonsSouls/data/models/').rsplit('/',1)[0]; q=d+'/_cmn/'+b
        if not os.path.exists(q): print('no surface',m); continue
        a=cmsh.read(q); p=a['pos'].astype(float); t=a['idx'].reshape(-1,3); A,C,D=p[t[:,0]],p[t[:,1]],p[t[:,2]]; ar=np.linalg.norm(np.cross(C-A,D-A),axis=1)/2; k=rng.choice(len(t),300,p=ar/ar.sum()); u=rng.random((300,2)); fl=u.sum(1)>1; u[fl]=1-u[fl]; x=A[k]+(C[k]-A[k])*u[:,:1]+(D[k]-A[k])*u[:,1:]
        S[b]=dict(file=q,triangles=len(t),area_m2=round(float(ar.sum()),2),points_cm=[[round(float(v)*100,1) for v in(w[0],w[2],w[1])] for w in x]); print('surface',b,len(t),S[b]['area_m2'])
json.dump(dict(meshes=S),open(SP,'w'),separators=(',',':'))
src=open(B+'tools/fxp_export.py',encoding='utf8').read(); head=src[:src.index('\nat={}')]
assert "'/vfx_m02_' in w0" in head and 'executioner|' in head
head=head.replace('executioner|','').replace('pts=pts[::3]; ','')
assert 'pts[::3]' not in head
have={}; cur=None
for l in open(B+'NexusUE/Content/Ds/Data/fxp.txt'):
    w=l.split(' ')
    if w[0]=='C': cur=w[1].strip(); have.setdefault(cur,0)
    elif w[0] in('E','D') and cur: have[cur]+=1
g={'__file__':B+'tools/fxp_export.py'}; exec(head,g); g['J']={**g['J'],**M['effects']}; g['SM']={**g['SM'],**S}
PL=[p for p in M['placements'] if not(p['fl']&1 and not p['fl']&4)]; off=collections.Counter(p['fx'] for p in M['placements'] if p['fl']&1 and not p['fl']&4)
g['at']={p['config']:(p['t'][9]*100,p['t'][11]*100,p['t'][10]*100) for p in PL}; g['out'].append('# '+MAP+' (m08_02_00_00): meshes counted from here')
for c in sorted({p['config'] for p in PL}):
    if c in have:
        if have[c]: g['used'].add(c)
        print('config',c,'already in fxp.txt, layers',have[c]); continue
    g['emit'](c,M['configs'][c])
n=collections.Counter(); seen=set(); V=lambda a:(a[0],a[2],a[1])
for p in PL:
    t=p['t']; k=(p['fx'],tuple(round(x,1) for x in t[9:12]))
    if p['config'] not in g['used'] or k in seen: n['left out '+p['fx']]+=1; continue
    seen.add(k); n[p['fx']]+=1
    g['out'].append('P %s %s %.1f %.1f %.1f '%(MAP,p['config'],t[9]*100,t[11]*100,t[10]*100)+' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in V(a)))
open(B+'NexusUE/Content/Ds/Data/fxp_%s.txt'%MAP,'w',newline='\n').write('\n'.join(g['out'])+'\n')
print(MAP,sum(v for k,v in n.items() if k[:4]!='left'),dict(n)); print('   switched off (flag 1 without 4)',dict(off)); print('   skipped layers',dict(g['skip']))
print('   lines',collections.Counter(l.split(' ')[0] for l in g['out']))
need=[t for t in sorted(g['tex']) if not os.path.exists(B+'NexusUE/Content/Ds/fxp/T_%s.uasset'%t)]
import fx2_png
for t in need:
    if not os.path.exists(B+'export_fx2/'+t+'.png'):
        q=glob.glob(DD+'**/'+t+'.dds',recursive=True); print('picture',t,bool(q) and fx2_png.dds(q[0],B+'export_fx2/'+t+'.png')[0].size)
json.dump(need,open(B+'export_fx2/used_tex_m08_02.json','w')); print('pictures to import',need)
