import sys, json, struct, numpy as np
G = 2.0
args = sys.argv[1:]; FINE = '--fine' in args; args = [x for x in args if x != '--fine']; name = args.pop(0); only = None
if args[0] == '--files': args.pop(0); only = args.pop(0).split(',')
P = []; S = []; V = []
for f in args:
    z = np.load(f, allow_pickle=True); files = [str(x) for x in z['files']]
    ok = np.array([('void' not in files[i]) and (only is None or any(o in files[i] for o in only)) for i in z['file_index']])
    k = ~z['reserved'] & ok
    P.append(z['pos_m'][k]); S.append(z['spacing_m'][k]); V.append(z['irr6'][k])
P = np.concatenate(P).astype(np.float64); S = np.concatenate(S).astype(np.float64); I = np.concatenate(V).astype(np.float64)
a = I.mean(1)
b = np.stack([(I[:, 0] - I[:, 1]) / 2, (I[:, 4] - I[:, 5]) / 2, (I[:, 2] - I[:, 3]) / 2], 1)
Pu = P[:, [0, 2, 1]]
fine = Pu[S <= 2] if (S <= 2).sum() > 100 else Pu
lo = np.floor((np.percentile(fine, 0.5, 0) - 8) / G) * G; hi = np.ceil((np.percentile(fine, 99.5, 0) + 8) / G) * G
dims = ((hi - lo) / G).astype(int) + 1
if FINE:
    G = 1.0; lo = lo - 0.5; dims = dims * 2; hi = lo + (dims - 1) * G
print(name, 'probes', len(P), 'grid', dims, '%.2fM voxels' % (np.prod(dims) / 1e6), 'lo m', lo, 'hi m', hi)
val = np.concatenate([a, b.reshape(-1, 9)], 1)
out = np.zeros(tuple(dims) + (12,), np.float32); filled = np.zeros(tuple(dims), bool)
for s in np.unique(S):
    acc = np.zeros(tuple(dims) + (12,), np.float32); wsum = np.zeros(tuple(dims), np.float32)
    m = S == s; p = (Pu[m] - lo) / G; v = val[m]; r = int(np.ceil(s / G)); base = np.floor(p).astype(int)
    near = np.all((base >= -r - 1) & (base < dims + r + 1), 1); p, v, base = p[near], v[near], base[near]
    if not len(p): continue
    rng = np.arange(-r, r + 2)
    for dx in rng:
        for dy in rng:
            for dz in rng:
                c = base + (dx, dy, dz); w = np.prod(np.clip(1 - np.abs(c - p) * G / s, 0, None), 1) / s
                ok = (w > 0) & np.all(c >= 0, 1) & np.all(c < dims, 1)
                if not ok.any(): continue
                cc = c[ok]; np.add.at(wsum, (cc[:, 0], cc[:, 1], cc[:, 2]), w[ok]); np.add.at(acc, (cc[:, 0], cc[:, 1], cc[:, 2]), v[ok] * w[ok, None])
    take = ~filled & (wsum > 0); out[take] = acc[take] / wsum[take, None]; filled |= take; print('size %g m: %d cells' % (s, take.sum()))
print('filled %.1f%%' % (filled.mean() * 100)); it = 0
while not filled.all() and it < 300:
    s_ = np.zeros_like(out); n_ = np.zeros(filled.shape, np.float32)
    for ax in range(3):
        for sh in (1, -1):
            f2 = np.roll(filled, sh, ax); o2 = np.roll(out, sh, ax); e = [slice(None)] * 3; e[ax] = 0 if sh == 1 else -1; f2[tuple(e)] = False
            s_ += o2 * f2[..., None]; n_ += f2
    new = ~filled & (n_ > 0); out[new] = s_[new] / n_[new, None]; filled |= new; it += 1
A = out[..., :3]; B = out[..., 3:].reshape(out.shape[:3] + (3, 3))
lum = np.array([0.2126, 0.7152, 0.0722])
al = np.maximum(A @ lum, 1e-6); r = (B @ lum) / al[..., None]
ln = np.linalg.norm(r, axis=-1, keepdims=True); r = r / np.maximum(ln, 1)
X_, Y_, Z_ = dims
def dds3(path, vol, dxgi, bpp):
    hd = struct.pack('<4s7I44x2I4s20x5I', b'DDS ', 124, 0x1007 | 0x800000, Y_, X_, X_ * bpp, Z_, 1, 32, 4, b'DX10', 0x1000, 0x200000, 0, 0, 0) + struct.pack('<5I', dxgi, 4, 0, 1, 0)
    open(path, 'wb').write(hd + vol.tobytes())
va = np.concatenate([A, np.ones(A.shape[:3] + (1,), np.float32)], -1).transpose(2, 1, 0, 3).astype('<f2')
vd = np.concatenate([np.round((r * 0.5 + 0.5) * 255), np.full(r.shape[:3] + (1,), 255)], -1).clip(0, 255).astype(np.uint8).transpose(2, 1, 0, 3)
dds3('out/gi/%s_gi3_A.dds' % name, va, 10, 8); dds3('out/gi/%s_gi3_D.dds' % name, vd, 28, 4)
oc = lo * 100 - G * 50; sc = dims * G * 100
raw = struct.pack('<4s3i6f', b'DSGI', *[int(q) for q in dims], *[float(q) for q in oc], *[float(q) for q in sc])
raw += A.transpose(2, 1, 0, 3).astype('<f2').tobytes() + np.round((r * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8).transpose(2, 1, 0, 3).tobytes()
open('out/gi/%s_gi.bin' % name, 'wb').write(raw)
json.dump(dict(origin_cm=(lo * 100 - G * 50).tolist(), size_cm=(dims * G * 100).tolist(), dims=dims.tolist(), units='1000 cd/m2; light = A * max(0, 1 + (2D-1).n)'),
          open('out/gi/%s_gi2.json' % name, 'w'), indent=1)
print('wrote', name, 'max a %.3f median a %.4f' % (A.max(), np.median(A @ lum)))
