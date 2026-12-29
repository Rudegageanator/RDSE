import sys,os,json,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import enemy_export as E
from multiprocessing import Pool
PART={'m06_00':['c2110','c3120','c5100','c7100','c7131'],'m06_01':['c3100','c3130','c3131','c3132','c3133','c4050']}
LV=sys.argv[1] if len(sys.argv)>1 else 'm06_00'; OUT='E:/DemonsSouls/source/nexus_ue/export_%s/game/enemy/'%LV; E.OUT=OUT
E.CH['c2110']=dict(s='c2110_scaleminer_shirtpants',also=['c2110_scaleminer_noshirtshorts'],wb={'':'r_weapon'},mask=dict(c2110_pickaxe=(0,'order'),c2110_sack=(1,'order'),c2110_spear_small=(2,'order'),c2110_spear_large=(3,'order'),c2110_hammer=(4,'order')))
for c,s in dict(c3120='c3120_firelizard',c5100='c5100_armor_spider',c7100='c7100_filthyman',c7131='c7131_blacksmithed',c3100='c3100_rockworm',c3130='c3130_largebugbear',c3131='c3131_bugbear',c3132='c3132_flyingbugbear',c3133='c3133_smallbugbear',c4050='c4050_flamelurker').items(): E.CH[c]=dict(s=s)
def merge(c):
    s=open('E:/DemonsSouls/source/nexus_ue/tools/merge_moves.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/enemy/'"; assert a in s; s=s.replace(a,'E=%r'%OUT); s=re.sub(r"for c in '[^']*'\.split\(\)",'for c in %r'%[c],s)
    s=s.replace("open('E:/DemonsSouls/source/nexus_ue/export_bol/ds_jobs.json','w')","open(%r,'w')"%(OUT+c+'/job.json')); exec(compile(s,'merge_moves','exec'),{'__name__':'m'})
    return [x for x in json.load(open(OUT+c+'/job.json')) if x['name']==c][0]
def one(c): return c,E.safe(c)
if __name__=='__main__':
    L=sys.argv[2:] or PART[LV]; J=[]; ok=[]
    with Pool(2) as p:
        for c,r in p.imap(one,L,1):
            print(r,flush=True)
            if ' FAILED ' not in r: ok.append(c)
    for c in L:
        if c in ok: J.append(merge(c))
    old=json.load(open(OUT+'jobs.json')) if os.path.exists(OUT+'jobs.json') else []
    J=[x for x in old if x['name'] not in {j['name'] for j in J}]+J
    json.dump(J,open(OUT+'jobs.json','w'),indent=1); print(json.dumps(J))
