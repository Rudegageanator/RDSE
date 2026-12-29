import sys, os, json, struct, io, math
import numpy as np
from PIL import Image
R = 'E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0, R + 'out'); os.chdir(R + 'out'); import lt_lights as Q
DDS = 'E:/DemonsSouls/data/textures_dds/'; OUT = R + 'export_light/gobo/'; os.makedirs(OUT, exist_ok=True)
uv = lambda a: [round(a[0], 4), round(a[2], 4), round(a[1], 4)]
LEV = ['m08_00', 'm08_01', 'm02_00', 'm08_02', 'm02_01']
Q.G.setdefault('m02_01', 'worlds/m02_01_00_00/**/*.cgpr')

def dds_path(g): return DDS + g[2:].replace('/****/', '/_ps5/')[:-5] + '.dds'
def bc1_image(head, data, w, h):
    b = bytearray(head[:148]); struct.pack_into('<II', b, 12, h, w); struct.pack_into('<I', b, 28, 1); struct.pack_into('<I', b, 108, 0x1000); struct.pack_into('<I', b, 112, 0)
    struct.pack_into('<IIIII', b, 128, 71, 3, 0, 1, 0)
    im = Image.open(io.BytesIO(bytes(b) + data)); im.load(); return np.asarray(im.convert('RGB'))

def spot_picture(g):
    b = open(dds_path(g), 'rb').read(); h, w = struct.unpack_from('<II', b, 12)
    G = bc1_image(b, b[148:148 + (w // 4) * (h // 4) * 8], w, h)
    return np.ascontiguousarray(G[::-1, :, :].transpose(1, 0, 2))

def cube_faces(g):
    b = open(dds_path(g), 'rb').read(); w = struct.unpack_from('<I', b, 16)[0]; mips = struct.unpack_from('<I', b, 28)[0]
    one = 0; s = w
    for _ in range(mips): one += max(1, s // 4) ** 2 * 8; s = max(1, s // 2)
    assert len(b) == 148 + 6 * one, (g, len(b), one)
    return [bc1_image(b, b[148 + f * one:148 + f * one + (w // 4) ** 2 * 8], w, w).astype(np.float32) for f in range(6)], w

def cube_sample(F, w, d):
    x, y, z = d[:, 0], d[:, 1], d[:, 2]; ax, ay, az = abs(x), abs(y), abs(z); out = np.zeros((len(d), 3), np.float32)
    face = np.where((ax >= ay) & (ax >= az), np.where(x > 0, 0, 1), np.where(ay >= az, np.where(y > 0, 2, 3), np.where(z > 0, 4, 5)))
    for f, (sc, tc, ma) in enumerate([(-z, -y, ax), (z, -y, ax), (x, z, ay), (x, -z, ay), (x, -y, az), (-x, -y, az)]):
        k = face == f
        if not k.any(): continue
        s = (sc[k] / ma[k] * .5 + .5) * w - .5; t = (tc[k] / ma[k] * .5 + .5) * w - .5
        s0 = np.clip(np.floor(s), 0, w - 1).astype(int); t0 = np.clip(np.floor(t), 0, w - 1).astype(int); s1 = np.clip(s0 + 1, 0, w - 1); t1 = np.clip(t0 + 1, 0, w - 1)
        fs = np.clip(s - s0, 0, 1)[:, None]; ft = np.clip(t - t0, 0, 1)[:, None]; P = F[f]
        out[k] = (P[t0, s0] * (1 - fs) + P[t0, s1] * fs) * (1 - ft) + (P[t1, s0] * (1 - fs) + P[t1, s1] * fs) * ft
    return out

def point_picture(g, W=512, H=256):
    F, w = cube_faces(g); u = (np.arange(W) + .5) / W; v = (np.arange(H) + .5) / H; U, Vv = np.meshgrid(u, v)
    a = U * 2 * math.pi - math.pi; th = Vv * math.pi; fwd = np.cos(th); up = np.sin(th) * np.cos(a); right = np.sin(th) * np.sin(a)
    d = np.stack([right, up, -fwd], -1).reshape(-1, 3)
    return np.clip(cube_sample(F, w, d).reshape(H, W, 3), 0, 255).astype(np.uint8)

Q.G.setdefault('m08_02', 'worlds/m08_02_00_00/**/*.cgpr')

def lamp_extras(lev, L, used=None):
    rows = Q.rows(lev); act = [r for r in rows if not r['disabled'] and not r['cut'] and r['t'] and not (lev == 'm08_02' and r['path'].startswith('character_'))]
    assert len(act) == len(L) and all(a['name'] == l['name'] for a, l in zip(act, L)), (lev, len(act), len(L))
    n = 0
    for r, l in zip(act, L):
        t = r['t']; l['ay'] = uv(t[0:3]); l['az'] = uv(t[3:6]); g = r.get('gobo'); l['gobo'] = None
        if g and r['kind'] in ('spot', 'point'):
            k = os.path.basename(g)[:-5]; l['gobo'] = k; n += 1
            if used is not None: used.setdefault(k, (g, r['kind']))
    return n

if __name__ == '__main__':
  used = {}
  for lev in LEV:
    f = R + 'export_light/lights_%s.json' % lev
    if not os.path.exists(f): continue
    L = json.load(open(f, encoding='utf8')); n = lamp_extras(lev, L, used)
    if not os.path.exists(f + '.before_gobo'): open(f + '.before_gobo', 'w', encoding='utf8').write(open(f, encoding='utf8').read())
    json.dump(L, open(f, 'w', encoding='utf8'), indent=1); print(lev, 'lamps', len(L), 'with gobo', n)
  for k, (g, kind) in sorted(used.items()):
      if not os.path.exists(dds_path(g)): print('MISSING', k); continue
      want = 'cube' if k.endswith('_cubegobo') else '2d'
      P = point_picture(g) if want == 'cube' else spot_picture(g)
      if (want == 'cube') != (kind == 'point'): print('NOTE', k, 'is a', want, 'gobo on a', kind, 'lamp')
      Image.fromarray(P).save(OUT + k + '.png'); print('gobo', k, want, P.shape, 'mean', P.reshape(-1, 3).mean(0).round(1))
