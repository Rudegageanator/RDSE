import json,os,re,sys,glob,shutil,collections,numpy as np
B='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[B+'tools',B+'out']; os.chdir(B+'out'); import cmsh
M=json.load(open(B+'export_fx2/placements_m02_01.json',encoding='utf8')); DD='E:/DemonsSouls/data/textures_dds/'; MAP='Boletaria'
FP=B+'NexusUE/Content/Ds/Data/fxp_%s.txt'%MAP; MARK='# 1-2 (m02_01_00_00): from here written by tools/fxp_b12_export.py'
BK=B+'out/bak_fight/fxp_Boletaria_before_b12.txt'
if not os.path.exists(BK): shutil.copyfile(FP,BK); print('backup',BK)
old=open(FP,encoding='utf8').read().split('\n')
if MARK in old: old=old[:old.index(MARK)]
while old and not old[-1].strip(): old.pop()
SP=B+'export_fx2/start_meshes_m02_01.json'; S={}; rng=np.random.default_rng(1)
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
have={}
for L in(open(B+'NexusUE/Content/Ds/Data/fxp.txt',encoding='utf8').read().split('\n'),old):
    cur=None
    for l in L:
        w=l.split(' ')
        if w[0]=='C': cur=w[1].strip(); have.setdefault(cur,0)
        elif w[0] in('E','D') and cur: have[cur]+=1
nm0=sum(1 for l in old if l.startswith('M '))
bol=collections.defaultdict(list)
P0=json.load(open(B+'export_fx2/placements.json',encoding='utf8')); OT=json.load(open(B+'export_bol/others.json',encoding='utf8'))['fx']
for p in P0['placements']:
    if p['map']=='bol': bol[p['fx']].append(OT[p['i']]['t'][9:12])
for p in json.load(open(B+'export_fx2/placements_m01.json',encoding='utf8'))['placements']:
    if p['map']=='bol': bol[p['fx']].append(p['t'][9:12])
g={'__file__':B+'tools/fxp_export.py'}; exec(head,g); g['J']={**g['J'],**M['effects']}; g['SM']={**g['SM'],**S}; g['NM'][0]=nm0
PL=[p for p in M['placements'] if not(p['fl']&1 and not p['fl']&4)]; off=collections.Counter(p['fx'] for p in M['placements'] if p['fl']&1 and not p['fl']&4)
g['at']={p['config']:(p['t'][9]*100,p['t'][11]*100,p['t'][10]*100) for p in PL}; g['out'].append(MARK)
reuse=collections.Counter()
for c in sorted({p['config'] for p in PL}):
    if c in have:
        if have[c]: g['used'].add(c)
        reuse['layers' if have[c] else 'none']+=1; print('config',c,'already defined, layers',have[c]); continue
    g['emit'](c,M['configs'][c])
n=collections.Counter(); seen=set(); V=lambda a:(a[0],a[2],a[1])
for p in PL:
    t=p['t']; k=(p['fx'],tuple(round(x,1) for x in t[9:12]))
    if any(max(abs(a-b) for a,b in zip(q,t[9:12]))<.5 for q in bol.get(p['fx'],())): n['1-1 has it '+p['fx']]+=1; continue
    if p['config'] not in g['used'] or k in seen: n['left out '+p['fx']]+=1; continue
    seen.add(k); n[p['fx']]+=1
    g['out'].append('P %s %s %.1f %.1f %.1f '%(MAP,p['config'],t[9]*100,t[11]*100,t[10]*100)+' '.join('%.4f'%v for a in(t[0:3],t[6:9],t[3:6]) for v in V(a)))
open(FP,'w',encoding='utf8',newline='\n').write('\n'.join(old+g['out'])+'\n')
print(MAP,'1-2 placed',sum(v for k,v in n.items() if not k.startswith(('left','1-1'))),dict(n)); print('   switched off (flag 1 without 4)',dict(off)); print('   skipped layers',dict(g['skip'])); print('   configs already defined',dict(reuse),'1-1 lines kept',len(old),'meshes before',nm0)
print('   lines added',collections.Counter(l.split(' ')[0] for l in g['out']))
need=[t for t in sorted(g['tex']) if not os.path.exists(B+'NexusUE/Content/Ds/fxp/T_%s.uasset'%t)]
import fx2_png
for t in need:
    if not os.path.exists(B+'export_fx2/'+t+'.png'):
        q=glob.glob(DD+'**/'+t+'.dds',recursive=True); print('picture',t,bool(q) and fx2_png.dds(q[0],B+'export_fx2/'+t+'.png')[0].size)
json.dump(need,open(B+'export_fx2/used_tex_m02_01.json','w')); print('pictures to import',need)
