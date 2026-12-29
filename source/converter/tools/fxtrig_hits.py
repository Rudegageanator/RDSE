import sys, os, re, json, glob, struct, collections
B = 'E:/DemonsSouls/source/nexus_ue/'; O = B + 'out/'; H = O + 'fxwire/'; DD = B + 'NexusUE/Content/Ds/Data/'
sys.path[:0] = [O, B + 'tools']; os.chdir(O); sys.argv = sys.argv[:1]
import numpy as np
from fx2_hits2 import ex, out, U, WT, MAT
import fx2_prefab as PF, fx2_eff as EF
PF.L.CUT = 4000
G = json.load(open(DD + 'game.json', encoding='utf8'))
models = sorted({int(e['n'][1:5]) for v in G['maps'].values() for e in v['enemies'] if re.match(r'c\d{4}', e['n'])} - {0})
txt = ''
for f in glob.glob(DD + 'fx*.txt'):
    if os.path.getsize(f) < 100e6 and 'fxpath' not in f: txt += open(f, encoding='utf8', errors='replace').read() + '\n'
HAVE_H = {l.split()[1].split('|')[0] for l in txt.split('\n') if l.startswith('H ')}
KITS = {l[2:].strip() for l in txt.split('\n') if l.startswith('K ')}
LAY = {l[4:].strip() for l in txt.split('\n') if l.startswith('C g:')}
NAMES = {os.path.basename(str(r)).rsplit('.', 1)[0]: r for r in EF.E.values()}
def tr(v):
    if isinstance(v, str) and v.startswith('hex:'): b = bytes.fromhex(v[4:]); v = list(struct.unpack('<%df' % (len(b) // 4), b))
    return v if v and len(v) == 12 else None
def kit(n):
    p = PF.path(NAMES[n]) if n in NAMES else None
    if not p:
        g = glob.glob('E:/DemonsSouls/data/other/**/' + n + '.cgpr', recursive=True); p = g[0] if g else None
    if not p: return None, 0
    A_ = {}; fx = []; lights = 0
    for i, nn, fl, par, t, s, C in PF.dump(p):
        o = [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]
        for c in C:
            if c[1] == 'BaseGameProperties':
                for v in c[2].values():
                    if isinstance(v, dict) and 'Transform' in v: o = tr(v['Transform']) or o
        b = A_.get(par, (np.eye(3), np.zeros(3))); R3 = np.array(o[:9]).reshape(3, 3).T; A_[i] = (b[0] @ R3, b[0] @ np.array(o[9:]) + b[1]); L = [float(x) for x in A_[i][1]]
        for c in C:
            if c[0] == 'ParticleInstance':
                for v in c[2].values():
                    if isinstance(v, dict) and 'ParticleSystem' in v: fx.append((os.path.basename(v['ParticleSystem']).replace('.cprt', ''), L))
            if c[0] == 'Light': lights += 1
    return fx, lights
R = dict(blood={}, environment={}, kits={}, left={}); lines = ['# hit tables of the other worlds\' creatures and grounds (tools/fxtrig_hits.py; READ: the game\'s weapon hit state machines)']
T, S, V = ex('weapon_hiteffects_blood.cesm')
for c in models:
    if 'blood%d' % c in HAVE_H: continue
    t = {w: U(out(T, S, V, 618, dict(dmgInfo_defModelId=c, weapon=w, dmgInfo_defPhantomForm=0, dmgInfo_defGuarding=0))) for w in WT}
    R['blood'][str(c)] = t
T, S, V = ex('weapon_hiteffects_environment.cesm')
for m, g in MAT.items():
    if m == 0 or '(' in g or g in HAVE_H or g == 'flesh_fresh': continue
    t = {w: U(out(T, S, V, 6, dict(dmgInfo_hitMaterial=m, weapon=w))) for w in WT}
    if any(t.values()): R['environment'][g] = t
names = sorted({x for d in (R['blood'], R['environment']) for t in d.values() for l in t.values() for x in l})
ok = set(); kl = []; lights = collections.Counter()
for n in names:
    if n in KITS or n in LAY: ok.add(n); continue
    fx, li = kit(n)
    if fx is None: R['left'][n] = 'no prefab file'; continue
    have = [(f, L) for f, L in fx if f in LAY or f.lower() in LAY]
    if not have: R['left'][n] = 'no part with layers: ' + ','.join(sorted({f for f, _ in fx}))[:200]; continue
    kl.append('K ' + n); kl += ['F g:%s %.4g %.4g %.4g' % (f, 100 * L[0], 100 * L[2], 100 * L[1]) for f, L in have]; ok.add(n); R['kits'][n] = [f for f, _ in have]
    if li: lights[n] = li
hl = []
for pre, d in (('blood', R['blood']), ('', R['environment'])):
    for k, t in d.items():
        for w, l in t.items():
            l = [x for x in l if x in ok]
            if l: hl.append('H %s%s|%s %s' % (pre, k, w, ' '.join(l)))
lines += kl + hl
open(H + 'trig_hits.txt', 'w', newline='\n').write('\n'.join(lines) + '\n')
R['lights_left_out'] = dict(lights); json.dump(R, open(H + 'trig_hits.json', 'w'), indent=1)
print('creatures', len(R['blood']), 'with lines', len({l.split('|')[0] for l in hl if l.startswith('H blood')}), 'grounds', len(R['environment']), 'kits', len(R['kits']), 'H lines', len(hl), 'left', len(R['left']), 'lights left out', sum(lights.values()))
