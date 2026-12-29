import argparse, json, os, struct, sys
import numpy as np

Y00, Y1, Y2a, Y20, Y22 = 0.282095, 0.488603, 1.092548, 0.315392, 0.546274


def oct_decode(u, v):
    x = u * 2 - 1; y = v * 2 - 1; z = 1 - np.abs(x) - np.abs(y)
    t = np.clip(-z, 0, None)
    x = x + np.where(x >= 0, -t, t); y = y + np.where(y >= 0, -t, t)
    d = np.stack([x, y, z], -1)
    return d / np.linalg.norm(d, axis=-1, keepdims=True)


K = np.arange(256)
RAY_DIRS = oct_decode(((K % 16) + 0.5) / 16, ((K // 16) + 0.5) / 16)


def sh_basis(d):
    x, y, z = d[..., 0], d[..., 1], d[..., 2]
    return np.stack([np.full_like(x, Y00), -Y1 * y, Y1 * z, -Y1 * x,
                     Y2a * x * y, -Y2a * y * z, Y20 * (3 * z * z - 1), -Y2a * x * z, Y22 * (x * x - y * y)], -1)


def read_cgpd(path):
    b = open(path, 'rb').read()
    ident, n, plen = struct.unpack_from('<3I', b, 0)
    assert plen == 16 * n, 'unexpected position block size'
    assert b[-12:-8] == b'DPIG', 'missing DPIG footer'
    ver, foot = struct.unpack_from('<2I', b, len(b) - 8)
    pos = np.frombuffer(b, '<f4', 4 * n, 12).reshape(n, 4)
    o = 12 + 16 * n
    blocks = []
    for per in (2048, 1152, 64, 4):
        ln = struct.unpack_from('<I', b, o)[0]; o += 4
        assert ln == per * n, 'block size %d != %d * %d' % (ln, per, n)
        blocks.append((o, ln)); o += ln
    assert o == foot == len(b) - 12, 'trailing bytes'
    (ro, _), (vo, _), (so, _), (fo, _) = blocks
    rays = np.frombuffer(b, '<u4', n * 512, ro).reshape(n, 256, 2)
    vis = np.frombuffer(b, '<f2', n * 576, vo).reshape(n, 24, 24)
    shh = np.frombuffer(b, '<f2', n * 32, so).reshape(n, 32).astype(np.float32)
    flags = np.frombuffer(b, '<u4', n, fo)
    sh = np.zeros((n, 9, 3), np.float32)
    for ch in range(3):
        sh[:, 0:4, ch] = shh[:, 4 * ch:4 * ch + 4]
        sh[:, 4:8, ch] = shh[:, 12 + 4 * ch:16 + 4 * ch]
        sh[:, 8, ch] = shh[:, 24 + ch]
    return dict(id=ident, version=ver, n=n, pos=pos[:, :3].copy(), spacing=pos[:, 3].copy(),
                rays=rays, vis=vis, sh=sh, flags=flags.copy())


def read_cgpt(path):
    b = open(path, 'rb').read()
    ident, ver, nbox_a, nbox_b, nn, npb, nx = struct.unpack_from('<7I', b, 0)
    assert b[-12:-8] == b'TPIG', 'missing TPIG footer'
    bounds = np.array(struct.unpack_from('<12h', b, 28)).reshape(2, 2, 3)
    nobb = nbox_a + nbox_b + 1
    obb = np.frombuffer(b, '<f4', 12 * nobb, 52).reshape(nobb, 12)
    o = 52 + 48 * nobb
    ndt = np.dtype([('p', '<i2', 3), ('level', '<i2'), ('a', '<u4'), ('b', '<u4'), ('c', '<u4'), ('d', '<u4'), ('corner', '<u4', 8)])
    nodes = np.frombuffer(b, ndt, nn, o); o += 56 * nn
    p16 = np.frombuffer(b, '<i2', 4 * npb, o).reshape(npb, 4); o += 8 * npb
    xdt = np.dtype([('cell', '<i2', 4), ('pos', '<f4', 3), ('probe', '<u4')])
    extra = np.frombuffer(b, xdt, nx, o); o += 24 * nx
    assert o == len(b) - 12, 'cgpt size mismatch'
    return dict(id=ident, version=ver, n_obb_a=nbox_a, n_obb_b=nbox_b, bounds=bounds, obb=obb, nodes=nodes,
                size_mask=p16[:, 3].astype(np.int32), p16=p16[:, :3], extra=extra)


def probes(path):
    d = read_cgpd(path)
    n = d['n']
    sh = d['sh']
    dirs = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], np.float32)
    A = np.array([1, 2 / 3, 2 / 3, 2 / 3, .25, .25, .25, .25, .25], np.float32)
    Yd = sh_basis(dirs) * A
    irr6 = np.clip(np.einsum('dk,nkc->ndc', Yd, sh), 0, None)
    ambient = sh[:, 0, :] * Y00
    w1 = d['rays'][:, :, 1]
    dist = (w1 >> 16).astype(np.uint16).view(np.float16).astype(np.float32)
    miss = ~np.isfinite(dist)
    sky = miss.mean(1)
    with np.errstate(invalid='ignore'):
        hd = np.where(miss, np.nan, dist)
        hitdist = np.nanmean(np.where(np.all(miss, 1)[:, None], 0, hd), 1)
    reserved = np.zeros(n, bool); reserved[:2] = True
    out = dict(file=os.path.basename(path), id=d['id'], version=d['version'], n=n, pos=d['pos'], spacing=d['spacing'],
               sh=sh, ambient=ambient, irr6=irr6, sky=sky, hitdist=hitdist, flags=d['flags'], reserved=reserved)
    tp = path[:-1] + 't'
    if os.path.exists(tp):
        t = read_cgpt(tp)
        assert t['id'] == d['id'] and len(t['p16']) == n
        assert (t['p16'] == d['pos']).all(), 'cgpt / cgpd positions differ'
        out['size_mask'] = t['size_mask']
        out['cgpt'] = t
    out['_raw'] = d
    return out


def summary(p):
    m = ~p['reserved']
    pos, amb = p['pos'][m], p['ambient'][m]
    lum = amb @ np.array([.2126, .7152, .0722], np.float32)
    s = dict(file=p['file'], probes=int(m.sum()), bounds_min_m=pos.min(0).tolist(), bounds_max_m=pos.max(0).tolist(),
             spacing_m={str(k): int(v) for k, v in zip(*np.unique(p['spacing'][m], return_counts=True))},
             ambient_lum_knits_pct_1_50_99=[float(x) for x in np.percentile(lum, [1, 50, 99])],
             ambient_lum_knits_max=float(lum.max()), sky_probe_ambient_rgb=p['ambient'][0].tolist(),
             mean_sky_fraction=float(p['sky'][m].mean()))
    if 'cgpt' in p:
        t = p['cgpt']
        s.update(octree_nodes=int(len(t['nodes'])), octree_root=[t['bounds'][0][0].tolist(), t['bounds'][0][1].tolist()],
                 content_box=[t['bounds'][1][0].tolist(), t['bounds'][1][1].tolist()], obb_count=int(len(t['obb'])),
                 extra_points=int(len(t['extra'])))
    return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cgpd', nargs='+')
    ap.add_argument('--json'); ap.add_argument('--npz')
    ap.add_argument('--rays', action='store_true'); ap.add_argument('--vis', action='store_true')
    ap.add_argument('--quiet', action='store_true')
    a = ap.parse_args()
    allp = [probes(f) for f in a.cgpd]
    for p in allp:
        if not a.quiet:
            print(json.dumps(summary(p)))
    if a.npz:
        cat = lambda k: np.concatenate([p[k] for p in allp])
        z = dict(pos_m=cat('pos'), spacing_m=cat('spacing'), sh=cat('sh'), ambient=cat('ambient'), irr6=cat('irr6'),
                 sky=cat('sky'), hitdist=cat('hitdist'), flags=cat('flags'), reserved=cat('reserved'),
                 file_index=np.concatenate([np.full(p['n'], i, np.int32) for i, p in enumerate(allp)]),
                 files=np.array([p['file'] for p in allp]))
        z['pos_ue_cm'] = z['pos_m'][:, [0, 2, 1]] * 100
        if all('size_mask' in p for p in allp):
            z['size_mask'] = cat('size_mask')
        if a.rays:
            r = np.concatenate([p['_raw']['rays'] for p in allp])
            w0, w1 = r[..., 0], r[..., 1]
            z['ray_dir'] = RAY_DIRS.astype(np.float32)
            z['ray_dist'] = (w1 >> 16).astype(np.uint16).view(np.float16)
            z['ray_rgba8'] = np.ascontiguousarray(w0).view(np.uint8).reshape(r.shape[0], 256, 4)
            nb = w1 & 0xffff
            z['ray_normal'] = oct_decode((nb & 255) / 255., (nb >> 8) / 255.).astype(np.float32)
        if a.vis:
            z['vis24'] = np.concatenate([p['_raw']['vis'] for p in allp])
        np.savez_compressed(a.npz, **z)
    if a.json:
        rows = []
        for p in allp:
            for i in range(p['n']):
                rows.append(dict(f=p['file'], i=i, pos=[round(float(v), 3) for v in p['pos'][i]],
                                 spacing=float(p['spacing'][i]), reserved=bool(p['reserved'][i]),
                                 ambient=[round(float(v), 6) for v in p['ambient'][i]],
                                 irr6=[[round(float(v), 6) for v in c] for c in p['irr6'][i]],
                                 sh=[[round(float(v), 6) for v in c] for c in p['sh'][i]],
                                 sky=round(float(p['sky'][i]), 4), flags=int(p['flags'][i])))
        json.dump(dict(units=dict(pos='game metres (x, y up, z); Unreal cm = (x, z, y) * 100',
                                  light='radiance in 1000 cd/m2 (inferred); ambient = mean radiance; irr6 = irradiance/pi for '
                                        'normals game +X -X +Y -Y +Z -Z; sh = 9 x RGB real SH L2 of radiance, Condon-Shortley signs'),
                       summaries=[summary(p) for p in allp], probes=rows), open(a.json, 'w'))


if __name__ == '__main__':
    main()
