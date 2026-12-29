import sys,os,json,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import enemy_export as E
from multiprocessing import Pool
R='E:/DemonsSouls/source/nexus_ue/'
WHERE={'m03_01':['c3030','c4020','c4021','c4022','c5031','c5040'],'m03_02':['c2120','c2130','c3071','c4010','c5110','c6020'],'m03_03':['c5030']}
SC=dict(c3030='c3030_doubledwinghawk',c4020='c4020_goldenskeleton',c4021='c4021_silverskeleton',c4022='c4022_blackskeleton',c5031='c5031_stormbeast',c5040='c5040_adjudicator',
        c2120='c2120_shadowlurkermale',c2130='c2130_shadowlurkerfemale',c3071='c3071_phosphorescentslug',c4010='c4010_reaper',c5110='c5110_primevaldemon',c6020='c6020_oldhero',c5030='c5030_stormking')
LV={c:lv for lv,L in WHERE.items() for c in L}
for c,s in SC.items(): E.CH[c]=dict(s=s)
E.CH['c4020']['wb']={'sword':'r_weapon'}; E.CH['c4021']['wb']={'sword':'r_weapon'}; E.CH['c4022']['wb']={'l_katana':'l_weapon','r_katana':'r_weapon'}; E.CH['c4010']['wb']={'scythe':'r_weapon'}
def out(c): return R+'export_%s/game/enemy/'%LV[c]
def one(c): E.OUT=out(c); return c,E.safe(c)
def merge(c):
    O=out(c); s=open('E:/DemonsSouls/source/nexus_ue/tools/merge_moves.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/enemy/'"; assert a in s; s=s.replace(a,'E=%r'%O); s=re.sub(r"for c in '[^']*'\.split\(\)",'for c in %r'%[c],s)
    s=s.replace("open('E:/DemonsSouls/source/nexus_ue/export_bol/ds_jobs.json','w')","open(%r,'w')"%(O+c+'/job.json')); exec(compile(s,'merge_moves','exec'),{'__name__':'m'})
    return [x for x in json.load(open(O+c+'/job.json')) if x['name']==c][0]
if __name__=='__main__':
    L=sys.argv[1:] or list(SC); ok=[]
    for c in L: os.makedirs(out(c),exist_ok=True)
    with Pool(2) as p:
        for c,r in p.imap(one,L,1):
            print(r,flush=True)
            if ' FAILED ' not in r: ok.append(c)
    for lv,W in WHERE.items():
        f=R+'export_%s/game/enemy/jobs.json'%lv; J=json.load(open(f)) if os.path.exists(f) else []
        for c in W:
            if c in ok: J=[j for j in J if j['name']!=c]+[merge(c)]
        if J: json.dump(J,open(f,'w'),indent=1); print(lv,'jobs',[j['name'] for j in J],flush=True)
