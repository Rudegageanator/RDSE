import sys,os,json; T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'; ROOT=R+'export_void/tut/m08_02/'; OUT=ROOT+'brk/'; os.makedirs(OUT+'snd',exist_ok=True); sys.path.insert(0,T)
import bol_scene as B
EV='m08_02_everywhere'
B.ROOMS=[r for r in dict.fromkeys(x['r'] for x in json.load(open(ROOT+'scene.json'))['inst']) if r!=EV]; B.W=B.W.replace('m02_00_00_00','m08_02_00_00'); print(B.W,B.ROOMS)
def run(f,*s):
    t=open(T+f,encoding='utf8').read()
    for a,b in s: assert a in t,(f,a); t=t.replace(a,b)
    g={'__name__':f,'__file__':T+f}; exec(compile(t,f,'exec'),g); return g
E=run('brk_export.py',("ROOT='E:/DemonsSouls/source/nexus_ue/export_bol/'; OUT=ROOT+'brk/'","ROOT=%r; OUT=ROOT+'brk/'"%ROOT),("'m02_00_00_00_everywhere'",repr(EV)))
def names():
    import collections; Q=collections.defaultdict(list)
    for k,x in enumerate(E['SC']['inst']): Q[x['r'],x['n'],tuple(round(v,4) for v in x['t'])].append((x['m'],k))
    out={}
    for r in B.ROOMS+[EV]:
        if not os.path.exists(E['path'](r)): continue
        for i,x in enumerate(E['tree'](E['path'](r))):
            for c in x.c:
                if c.cls!=0x8285e8fa: continue
                t,_=E['xform'](x)
                if t is None: continue
                q=Q.get((r,x.n,tuple(round(float(v),4) for v in t)))
                if q: out[r,i]=q.pop(0)
    print('pieces of scene.json without an entity',sum(map(len,Q.values()))); return out
E['scene_names']=names; E['main']()
S=run('brk_sound.py',("export_bol/brk/","export_void/tut/m08_02/brk/")); S['main']()
J=json.load(open(OUT+'brk.json')); live=R+'NexusUE/Content/Ds/brk/'; have=[n for n in J['models'] if os.path.exists(live+n+'/SK_'+n+'.uasset')]
for n in have:
    f=OUT+n+'.glb'
    if os.path.exists(f): os.remove(f)
snd=live+'snd/'
for w in os.listdir(OUT+'snd'):
    if os.path.exists(snd+w[:-4]+'.uasset'): os.remove(OUT+'snd/'+w)
print('models',list(J['models']),'already in the port',have,'new sounds',len(os.listdir(OUT+'snd')))
run('brk_port.py',("export_bol/brk/brk.json","export_void/tut/m08_02/brk/brk.json"),("export_bol/brk/sounds.json","export_void/tut/m08_02/brk/sounds.json"),("export_bol/scene.json","export_void/tut/m08_02/scene.json"),("NexusUE/Content/Ds/Data/brk_Boletaria.json","NexusUE/Content/Ds/Data/brk_TutorialDragon.json"),("out/brk_tag.json","out/brk_tag_TutorialDragon.json"))
