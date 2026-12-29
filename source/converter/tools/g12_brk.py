import sys,os,json,shutil; T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_b12/game/brk/'; os.makedirs(OUT+'snd',exist_ok=True); sys.path.insert(0,T)
import bol_scene as B
B.ROOMS=list(dict.fromkeys(x['r'] for x in json.load(open(R+'export_b12/scene.json'))['inst'])); B.ROOMS=[r for r in B.ROOMS if r!='m02_01_00_00_everywhere']; B.W=B.W.replace('m02_00_00_00','m02_01_00_00'); print(B.W,len(B.ROOMS))
def run(f,*s):
    t=open(T+f,encoding='utf8').read()
    for a,b in s: assert a in t,(f,a); t=t.replace(a,b)
    g={'__name__':f,'__file__':T+f}; exec(compile(t,f,'exec'),g); return g
E=run('brk_export.py',("ROOT='E:/DemonsSouls/source/nexus_ue/export_bol/'; OUT=ROOT+'brk/'","ROOT='E:/DemonsSouls/source/nexus_ue/export_b12/'; OUT=ROOT+'game/brk/'"),("'m02_00_00_00_everywhere'","'m02_01_00_00_everywhere'"))
def names():
    import collections; Q=collections.defaultdict(list)
    for k,x in enumerate(E['SC']['inst']): Q[x['r'],x['n'],tuple(round(v,4) for v in x['t'])].append((x['m'],k))
    out={}
    for r in B.ROOMS+['m02_01_00_00_everywhere']:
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
S=run('brk_sound.py',("export_bol/brk/","export_b12/game/brk/")); S['main']()
J=json.load(open(OUT+'brk.json')); live=R+'NexusUE/Content/Ds/brk/'; have=[n for n in J['models'] if os.path.exists(live+n+'/SK_'+n+'.uasset')]
for n in have:
    f=OUT+n+'.glb'
    if os.path.exists(f) and os.path.exists(R+'export_bol/brk/'+n+'.glb'): same=open(f,'rb').read()==open(R+'export_bol/brk/'+n+'.glb','rb').read(); print('have',n,'same file' if same else 'DIFFERENT'); (os.remove(f) if same else None)
snd=os.path.join(R,'NexusUE/Content/Ds/brk/snd/')
for w in os.listdir(OUT+'snd'):
    if os.path.exists(snd+w[:-4]+'.uasset'): os.remove(OUT+'snd/'+w)
print('new models',[n for n in J['models'] if n not in have and 'glb' in J['models'][n]],'new sounds',len(os.listdir(OUT+'snd')))
run('brk_port.py',("export_bol/brk/brk.json","export_b12/game/brk/brk.json"),("export_bol/brk/sounds.json","export_b12/game/brk/sounds.json"),("export_bol/scene.json","export_b12/scene.json"),("NexusUE/Content/Ds/Data/brk_Boletaria.json","export_b12/game/brk_Boletaria12.json"),("out/brk_tag.json","export_b12/game/brk/brk_tag.json"))
