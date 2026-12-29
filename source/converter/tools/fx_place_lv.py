import sys, os, re, json, math, struct, collections
sys.path.insert(0, 'E:/DemonsSouls/source/nexus_ue/out'); os.chdir('E:/DemonsSouls/source/nexus_ue/out')
from lt_dump import B, comp, files
import fx2_pl as PL, scene
from fx2_names import props
from fx2_place import pval
SKIP = re.compile('breakable_|destroyable|wind_visualizer|generic_dust_wood|destructible_|_dest_|destruction|_husk_')
SCRIPTED = re.compile(r'dragon_impact|boss_soul|player_condition|^scn\d|left_hand_|punch_impulse|chin_hits|center_column_burst|_stage\d|^impact_|_debris_dust_area')
CANDLE = re.compile('candle_flame'); BRK_CLS = None
def run(lv):
    global BRK_CLS; BRK_CLS = {B.H('RigidBody'), B.H('Destructible')}
    O = []; left = collections.Counter()
    for p in files('worlds/%s_00_00/**/*.cgpr' % lv):
        p = p.replace('\\', '/'); room = p.split('/')[-1][:-5]
        if b'.cprt' not in open(p, 'rb').read(): continue
        T = B.tree(p)
        for x in T:
            for c in x.c:
                if c.cls != B.H('ParticleInstance'): continue
                a, s, q = comp(c); k = (q or {}).get('#4e6ecf39') or {}; fx = k.get('ParticleSystem') if isinstance(k, dict) else None
                if not fx: continue
                t, sc = B.xform(x); ch = []; y = x; on_brk = False
                while y.p >= 0:
                    y = T[y.p]; ch.append((y.i, y.n, y.fl)); on_brk = on_brk or any(cc.cls in BRK_CLS for cc in y.c)
                f = fx.split('/')[-1][:-5]
                if not t: left['no transform'] += 1; continue
                if SKIP.search(f) or room.endswith('_low'): left['skip rule'] += 1; continue
                if CANDLE.search(f) and on_brk: left['candle on a breakable piece'] += 1; continue
                if SCRIPTED.search(f): left['started by the game'] += 1; continue
                if room.endswith('_legacy_instances'): left['legacy instances (creatures, objects)'] += 1; continue
                if room.endswith('_everywhere') and ch: left['carried (everywhere room)'] += 1; continue
                O.append(dict(fx=f, file=fx, room=room, n=x.n, fl=x.fl, t=[round(v, 5) for v in t], s=[abs(round(v, 3)) or .01 for v in (sc or [1, 1, 1])]))
    C = {}
    for room in {x['room'] for x in O}:
        Q = []
        for n, fl_, par_, cs in PL.comps(room):
            t = None
            for h, q in cs:
                if h == 'c1a69458': kk = q.find(scene.T); t = list(struct.unpack_from('<12f', q, kk + 5)) if kk >= 0 else t
            for h, q in cs:
                if h == 'bc448068':
                    m = re.search(rb'\$/[ -~]*?\.cprt', q)
                    if m: Q.append((n, m[0].decode(), t, {kk: pval(v) for kk, v in props(q)}))
        C[room] = Q
    for x in O:
        c = sorted([q for q in C[x['room']] if q[0] == x['n'] and q[1] == x['file']], key=lambda q: math.dist(q[2][9:12], x['t'][9:12]) if q[2] else 9e9)
        x['values'] = {k: v for k, v in (c[0][3] if c else {}).items() if isinstance(v, (int, float))}
    json.dump(dict(_notes='tools/fx_place_lv.py: placed effects of %s (game metres, file axes)' % lv, placements=O, left_out=dict(left)),
              open('E:/DemonsSouls/source/nexus_ue/export_fx2/placements_lv_%s.json' % lv, 'w', encoding='utf8'))
    K = collections.Counter(x['fx'] for x in O)
    print(lv, 'placements', len(O), 'kinds', len(K), 'left out', dict(left), '| top', K.most_common(8), flush=True)
for lv in sys.argv[1:]: run(lv)
