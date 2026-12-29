import sys,os,re,json,math,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out')
import lt_dump as L,lt_vol as V,lt_lights as Q
V.WORLD['m08_02']=['worlds/m08_02_00_00/**/*.cgpr']; Q.G['m08_02']='worlds/m08_02_00_00/**/*.cgpr'
s=open(R+'out/lt_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("LEV={'m08_00'","LEV={'m08_02':('m08_02','worlds/m08_02_00_00/**/*.cgpr',['m08_02_00_00'])}\n_LEV={'m08_00'")
sub("at_origin=lev=='m08_00' and","at_origin=lev in('m08_00','m08_02') and")
sub("act=[r for r in rows if not r['disabled'] and not r['cut'] and r['t']]","act=[r for r in rows if not r['disabled'] and not r['cut'] and r['t'] and not r['path'].startswith('character_')]; print('lamps on the creature left out',[r['name'] for r in rows if r['path'].startswith('character_') and not r['disabled']])")
sub("open(O+'light.json','w')","open(O+'light_m08_02.json','w')")
g2={'__name__':'drg'}; exec(compile(s,'lt_export_m08_02','exec'),g2)
J=json.load(open(R+'export_light/light_m08_02.json',encoding='utf8'))['levels']['m08_02']
print('sun',J['sun']); print('dome',J['sky_dome'])
os.chdir(R); s=open(R+'tools/look_export.py',encoding='utf8').read()
sub("J=json.load(open('export_light/light.json',encoding='utf8'))['levels']","J=json.load(open('export_light/light_m08_02.json',encoding='utf8'))['levels']")
sub("run('Tutorial',['m08_00','m08_01']); run('Boletaria',['m02_00'])","run('TutorialDragon',['m08_02'])")
exec(compile(s,'look_export_m08_02','exec'),{'__name__':'drg'})
