import sys, os, json, glob, math, struct
R = 'E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0, R + 'out'); os.chdir(R + 'out')
import lt_lights as Q, lt_dump
lt_dump.CUT = 1 << 20
DDS = 'E:/DemonsSouls/data/textures_dds/'; OUT = R + 'NexusUE/Content/Ds/Data/bshadow.json'
ue = lambda p: [round(p[0] * 100, 1), round(p[2] * 100, 1), round(p[1] * 100, 1)]; uv = lambda a: [round(a[0], 4), round(a[2], 4), round(a[1], 4)]
NEAR_DEFAULT = 1.0

def path_of(v):
    if not isinstance(v, str): return None
    if v.startswith('$'): return v
    if v.startswith('hex:'):
        b = bytes.fromhex(v[4:]); n = 0; s = 0; i = 0
        while True:
            c = b[i]; n |= (c & 0x7f) << s; s += 7; i += 1
            if not c & 0x80: break
        t = b[i:i + n].decode('latin1')
        return t if t.startswith('$') else None
    return None

def dds_of(p): return DDS + p[2:].replace('/****/', '/_ps5/')[:-5] + '.dds'

def worlds():
    return sorted(os.path.basename(p)[:6] for p in glob.glob('E:/DemonsSouls/data/other/scripts/worlds/m*_00_00'))

def floor_check(r, f):
    import numpy as np
    a = np.frombuffer(open(f, 'rb').read()[148:], np.float32).reshape(1024, 1024)[::4, ::4]; H = a.shape[0]
    ys, xs = np.mgrid[0:H, 0:H]; X = ((xs + .5) / H * 2 - 1).ravel(); Y = ((ys + .5) / H * 2 - 1).ravel(); D = a.ravel(); idx = np.flatnonzero(D > 0)
    if len(idx) < 100: return None
    rng = np.random.default_rng(0); best = None
    for _ in range(400):
        s = rng.choice(idx, 3, replace=False)
        try: p = np.linalg.solve(np.c_[np.ones(3), X[s], Y[s]], D[s])
        except Exception: continue
        k = (np.abs(D[idx] - (p[0] + p[1] * X[idx] + p[2] * Y[idx])) < 1e-2 * max(1e-3, abs(p[0]))).sum()
        if best is None or k > best[0]: best = (k, p)
    p = best[1]; s = idx[np.abs(D[idx] - (p[0] + p[1] * X[idx] + p[2] * Y[idx])) < 1e-2 * max(1e-3, abs(p[0]))]
    if len(s) < .1 * len(idx): return None
    p = np.linalg.lstsq(np.c_[np.ones(len(s)), X[s], Y[s]], D[s], rcond=None)[0]
    t = r['t']; Xo, Yo, Zo = np.array(t[0:3]), np.array(t[3:6]), np.array(t[6:9]); up = np.array([0, 1., 0]); c, ux, uy = up @ -Zo, up @ Xo, up @ Yo
    if abs(ux) < .15 or abs(uy) < .15: return None
    kx, ky = p[1] / ux, -p[2] / uy
    if abs(kx - ky) > .05 * abs(kx) or not r['cone'] or not r['range_m']: return None
    K = (kx + ky) / 2 / math.tan(math.radians(r['cone'] / 2)); A = p[0] - K * c
    return round(-A * r['range_m'] / (1 - A), 3) if A < 0 else None

def main(check=False):
    out = []; miss = 0; cube = 0; checks = []
    for w in worlds():
        Q.G.setdefault(w, 'worlds/%s_00_00/**/*.cgpr' % w)
        try: rows = Q.rows(w)
        except Exception as e: print(w, 'unreadable', e); continue
        for r in rows:
            d = r['d']; p = path_of(d.get('#f4958f03'))
            if d.get('#3a706d49') is not None: cube += 1
            if not p: continue
            f = dds_of(p)
            if not os.path.exists(f): miss += 1; print('no file', w, r['name'], p); continue
            b = open(f, 'rb').read(148); h, wd = struct.unpack_from('<II', b, 12); fmt = struct.unpack_from('<I', b, 128)[0]
            assert (wd, h, fmt) == (1024, 1024, 41), (f, wd, h, fmt)
            t = r['t']; near = d.get('#db235703')
            e = dict(key=os.path.basename(f)[:-len('_baked2dshadow.dds')], level=w, room=r['room'], name=r['name'], path=r['path'], kind=r['kind'],
                     cast_shadow=int(bool(r['shadow'])), mode='ue' if r['shadow'] else 'apply', disabled=bool(r['disabled']), cut=bool(r['cut']),
                     cone_full_deg=r['cone'], penumbra=r['penumbra'], far_m=r['range_m'], near_m=near if near is not None else NEAR_DEFAULT, near_read=near is not None,
                     pos_cm=ue(t[9:]), dir=uv([-a for a in t[6:9]]), ay=uv(t[0:3]), az=uv(t[3:6]),
                     gobo=os.path.basename(r['gobo'])[:-5] if r.get('gobo') else None, file=f.replace(DDS, 'textures_dds/'),
                     raw={k: d.get(k) for k in ('#15e522db', '#ce8b1c9e', '#0b3cabd6', '#e542980d', 'BakedLightFlags', 'CastShadow', 'ConeAngle', 'Radius')})
            if check:
                n = floor_check(r, f)
                if n is not None: e['check_near_m'] = n; checks.append((w, r['name'], n, near))
            out.append(e)
    json.dump(dict(rule=''.split('\n\n')[0], count=len(out), lamps=out), open(OUT, 'w', encoding='utf8'), indent=1)
    keys = {e['key'] for e in out}
    print('lamps', len(out), 'pictures', len(keys), 'apply (CastShadow 0)', sum(e['mode'] == 'apply' for e in out), 'missing files', miss, 'point lamps with cube field', cube)
    for c in checks: print('check', *c)
    return out

if __name__ == '__main__': main('--check' in sys.argv)
