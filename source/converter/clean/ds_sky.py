import os,sys,re,json,math
H_=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H_,os.path.join(H_,'..','tools')]
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; SCR='E:/DemonsSouls/data/other/scripts/'; WID={'Storms':'m03','Latria':'m04','Valley':'m05','Stonefang':'m06'}
FAR=200000.*.9
V=lambda a:(a[0],a[2],a[1])
def raw(x): return b''.join(c.b[c.o:c.e] for c in x.c)
def lists(w):
    import brk_props as P
    f=SCR+'worlds/%s/_cmn/%s_everywhere.cgpr'%(WID[w],WID[w]); o={}
    if os.path.exists(f):
        for x in P.tree(f):
            for m in set(re.findall(rb'(sky_\w+)\.cgpr',raw(x))): o.setdefault(m.decode(),P.xform(x)[0])
    return list(o.items())
def sky_extra(w):
    import brk_props as P, b12_scene as B, bol_scene as S, cmsh, conv_level as CL, ds_surf as SU, ds_water as WA
    f=R+'export_light/sky_%s/sky.json'%w
    if w not in WID or not os.path.exists(f): return []
    J=json.load(open(f)); d=J['dome']; want={q['ent']:q for q in J['parts'] if not(q['cmat']==d['cmat'] and q['ent']==d['ent']) and q['ent']!='ground_base'}; o=[]
    for name,pf in lists(w) if want else ():
        g=SCR+'sky/_cmn/%s.cgpr'%name
        if not os.path.exists(g): continue
        for x in P.tree(g):
            q=want.get(x.n)
            if q is None or q['model'].encode() not in raw(x): continue
            del want[x.n]; t,s=P.xform(x); mix=WA.head(q['cmat'])['mix']; m=cmsh.read(S.res(q['mesh'],'models')); c=(m['pos'].min(0)+m['pos'].max(0))/2; turn=CL.turn(V(t[0:3]),V(t[6:9]),V(t[3:6])); nm=re.sub(r'[^a-z0-9_]','_',x.n.lower()); nm=nm if nm.startswith('sky_') else 'sky_'+nm
            rnd=mix!=2
            r=WA.lifted(q['cmat']); rnd='round' in r.get('notes',()) if 'why' not in r else rnd
            if rnd: k=FAR/(100*float(np.linalg.norm(c))); o.append(dict(name=nm,model=q['model'],at=(0.,0.,0.),turn=turn,scale=(k,)*3,round=True,sort=1+len([y for y in o if y['round']])))
            else: at=[(pf[9+i]+t[9+i])*100 for i in range(3)]; o.append(dict(name=nm,model=q['model'],at=tuple(V(at)),turn=turn,scale=tuple(V(s)),round=False,sort=0))
    if want: print('sky of',w,': not placed',sorted(want))
    ORDER={'moon':1,'bloom':2,'glow':2,'clouds':3}
    for q in o:
        if q['round']: q['sort']=max([v for k,v in ORDER.items() if k in q['name'] and not(k=='moon' and ('bloom' in q['name'] or 'cloud' in q['name']))] or [1])
    return o
def sun(w):
    for l in open(R+'NexusUE/Content/Ds/Data/look_%s.txt'%w,encoding='utf8'):
        if l.startswith('U '): a=[-float(v) for v in l.split()[5:8]]; n=math.sqrt(sum(v*v for v in a)); return tuple(v/n for v in a)
    return (0.,0.,1.)
if __name__=='__main__':
    for w in sys.argv[1:] or WID:
        print(w,'sun',[round(v,4) for v in sun(w)]); [print('  ',q) for q in sky_extra(w)]
