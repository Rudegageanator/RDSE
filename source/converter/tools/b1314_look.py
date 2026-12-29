import sys,os,json,shutil
from PIL import Image
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out')
import lt_dump as L,lt_vol as V,lt_lights as Q
NEW=['m02_02','m02_03']
for p in NEW: V.WORLD[p]=[]; Q.G[p]='worlds/%s_00_00/**/*.cgpr'%p
Q.G.setdefault('m02_01','worlds/m02_01_00_00/**/*.cgpr')
SRC=open(R+'out/lt_export.py',encoding='utf8').read()
for p in NEW:
    s=SRC
    def sub(a,b):
        global s
        assert a in s,a; s=s.replace(a,b)
    sub("LEV={'m08_00'","LEV={%r:(%r,'worlds/%s_00_00/**/*.cgpr',['%s_00_00'])}\n_LEV={'m08_00'"%(p,p,p,p))
    sub("open(O+'light.json','w')","open(O+'light_%s.json','w')"%p)
    exec(compile(s,'lt_export_'+p,'exec'),{'__name__':'b1314'})
    J=json.load(open(R+'export_light/light_%s.json'%p,encoding='utf8'))['levels'][p]
    print(p+':',{k:(len(v) if hasattr(v,'__len__') else v) for k,v in J.items()})
import gobo_export as GE
os.chdir(R+'out'); used={}
for p in NEW:
    f=R+'export_light/lights_%s.json'%p; LL=json.load(open(f,encoding='utf8')); n=GE.lamp_extras(p,LL,used)
    open(f+'.before_gobo','w',encoding='utf8').write(open(f,encoding='utf8').read()); json.dump(LL,open(f,'w',encoding='utf8'),indent=1); print(p,'lamps',len(LL),'with gobo',n)
for k,(g,kind) in sorted(used.items()):
    if os.path.exists(GE.OUT+k+'.png'): print('gobo there',k); continue
    if not os.path.exists(GE.dds_path(g)): print('MISSING gobo picture',k); continue
    want='cube' if k.endswith('_cubegobo') else '2d'; P=GE.point_picture(g) if want=='cube' else GE.spot_picture(g)
    if (want=='cube')!=(kind=='point'): print('NOTE',k,'is a',want,'gobo on a',kind,'lamp')
    Image.fromarray(P).save(GE.OUT+k+'.png'); print('NEW gobo',k,want,P.shape)
os.chdir(R); os.makedirs(R+'out/look_new',exist_ok=True); s=open(R+'tools/look_export.py',encoding='utf8').read()
sub("J=json.load(open('export_light/light.json',encoding='utf8'))['levels']","J=json.load(open('export_light/light.json',encoding='utf8'))['levels']"+''.join("; J.update(json.load(open('export_light/light_%s.json',encoding='utf8'))['levels'])"%p for p in ['m02_01']+NEW))
sub("run('Tutorial',['m08_00','m08_01']); run('Boletaria',['m02_00'])","run('Boletaria',['m02_00','m02_01','m02_02','m02_03'])")
sub("open('NexusUE/Content/Ds/Data/look_%s.txt'%Map,'w',newline='\\n')","open('out/look_new/look_%s.txt'%Map,'w',newline='\\n')")
i=s.index("        s=D['sun'][0]"); j=s.index("        for b in D['fog_boxes']")
s=s[:i]+"        if D['sun']:\n"+''.join('    '+x+'\n' for x in s[i:j].rstrip('\n').split('\n'))+s[j:]
sub("    for n,lv in enumerate(levels):\n        D=J[lv]\n","    for n,lv in enumerate(levels):\n        D=J[lv]; CUT.append(len(out))\n")
CUT=[]; exec(compile(s,'look_export_b1314','exec'),{'__name__':'b1314','CUT':CUT})
new=open(R+'out/look_new/look_Boletaria.txt','rb').read().split(b'\n'); live=open(R+'NexusUE/Content/Ds/Data/look_Boletaria.txt','rb').read().split(b'\n')
head=new[:CUT[2]]; old=[x for x in live if x]
print('levels start at lines',CUT,'new lines',len([x for x in new if x]),'live lines',len(old))
same=head==old
if not same:
    import difflib; d=list(difflib.unified_diff([x.decode() for x in old],[x.decode() for x in head],'live','new m02_00+m02_01',lineterm='',n=0)); print('DIFFER:',len(d),'diff lines'); print('\n'.join(d[:40]))
print('m02_00 + m02_01 part identical to the live file:',same)
if same and '--live' in sys.argv:
    bk=R+'out/bak_fight/look_Boletaria_pre_lamps13.txt'; os.makedirs(os.path.dirname(bk),exist_ok=True)
    if not os.path.exists(bk): shutil.copyfile(R+'NexusUE/Content/Ds/Data/look_Boletaria.txt',bk)
    shutil.copyfile(R+'out/look_new/look_Boletaria.txt',R+'NexusUE/Content/Ds/Data/look_Boletaria.txt'); print('copied live; backup',bk)
