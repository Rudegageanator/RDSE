import os,sys,re,json,collections,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; LV=os.environ['LV']
AREA={'m02':['export_bol','export_b12','export_m02_02','export_m02_03'],'m03':['export_m03_00','export_m03_01','export_m03_02','export_m03_03'],
      'm04':['export_m04_00','export_m04_01','export_m04_02'],'m05':['export_m05_00','export_m05_01','export_m05_02'],'m06':['export_m06_00','export_m06_01','export_m06_02']}
base=lambda m:re.sub(r'\d+$','',re.sub(r'(_[0-9a-f]{8})+$','',m)).rstrip('_')
L=AREA[LV[:3]]; me='export_'+LV; prev=L[:L.index(me)]
S=json.load(open(R+me+'/scene.json')); [i.pop('in11',None) for i in S['inst']]
seen=collections.defaultdict(list)
for e in prev:
    f=R+e+'/scene.json'
    if not os.path.exists(f): print('not there yet',e); continue
    for i in json.load(open(f))['inst']:
        if 'x' in i or i.get('in11'): continue
        seen[(base(i['m']),tuple(np.round(np.array(i['t'][9:])*50).astype(int)))].append(i)
n=collections.Counter()
for i in S['inst']:
    if 'x' in i: continue
    k=(base(i['m']),tuple(np.round(np.array(i['t'][9:])*50).astype(int)))
    for j in seen.get(k,[]):
        if np.abs(np.array(i['t'])-np.array(j['t'])).max()<.02 and np.abs(np.array(i['s'])-np.array(j['s'])).max()<.01: i['in11']=1; n[i['r']]+=1; break
pid={'export_bol':'m02_00','export_b12':'m02_01'}; ids=[pid.get(e,e[7:]) for e in prev]
for i in S['inst']:
    if 'x' in i or i.get('in11'): continue
    if any(i['m'].startswith(p+'_') for p in ids) and re.search(r'_low(_|$)|vista_from',i['m']): i['in11']=1; n['far copy of a loaded part: '+i['r']]+=1
json.dump(S,open(R+me+'/scene.json','w')); print(LV,'shared with',prev,':',sum(n.values()),'pieces by room',n.most_common(20))
