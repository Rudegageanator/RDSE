import sys, os, json, struct, glob, time, numpy as np
from concurrent.futures import ProcessPoolExecutor
O = 'E:/DemonsSouls/source/nexus_ue/out/gi/'; sys.path.insert(0, O); import gi_read as R
B = 'E:/DemonsSouls/data/lighting/globalillumination/worlds/'
AX = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], np.float32)
def enc(d):
    q = d / np.maximum(np.abs(d).sum(-1, keepdims=True), 1e-9); x, y, z = q[..., 0], q[..., 1], q[..., 2]
    return np.where(z >= 0, x, np.where(x >= 0, 1, -1) * (1 - np.abs(y))) * .5 + .5, np.where(z >= 0, y, np.where(y >= 0, 1, -1) * (1 - np.abs(x))) * .5 + .5
class Tree:
    def __init__(s, f):
        p = R.probes(f); s.f = os.path.basename(f); s.irr = p['irr6'].astype(np.float32); s.vis = np.minimum(p['_raw']['vis'].astype(np.float32), 250); s.pos = p['pos'].astype(np.float32); N = p['cgpt']['nodes']; s.rays = p['_raw']['rays']
        s.lv = {}; s.box = (s.pos[2:].min(0), s.pos[2:].max(0)) if len(s.pos) > 2 else (np.full(3, 1e9), np.full(3, 1e9)); m = N['level'] == 5; s.top = N['p'][m].astype(np.float32) if m.any() else None
        for l in np.unique(N['level']):
            m = N['level'] == l; c = N['corner'][m].astype(np.int64); ok = (c >= 2).any(1)
            if ok.any(): s.lv[int(l)] = (N['p'][m][ok].astype(np.float32), c[ok])
def files(lv): return [f.replace('\\', '/') for f in sorted(glob.glob(B + lv + '_00_00/**/*.cgpd', recursive=True)) if 'void' not in f]
def corners(T, org, size, cor, P, N=None, soft=.2):
    n = len(P); f = (P - org) / size[:, None]; F6 = N is None; E = np.zeros((n, 6, 3) if F6 else (n, 3), np.float32); W = np.zeros((n, 6) if F6 else n, np.float32); Seen = np.zeros(n, np.float32)
    for k in range(8):
        c = cor[:, k]; ok = c >= 2
        if not ok.any(): continue
        d = np.array([k & 1, k >> 1 & 1, k >> 2 & 1], np.float32) - f; t = np.prod(1 - np.minimum(np.abs(d), 1), 1); L = np.sqrt((d * d).sum(1)) + 1e-6; w = d / L[:, None]; D = L * size
        u, v = enc(-w); q = v * 22 + .5; r = u * 22 + .5; q0 = np.clip(np.floor(q).astype(int), 0, 22); r0 = np.clip(np.floor(r).astype(int), 0, 22); fq = q - q0; fr = r - r0; lit = np.zeros(n, np.float32); dep = np.zeros(n, np.float32); cc = np.where(ok, c, 0)
        for dq in (0, 1):
            for dr in (0, 1):
                b = (fq if dq else 1 - fq) * (fr if dr else 1 - fr); z = T.vis[cc, q0 + dq, r0 + dr]; lit += b * (D / 252.525 <= z / 250); dep += b * np.minimum(z, D + 1)
        lit = np.clip(lit, 0, 1); vis = lit ** (8 * np.maximum(.125, t)); vis = np.where(ok, np.maximum(vis, 1e-4 * np.exp(-np.maximum(0, D - dep) / soft)), 0); Seen += np.where(ok, t * lit, 0)
        if F6:
            fa = np.maximum(.001, w @ AX.T); s = t[:, None] * (t[:, None] + fa * (1 - t[:, None])) * vis[:, None]; E += s[..., None] * T.irr[cc]; W += s
        else:
            fa = np.maximum(.001, (w * N).sum(1)); s = t * (t + fa * (1 - t)) * vis; I = T.irr[cc]; a = I.mean(1); b_ = np.stack([(I[:, 0] - I[:, 1]) / 2, (I[:, 2] - I[:, 3]) / 2, (I[:, 4] - I[:, 5]) / 2], 1); E += s[:, None] * np.maximum(0, a + (b_ * N[..., None]).sum(1)); W += s
    return E / np.maximum(W, 1e-20)[..., None], Seen, W.max(1) if F6 else W
def cells(T, l, org, cor, lo, h, dims):
    s = 2.0 ** l; i0 = np.maximum(0, np.ceil((org - lo) / h - 1e-6)).astype(int); i1 = np.minimum(dims, np.ceil((org + s - lo) / h - 1e-6).astype(int)); I = []; J = []
    for j in np.nonzero((i1 > i0).all(1))[0]:
        a, b = i0[j], i1[j]; g = np.stack(np.meshgrid(np.arange(a[0], b[0]), np.arange(a[1], b[1]), np.arange(a[2], b[2]), indexing='ij'), -1).reshape(-1, 3); I.append(g); J.append(np.full(len(g), j))
    return (np.concatenate(I), np.concatenate(J)) if I else (None, None)
def bake(T, lo, h, dims):
    tot = int(np.prod(dims)); lev = np.full(tot, 99, np.int8); E = np.zeros((tot, 6, 3), np.float32); W = np.zeros(tot, np.float32); seen = np.zeros(tot, np.float32); inside = np.zeros(tot, bool); num = lambda i: ((i[:, 0] * dims[1] + i[:, 1]) * dims[2] + i[:, 2]).astype(np.int64)
    for t in T:
        if t.top is not None:
            I, J = cells(t, 5, t.top, None, lo, h, dims)
            if I is None: continue
            inside[num(I)] = True
        for l, (org, cor) in sorted(t.lv.items()):
            if l > 5: continue
            I, J = cells(t, l, org, cor, lo, h, dims)
            if I is None: continue
            n = num(I); m = l <= lev[n]; I, J, n = I[m], J[m], n[m]
            for q in range(0, len(I), 300000):
                i, j, c = I[q:q + 300000], J[q:q + 300000], n[q:q + 300000]; e, s, w = corners(t, org[j], np.full(len(j), 2.0 ** l, np.float32), cor[j], (lo + i * h).astype(np.float32)); k = w > 0; c, e, s = c[k], e[k], s[k]
                new = l < lev[c]; d = c[new]; lev[d] = l; E[d] = 0; W[d] = 0; seen[d] = 0; w = s + 1e-4; E[c] += e * w[:, None, None]; W[c] += w; seen[c] = np.maximum(seen[c], s)
    k = W > 0; E[k] /= W[k, None, None]; kind = np.where(k, 1, np.where(inside, 2, 0)).astype(np.int8); return E.reshape(*dims, 6, 3), kind.reshape(dims), seen.reshape(dims), lev.reshape(dims)
def fill(V, filled, steps):
    for it in range(steps):
        s = np.zeros_like(V); n = np.zeros(filled.shape, np.float32)
        for ax in range(3):
            for a, b in ((slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None))):
                A = [slice(None)] * 3; B_ = [slice(None)] * 3; A[ax] = a; B_[ax] = b; A = tuple(A); B_ = tuple(B_); s[A] += V[B_] * filled[B_][..., None]; n[A] += filled[B_]
        new = ~filled & (n > 0); V[new] = s[new] / n[new, None]; filled = filled | new
    return V, filled
LUM = np.array([.2126, .7152, .0722], np.float32)
def pack(E):
    a = E.mean(-2); al = np.maximum(a @ LUM, 1e-7); b = np.stack([(E[..., 0, :] - E[..., 1, :]) / 2, (E[..., 4, :] - E[..., 5, :]) / 2, (E[..., 2, :] - E[..., 3, :]) / 2], -2) @ LUM; r = b / al[..., None]
    return a, r / np.maximum(np.linalg.norm(r, axis=-1, keepdims=True), 1)
def grid(J, h):
    org = np.array(J['origin_cm']) / 100; size = np.array(J['size_cm']) / 100; n = np.round(size / h).astype(int); n[:2] = np.ceil(n[:2] / 8).astype(int) * 8; n[2] = (n[2] + 1) // 2 * 2; return org, size, n
def half(V): V = (V[::2] + V[1::2]) / 2; V = (V[:, ::2] + V[:, 1::2]) / 2; return (V[:, :, ::2] + V[:, :, 1::2]) / 2
M = 4
def block(job):
    global TT
    F, org, g, n, b0, b1, sky = job
    if 'TT' not in globals(): TT = [Tree(f) for f in F]
    a = np.maximum(0, np.array(b0) - M); b = np.minimum(n, np.array(b1) + M); d = (b - a)[[0, 2, 1]]; lo = (org + (a + .5) * g)[[0, 2, 1]]; hi = lo + d * g[[0, 2, 1]]
    T = [t for t in TT if ((t.box[1] > lo - 40) & (t.box[0] < hi + 40)).all()]; E, kind, seen, lev = bake(T, lo, g[[0, 2, 1]], d); al, r = pack(E); V = np.concatenate([al, r], -1).astype(np.float32); V, k = fill(V, kind == 1, 3); m = ~k & (kind == 0); V[m] = sky
    c = [slice(b0[i] - a[i], b1[i] - a[i]) for i in range(3)]; return b0, b1, V[c[0], c[2], c[1]].transpose(1, 2, 0, 3).astype(np.float16), [int((kind[c[0], c[2], c[1]] == q).sum()) for q in range(3)], int((seen[c[0], c[2], c[1]] > .01).sum()), {int(l): int((lev[c[0], c[2], c[1]] == l).sum()) for l in np.unique(lev)}
def whole(F, org, size, n, NP, put, side=96):
    g = size / n; t = Tree(F[0]); e = t.irr[0][None]; a, r = pack(e); sky = np.concatenate([a, r], -1)[0].astype(np.float32); t0 = time.time(); K = np.zeros(3, int); S = 0; L = {}
    jobs = [(F, org, g, n, (x, y, 0), (min(x + side, n[0]), min(y + side, n[1]), int(n[2])), sky) for x in range(0, n[0], side) for y in range(0, n[1], side)]
    with ProcessPoolExecutor(NP) as X:
        for b0, b1, V, k, s, l in X.map(block, jobs):
            put(b0, b1, V); K += k; S += s
            for q, c in l.items(): L[q] = L.get(q, 0) + c
    print('cells', n, 'size m', g.round(4), 'by the rule %.1f %%, dark %.1f %%, sky %.1f %%, seen by a probe %.1f %%' % (K[1] / K.sum() * 100, K[2] / K.sum() * 100, K[0] / K.sum() * 100, S / K.sum() * 100), 'levels', dict(sorted(L.items())), 'sky nits', (sky[:3] * 1000).round(1), '%.0f s' % (time.time() - t0), flush=True)
def dds_open(path, n, dxgi, bpp, dt):
    X, Y, Z = [int(q) for q in n]; hd = struct.pack('<4s7I44x2I4s20x5I', b'DDS ', 124, 0x1007 | 0x800000, Y, X, X * bpp, Z, 1, 32, 4, b'DX10', 0x1000, 0x200000, 0, 0, 0) + struct.pack('<5I', dxgi, 4, 0, 1, 0)
    with open(path, 'wb') as f: f.write(hd); f.truncate(len(hd) + X * Y * Z * bpp)
    return np.memmap(path, dt, 'r+', len(hd), (Z, Y, X, 4))
if __name__ == '__main__':
    name = sys.argv[1]; h = float(sys.argv[2]); J = json.load(open(O + name + '_gi2.json')); F = [f for lv in sys.argv[3:] for f in files(lv)]; t0 = time.time(); NP = int(os.environ.get('NP', 6)); print(name, len(F), 'probe files', flush=True)
    org, size, n = grid(J, h); A = dds_open(O + name + '_gi3_A.new', n, 10, 8, '<f2'); D = dds_open(O + name + '_gi3_D.new', n // 2, 28, 4, np.uint8)
    def put(b0, b1, V):
        A[b0[2]:b1[2], b0[1]:b1[1], b0[0]:b1[0]] = np.concatenate([V[..., :3], np.ones(V.shape[:3] + (1,), np.float16)], -1); r = half(V[..., 3:].astype(np.float32))
        D[b0[2] // 2:b1[2] // 2, b0[1] // 2:b1[1] // 2, b0[0] // 2:b1[0] // 2] = np.concatenate([np.round((r * .5 + .5) * 255).clip(0, 255), np.full(r.shape[:3] + (1,), 255, np.float32)], -1).astype(np.uint8)
    whole(F, org, size, n, NP, put); A.flush(); D.flush(); del A, D
    for k in 'AD': os.replace(O + name + '_gi3_%s.new' % k, O + name + '_gi3_%s.dds' % k)
    n1 = np.array(J['dims']); G1 = np.zeros((n1[2], n1[1], n1[0], 6), np.float16)
    def put1(b0, b1, V): G1[b0[2]:b1[2], b0[1]:b1[1], b0[0]:b1[0]] = V
    whole(F, org, size, n1, NP, put1); raw = struct.pack('<4s3i6f', b'DSGI', *[int(q) for q in n1], *[float(q * 100) for q in org], *[float(q * 100) for q in size]) + G1[..., :3].astype('<f2').tobytes() + np.round((G1[..., 3:].astype(np.float32) * .5 + .5) * 255).clip(0, 255).astype(np.uint8).tobytes(); open(O + name + '_gi.bin.new', 'wb').write(raw); os.replace(O + name + '_gi.bin.new', O + name + '_gi.bin')
    print('wrote', name, 'max a %.3f median a %.5f' % (G1[..., :3].max(), np.median(G1[..., :3].astype(np.float32) @ LUM)), '%.0f s' % (time.time() - t0), flush=True)
