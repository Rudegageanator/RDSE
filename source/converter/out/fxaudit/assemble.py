import re,os,collections
B='E:/DemonsSouls/source/nexus_ue/'; H=B+'out/fxaudit/'; DD=B+'NexusUE/Content/Ds/Data/'
rl=lambda f:open(f,encoding='utf8',errors='replace').read().splitlines()
def blocks(lines):
    K=collections.OrderedDict(); cur=None
    for l in lines:
        w=l.split()
        if not w: continue
        if w[0]=='K': cur=w[1]; K[cur]=[]
        elif w[0] in('F','L','P','I') and cur is not None: K[cur].append(l)
        else: cur=None
    return K
lay=rl(H+'fx_layers.txt'); full={l.split()[1][2:-6] for l in lay if l.startswith('C g:') and l.endswith('__full')}
before=collections.OrderedDict(); after={}
for f in('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt'): before.update(blocks(rl(DD+f)))
for f in('fxg_scene.txt','fxg_magic.txt','fxg_blood.txt','fxg_shake.txt'):
    if os.path.exists(DD+f): after.update(blocks(rl(DD+f)))
capk=['# kits that play the cap-raised configs (same contents as the kits of fxg.txt / fxmore.txt they replace; a kit is looked up before a config)']; notes=[]
for e in sorted(full):
    hit=False
    for k,v in before.items():
        if any(l.split()[1]=='g:'+e for l in v if l.startswith('F ')):
            capk.append('K '+k); capk+=[re.sub(r'^F g:%s '%re.escape(e),'F g:%s__full '%e,l) for l in v]; hit=True
            if k in after: notes.append('kit %s is defined again after fxg_all.txt: the cap change does not reach it'%k)
    if e not in before: capk+=['K '+e,'F g:%s__full 0 0 0'%e]
    for k,v in after.items():
        if any(l.split()[1]=='g:'+e for l in v if l.startswith('F ')): notes.append('kit %s (loaded after fxg_all.txt) still plays g:%s with the 6000 cap'%(k,e))
more=rl(H+'more_new.txt'); m2=[]
for i,l in enumerate(more):
    m2.append(l)
    if l=='K amore_creature_kings_shield_vertical_shock_wave_towerknight_015002': m2.append('F g:015002 0 0 0')
goods=sorted(set(l for l in rl(H+'fxmore_all.txt') if l.startswith('goods '))-set(rl(DD+'fxmore.txt')))
bp=[l for l in rl(H+'bp_lines.txt') if l.startswith('V ')]
out=['# fxg_all.txt: made by out/fxaudit/assemble.py from the audit of every effect the ported maps can start (out/fxaudit/fxaudit.txt). Do not edit by hand: rerun the scripts.']+lay+capk+['# trigger lines (fxmore.txt formats; out/fxaudit/gen_more.py)']+[l for l in m2 if not l.startswith('#')]+['# goods (fxg_more.py rule: 22600 + sfxVariationId)']+goods+[l for l in rl(H+'bullet_kits.txt')]+['# non-blood effects of the stab / riposte / death clips (out/fxaudit/gen_bp.py)']+bp
open(DD+'fxg_all.txt','w',newline='\n').write('\n'.join(out)+'\n')
open(H+'assemble_notes.txt','w').write('\n'.join(notes)+'\n')
print('fxg_all.txt',len(out),'lines',collections.Counter(l.split()[0] for l in out if l and l[0]!='#'),'cap kits',sum(1 for l in capk if l[:2]=='K '),'notes',len(notes))
