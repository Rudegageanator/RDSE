import sys,os,json,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import enemy_export as E
from multiprocessing import Pool
OUT='E:/DemonsSouls/source/nexus_ue/export_b12/game/enemy/'; E.OUT=OUT
E.CH['c2080']=dict(s='c2080_fatofficial_v01',wb={'':'r_weapon'},mask=dict(c2080_axe=(0,'sure'),c2080_cane=(1,'sure')))
E.CH['c3010']=dict(s='c3010_dog')
TK='$/characters/c5010_towerknight/****/c5010_towerknight'
E.CH['c5010']=dict(s='c5010_g12',mask=dict(calf_r_top=(0,'order'),calf_r_bottom=(1,'order'),calf_l_top=(2,'order'),calf_l_bottom=(3,'order')))
_s=E.script
def script(n):
    if n!='c5010_g12': return _s(n)
    b=[('body',TK+x+'.cmdl') for x in('','_dynamic_parts','_innerskirt_cloth_display')]
    for a,c in(('r','top'),('r','bottom'),('l','top'),('l','bottom')): b+=[('calf_%s_%s'%(a,c),TK+'_%s_%s_calfarmor_instalod0.cmdl'%(a,c)),('fall_%s_%s'%(a,c),TK+'_%s_%s_calfarmor_dynamic_instalod0.cmdl'%(a,c))]
    return b
E.script=script
def merge(c):
    s=open('E:/DemonsSouls/source/nexus_ue/tools/merge_moves.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/enemy/'"; assert a in s; s=s.replace(a,'E=%r'%OUT); s=re.sub(r"for c in '[^']*'\.split\(\)",'for c in %r'%[c],s)
    s=s.replace("open('E:/DemonsSouls/source/nexus_ue/export_bol/ds_jobs.json','w')","open(%r,'w')"%(OUT+c+'/job.json')); exec(compile(s,'merge_moves','exec'),{'__name__':'m'})
    j=[x for x in json.load(open(OUT+c+'/job.json')) if x['name']==c][0]; return j
def one(c): r=E.safe(c); return c,r
if __name__=='__main__':
    L=sys.argv[1:] or ['c2080','c3010','c5010']; J=[]
    with Pool(3) as p:
        for c,r in p.imap(one,L,1): print(r,flush=True)
    for c in L: J.append(merge(c))
    json.dump(J,open(OUT+'jobs.json','w'),indent=1); print(json.dumps(J))
