import sys,json,math,re,struct,hashlib,pickle,time
from fx2_place import *
import fx2_map as MP
from fx2_hlsl_m02_01 import FS as NEWF
for f in NEWF:
    if f.split('/')[-1] not in {x.split('/')[-1] for x in MP.F}: MP.F.append(f)
B_='E:/DemonsSouls/source/nexus_ue/export_fx2/'; OUTP=B_+'placements_m02_01.json'
SKIP=re.compile('breakable_|destroyable_|candle_flame|wind_visualizer|generic_dust_wood|destructible_')
SCRIPTED=re.compile('dragon_impact|boss_soul|player_condition')
def need():
    A=pickle.load(open('sc_m02_01.pkl','rb')); O=[]; left={}
    for x in A:
        f=x['fx'].split('/')[-1][:-5]
        if SKIP.search(f) or '_low' in x['room']: left[f]='skip rule'; continue
        if SCRIPTED.search(f) and x['other'] is not None: left[f]='started by the game or skinned on dead bodies'; continue
        if x['other'] is None or (x['room'].endswith('_everywhere') and x['up']): left[f]='carried by a creature ('+(x['up'][-1][1] if x['up'] else '?')+')'; continue
        O.append(x)
    import scene; C={}
    for room in {x['room'] for x in O}:
        Q=[]
        for n,fl_,par_,cs in PL.comps(room):
            t=None
            for h,q in cs:
                if h=='c1a69458': k=q.find(scene.T); t=list(struct.unpack_from('<12f',q,k+5)) if k>=0 else t
            for h,q in cs:
                if h=='bc448068':
                    m=re.search(rb'\$/[ -~]*?\.cprt',q)
                    if m: Q.append((n,m[0].decode(),t,{k:pval(v) for k,v in props(q)}))
        C[room]=Q
    for x in O:
        c=[q for q in C[x['room']] if q[0]==x['n'] and q[1]==x['fx']]; c=sorted(c,key=lambda q:math.dist(q[2][9:12],x['t'][9:12]) if q[2] else 9e9); x['par']=c[0][3] if c else None
    return O,left
if __name__=='__main__':
    np=min(3,int(sys.argv[1]) if len(sys.argv)>1 and sys.argv[1].isdigit() else 3); X,left=need(); J=load_(OUTP) or dict(_notes='as placements_m01.json; t: 3 axes then position, file axes, metres. map m02_01 (1-2, same world as 1-1, no offset)',configs={},placements=[],effects={}); J['placements']=[]; J['left_out']=left
    FX=load(); OLD={**load_(B_+'placements.json').get('configs',{}),**load_(B_+'placements_m01.json').get('configs',{}),**load_(B_+'placements_m08_02.json').get('configs',{})}; OLDE={**load_(B_+'placements_m08_02.json').get('effects',{}),**load_(B_+'placements_m01.json').get('effects',{})}
    jobs=[]; t0=time.time(); new=set()
    for f in sorted({x['fx'].split('/')[-1][:-5] for x in X}):
        if f in J['effects'] or f in FX: continue
        if f in OLDE: J['effects'][f]=OLDE[f]; continue
        E=emitters(f); J['effects'][f]=dict(file=next(q for q in MP.F if q.split('/')[-1]==f),parameters={k:(v[2] if len(v[2])>1 else r(v[2][0],6)) for k,v in table(E[0]).items()},emitters={})
        for e in E: jobs.append((('D',f,e['name']),(f,e['i'],(50.,50.,50.) if f in VIEWBOX else (1.,1.,1.),{},24)))
    for x in X:
        f=x['fx'].split('/')[-1][:-5]; sc=[abs(round(q,2)) or .01 for q in (x['s'] or [1,1,1])]; v=x['par'] or {}; key=hashlib.md5(json.dumps([f,sc,v],sort_keys=True).encode()).hexdigest()[:8]
        J['placements'].append(dict(map='m02_01',i=x['other'],room=x['room'],n=x['n'],fl=x['fl'],up=x['up'],fx=f,config=key,own_values=bool(v),t=[round(q,5) for q in x['t']],s=sc))
        if key not in new and key not in J['configs']:
            new.add(key)
            if key in OLD: J['configs'][key]=OLD[key]; continue
            J['configs'][key]=dict(fx=f,box_scale=sc,values=v,emitters={})
            for e in emitters(f): jobs.append((('C',key,e['name']),(f,e['i'],tuple(sc),v,14)))
    print('effects',len(J['effects']),'placements',len(X),'new configs',len(new),'reused',len([k for k in new if k in OLD]),'jobs',len(jobs),flush=True)
    if 'dry' in sys.argv: print(sorted({j[0][1] for j in jobs if j[0][0]=='D'})); print(left); sys.exit()
    with M.Pool(np,maxtasksperchild=20) as p:
        for n,((w,k,en),o) in enumerate(zip([j[0] for j in jobs],p.imap(sim,[j[1] for j in jobs],1))):
            if w=='C': J['configs'][k]['emitters'][en]={a:b for a,b in o.items() if b is not None}
            else: J['effects'][k]['emitters'][en]={**static(next(q for q in emitters(k) if q['name']==en)),**o}
            if n%10==0: print(n,round(time.time()-t0),'s',flush=True)
    save_(OUTP,J); print('done',round(time.time()-t0),'s')
