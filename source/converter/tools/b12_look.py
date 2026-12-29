import sys,os,json
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out')
import lt_dump as L,lt_vol as V,lt_lights as Q
V.WORLD['m02_01']=[]; Q.G['m02_01']='worlds/m02_01_00_00/**/*.cgpr'
s=open(R+'out/lt_export.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert a in s,a; s=s.replace(a,b)
sub("LEV={'m08_00'","LEV={'m02_01':('m02_01','worlds/m02_01_00_00/**/*.cgpr',['m02_01_00_00'])}\n_LEV={'m08_00'")
sub("open(O+'light.json','w')","open(O+'light_m02_01.json','w')")
exec(compile(s,'lt_export_m02_01','exec'),{'__name__':'b12'})
J=json.load(open(R+'export_light/light_m02_01.json',encoding='utf8'))['levels']['m02_01']
print('m02_01:',{k:(len(v) if hasattr(v,'__len__') else v) for k,v in J.items()})
os.chdir(R); s=open(R+'tools/look_export.py',encoding='utf8').read()
sub("J=json.load(open('export_light/light.json',encoding='utf8'))['levels']","J=json.load(open('export_light/light.json',encoding='utf8'))['levels']; J.update(json.load(open('export_light/light_m02_01.json',encoding='utf8'))['levels'])")
sub("run('Tutorial',['m08_00','m08_01']); run('Boletaria',['m02_00'])","run('Boletaria',['m02_00','m02_01'])")
i=s.index("        s=D['sun'][0]"); j=s.index("        for b in D['fog_boxes']")
s=s[:i]+"        if D['sun']:\n"+''.join('    '+x+'\n' for x in s[i:j].rstrip('\n').split('\n'))+s[j:]
exec(compile(s,'look_export_b12','exec'),{'__name__':'b12'})
