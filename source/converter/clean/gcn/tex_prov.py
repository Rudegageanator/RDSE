SMEM_COUNTS = {"s_load_dword": 1, "s_load_dwordx2": 2, "s_load_dwordx4": 4, "s_load_dwordx8": 8,
               "s_load_dwordx16": 16, "s_buffer_load_dword": 1, "s_buffer_load_dwordx2": 2,
               "s_buffer_load_dwordx4": 4, "s_buffer_load_dwordx8": 8, "s_buffer_load_dwordx16": 16}
VOP3B = ("v_add_co_u32", "v_sub_co_u32", "v_subrev_co_u32", "v_add_co_ci_u32", "v_sub_co_ci_u32", "v_subrev_co_ci_u32",
         "v_div_scale_f32", "v_div_scale_f64", "v_mad_u64_u32", "v_mad_i64_i32")


def _sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


_NODES = {}


def _contig(prov, r, n):
    first = prov.get(r)
    if first is None:
        return None
    node, k = first
    if all(prov.get(r + j) == (node, k + j) for j in range(1, n)):
        return "%s@%d" % (node, k)
    if node not in _NODES:
        return None
    base, off, b = _NODES[node]
    addr = off + 4 * k
    for j in range(1, n):
        p = prov.get(r + j)
        if p is None or p[0] not in _NODES:
            return None
        b2, o2, bb = _NODES[p[0]]
        if b2 != base or bb != b or o2 + 4 * p[1] != addr + 4 * j:
            return None
    return "L(%s,%d,%d)@0" % (base, addr, b)


def analyze(insts, nuser, base=0, sites=None):
    prov = {base + i: ("U", i) for i in range(nuser)}
    out = []
    seen = set()
    index = {}

    def forget(*regs):
        for r in regs:
            prov.pop(r, None)

    for ins in insts:
        e, n, w = ins.enc, ins.name, ins.w
        if e == "SOP1":
            dst, src = (w[0] >> 16) & 0x7F, w[0] & 0xFF
            wide = n.endswith("_b64") or n.endswith("_u64") or n.endswith("_i64") or "saveexec" in n
            if n == "s_mov_b32":
                p = prov.get(src) if src < 128 else None
                forget(dst)
                if p: prov[dst] = p
            elif n == "s_mov_b64":
                p0 = prov.get(src) if src < 127 else None
                p1 = prov.get(src + 1) if src < 127 else None
                forget(dst, dst + 1)
                if p0: prov[dst] = p0
                if p1: prov[dst + 1] = p1
            else:
                forget(dst, dst + 1) if wide else forget(dst)
            if "saveexec" in n:
                forget(126, 127)
        elif e == "SOP2":
            dst = (w[0] >> 16) & 0x7F
            wide = "_b64" in n or "_u64" in n or "_i64" in n
            forget(dst, dst + 1) if wide else forget(dst)
        elif e == "SOPK":
            if not n.startswith("s_cmpk"):
                forget((w[0] >> 16) & 0x7F)
        elif e == "SMEM":
            if n not in SMEM_COUNTS:
                if n in ("s_memtime", "s_memrealtime"):
                    d = (w[0] >> 6) & 0x7F
                    forget(d, d + 1)
                continue
            sbase = (w[0] & 0x3F) * 2
            sdata = (w[0] >> 6) & 0x7F
            off = _sx(w[1] & 0x1FFFFF, 21)
            soff = (w[1] >> 25) & 0x7F
            base = _contig(prov, sbase, 2)
            cnt = SMEM_COUNTS[n]
            forget(*range(sdata, sdata + cnt))
            if base is not None and soff == 0x7D:
                node = "L(%s,%d,%d)" % (base, off, 1 if n.startswith("s_buffer") else 0)
                _NODES[node] = (base, off, 1 if n.startswith("s_buffer") else 0)
                for k in range(cnt):
                    prov[sdata + k] = (node, k)
        elif e == "VOP1":
            if n == "v_readfirstlane_b32":
                forget((w[0] >> 17) & 0xFF)
        elif e == "VOPC":
            forget(126, 127) if n.startswith("v_cmpx") else forget(106, 107)
        elif e == "VOP2":
            if "_co_" in n or n.startswith(("v_addc", "v_subb", "v_cndmask")):
                forget(106, 107)
        elif e == "VOP3":
            vdst = w[0] & 0xFF
            if n.startswith("v_cmpx"):
                forget(126, 127)
            elif n.startswith(("v_readlane", "v_cmp", "v_readfirstlane")):
                forget(vdst, vdst + 1)
            if n.startswith(VOP3B):
                sd = (w[0] >> 8) & 0x7F
                forget(sd, sd + 1)
        elif e == "MIMG":
            if not n.startswith("image_"):
                continue
            dim = (w[0] >> 3) & 7
            srsrc, ssamp = ((w[1] >> 16) & 0x1F) * 4, ((w[1] >> 21) & 0x1F) * 4
            if n.startswith("image_sample") or n.startswith("image_gather4") or n == "image_get_lod":
                mods = set(n.split("_")[2:])
                tu, su = dim, 0x20 | (0x40 if "c" in mods else 0)
                srcs = [("tex", tu, _contig(prov, srsrc, 8)), ("smp", su, _contig(prov, ssamp, 4))]
            elif n in ("image_load", "image_load_mip", "image_get_resinfo"):
                srcs = [("tex", dim, _contig(prov, srsrc, 8))]
            elif n == "image_store" or n.startswith("image_atomic_"):
                srcs = [("tex", dim | 0x10, _contig(prov, srsrc, 8))]
            else:
                srcs = []
            for kind, usage, src in srcs:
                if src is None:
                    continue
                line = "%s=%d;%s" % (kind, usage, src)
                if line not in seen:
                    seen.add(line)
                    index[line] = len(out)
                    out.append(line)
                if sites is not None:
                    sites.setdefault(id(ins), {})[kind] = index[line]
    return out
