import sys,os,json,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import enemy_export as E
from multiprocessing import Pool
R='E:/DemonsSouls/source/nexus_ue/'
WHERE={'m05_00':['c2100','c2101','c3060','c3180','c5090','c7110'],'m05_01':['c3070','c3080','c3090','c5080'],'m05_02':['c6040','c6041']}
SC=dict(c2100='c2100_depravedones',c2101='c2101_giantdepravedones',c3060='c3060_rat',c3180='c3180_gianttick',c5090='c5090_leechmonger',c7110='c7110_filthywoman',
        c3070='c3070_slug',c3080='c3080_poisonjellyfish',c3090='c3090_giantmosquito',c5080='c5080_dirtcolossus',c6040='c6040_maidenastraea',c6041='c6041_plaguebaby')
LV={c:lv for lv,L in WHERE.items() for c in L}
for c,s in SC.items(): E.CH[c]=dict(s=s)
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
