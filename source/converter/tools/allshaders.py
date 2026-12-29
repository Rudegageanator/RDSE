import os
import sys

import argparse
import collections
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.normpath(os.path.join(HERE, "..", ".."))
PGM_LO = (0x20C, 0x008, 0x088, 0x0C8, 0x148, 0x108)
FAKE_BASE = 0x00F0_0000_0000
MAGIC = 0x34333231


def fnv1a64(b):
    h = 0xCBF29CE484222325
    for x in b:
        h = ((h ^ x) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


_fnv_memo = {}


def fnv_cached(b):
    h = _fnv_memo.get(b)
    if h is None:
        h = _fnv_memo[b] = fnv1a64(b)
    return h


def header_regs(hdr):
    regs = {}
    for k in range(0x60, len(hdr) - 7, 8):
        r, v = struct.unpack_from("<II", hdr, k)
        if r == 0xFFFF:
            break
        regs.setdefault(r, v)
    return regs


def stage_of(regs):
    if 0x20C in regs: return "cs"
    if 0x0C8 in regs or 0x088 in regs: return "vs"
    if 0x008 in regs: return "ps"
    return "other"


def header_base_of(file_hdr, live_hdr):
    for off in (0x08, 0x18, 0x20, 0x28, 0x30, 0x38):
        v = struct.unpack_from("<Q", file_hdr, off)[0]
        if v:
            return (struct.unpack_from("<Q", live_hdr, off)[0] - v - off) & 0xFFFFFFFFFFFFFFFF
    return None


def live_header(hdr, code_addr, hbase=None):
    h = bytearray(hdr)
    n = len(h)
    if hbase is None:
        hbase = code_addr + ((struct.unpack_from("<I", h, 0x44)[0] + 0xFF) & ~0xFF)

    def fix(off):
        if off + 8 <= n:
            v = struct.unpack_from("<Q", h, off)[0]
            if v:
                struct.pack_into("<Q", h, off, (v + hbase + off) & 0xFFFFFFFFFFFFFFFF)

    for off in (0x08, 0x18, 0x20, 0x28, 0x30, 0x38):
        fix(off)
    ud = struct.unpack_from("<Q", h, 0x08)[0]
    if ud:
        rel = ud - hbase
        for i in range(5):
            if 0 <= rel + i * 8 and rel + i * 8 + 8 <= n:
                fix(rel + i * 8)
    struct.pack_into("<Q", h, 0x10, code_addr)
    regs_p = struct.unpack_from("<Q", h, 0x20)[0]
    count = struct.unpack_from("<I", h, 0x4C)[0]
    if regs_p and count:
        r0 = regs_p - hbase
        for i in range(count - 1):
            a = r0 + i * 8
            if a < 0 or a + 16 > n:
                break
            off, lo = struct.unpack_from("<II", h, a)
            if off not in PGM_LO or struct.unpack_from("<I", h, a + 8)[0] != off + 1:
                continue
            hi = struct.unpack_from("<I", h, a + 12)[0]
            addr = code_addr + ((lo << 8) | ((hi & 0xFF) << 40))
            struct.pack_into("<I", h, a + 4, (addr >> 8) & 0xFFFFFFFF)
            struct.pack_into("<I", h, a + 12, (hi & ~0xFF) | ((addr >> 40) & 0xFF))
            break
    return bytes(h[: min(n if n else 0x130, 0x4000)])


def parse_csdr(d):
    if len(d) < 8:
        raise ValueError("short file")
    cnt = struct.unpack_from("<I", d, 4)[0]
    if not 0 < cnt < 100000 or 8 + cnt * 20 > len(d):
        raise ValueError("bad program count %d" % cnt)
    for i in range(cnt):
        e = 8 + i * 20
        _kind, _x, csz, hsz, off = struct.unpack_from("<5I", d, e)
        c = e + 16 + off
        if c + csz + hsz > len(d) or csz == 0:
            raise ValueError("entry %d out of range" % i)
        hdr = d[c + csz: c + csz + hsz]
        if struct.unpack_from("<I", hdr, 0)[0] != MAGIC or struct.unpack_from("<II", hdr, 0x40) != (hsz, csz):
            raise ValueError("entry %d: header magic/sizes do not match" % i)
        yield c, d[c: c + csz], hdr


S_ENDPGM = b"\x00\x00\x81\xbf"


def has_endpgm(b):
    i = b.find(S_ENDPGM)
    while i >= 0:
        if i % 4 == 0:
            return True
        i = b.find(S_ENDPGM, i + 1)
    return False


def eboot_programs(d):
    out = []
    i = d.find(b"1234")
    runs, cur = [], []
    while i >= 0:
        ok = i + 0x48 <= len(d)
        if ok:
            hsz, csz = struct.unpack_from("<II", d, i + 0x40)
            ok = 0x60 <= hsz <= 0x4000 and 0 < csz < (16 << 20) and csz % 4 == 0 and struct.unpack_from("<Q", d, i + 0x10)[0] == 0
        if ok:
            if cur and cur[-1][0] + cur[-1][1] != i:
                runs.append(cur)
                cur = []
            cur.append((i, hsz, csz))
            i = d.find(b"1234", i + hsz)
        else:
            i = d.find(b"1234", i + 1)
    if cur:
        runs.append(cur)
    for run in runs:
        if len(run) < 4:
            continue
        end = run[-1][0] + run[-1][1]
        s0 = (end + 0xFF) & ~0xFF
        for s in range(s0, min(len(d), s0 + (8 << 20)), 0x100):
            pos, blobs, offs = s, [], []
            for (_h, _hs, cs) in run:
                b = d[pos: pos + cs]
                if len(b) != cs or not has_endpgm(b):
                    break
                blobs.append(b)
                offs.append(pos)
                pos = (pos + cs + 0xFF) & ~0xFF
            if len(blobs) == len(run):
                out += [(o, b, d[h: h + hs]) for o, b, (h, hs, _c) in zip(offs, blobs, run)]
                break
    return out


def pack_sets(packs):
    out = {}
    if not os.path.isdir(packs):
        return out
    for f in sorted(os.listdir(packs)):
        if not f.endswith(".pack"):
            continue
        s = set()
        for ln in open(os.path.join(packs, f), encoding="latin-1"):
            p = ln.split()
            if len(p) >= 2 and p[0] == "c" and len(p[1]) == 16:
                s.add(int.from_bytes(bytes.fromhex(p[1]), "little"))
            elif len(p) >= 2 and p[0] == "g" and len(p[1]) >= 32:
                for k in (0, 16):
                    v = int.from_bytes(bytes.fromhex(p[1][k:k + 16]), "little")
                    if v: s.add(v)
        out[f[:-5]] = s
    return out


def sources(a):
    stats = collections.Counter()
    for root, dirs, names in os.walk(a.data):
        dirs.sort()
        for nm in sorted(names):
            if not nm.endswith(".csdr"):
                continue
            trin = nm.endswith("_trinity.csdr")
            if trin and a.no_trinity:
                continue
            p = os.path.join(root, nm)
            rel = os.path.relpath(p, GAME).replace(os.sep, "/")
            grp = os.path.relpath(p, a.data).split(os.sep)[0]
            stats["csdr files"] += 1
            try:
                for off, code, hdr in parse_csdr(open(p, "rb").read()):
                    yield grp, rel, off, code, hdr, trin
            except (ValueError, struct.error) as e:
                stats["unparsed"] += 1
                print("  unparsed:", p, e)
    if a.eboot and os.path.exists(a.eboot):
        rel = os.path.relpath(a.eboot, GAME).replace(os.sep, "/")
        n = 0
        for off, code, hdr in eboot_programs(open(a.eboot, "rb").read()):
            n += 1
            yield "eboot", rel, off, code, hdr, False
        stats["eboot programs"] = n
    sources.stats = stats


def main():
    ap = argparse.ArgumentParser(description='', formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--data", default=os.path.join(GAME, "data", "shaders"))
    ap.add_argument("--eboot", default=os.path.join(GAME, "bin", "eboot.dll"), help="'' to skip the eboot's own programs")
    ap.add_argument("--cache", default=os.path.join(GAME, "cache", "shaders"))
    ap.add_argument("--hlsl", default=os.path.join(GAME, "cache", "hlsl"))
    ap.add_argument("--packs", default=os.path.join(GAME, "cache", "packs"))
    ap.add_argument("--out", help="staging folder for <hash>.bin/.hdr (never the cache)")
    ap.add_argument("--manifest", default=os.path.join(GAME, "source", "out", "allshaders", "game_shaders.tsv"),
                    help="master list of every program ('' = none). Proposed live copy: cache/shaders/_game_manifest.tsv")
    ap.add_argument("--report-only", action="store_true", help="no staging files (the manifest is still written)")
    ap.add_argument("--no-trinity", action="store_true")
    ap.add_argument("--verify", action="store_true",
                    help="for programs already dumped: rebuild .hdr at the dump's addresses and compare bytes")
    a = ap.parse_args()
    if not a.out and not a.report_only:
        ap.error("give --out <staging dir> or --report-only")
    cache_n = os.path.normcase(os.path.abspath(a.cache))
    for target in (a.out, a.manifest and os.path.dirname(a.manifest)):
        if target and os.path.normcase(os.path.abspath(target)).startswith(os.path.normcase(os.path.abspath(os.path.join(GAME, "cache")))):
            ap.error("this tool never writes into the cache folder: %s" % target)
    if a.out:
        os.makedirs(a.out, exist_ok=True)

    cached = set()
    if os.path.isdir(a.cache):
        for f in os.listdir(a.cache):
            if f.endswith(".bin") and len(f) == 20:
                cached.add(int(f[:16], 16))
    converted = set()
    if os.path.isdir(a.hlsl):
        for f in os.listdir(a.hlsl):
            if f.endswith(".dxil") and len(f) == 21:
                try: converted.add(int(f[:16], 16))
                except ValueError: pass
    levels = pack_sets(a.packs)

    progs = {}
    variants = {}
    verified = {}
    total = 0
    for grp, rel, off, code, hdr, trin in sources(a):
        total += 1
        h = fnv_cached(code)
        variants.setdefault(h, set()).add(bytes(live_header(hdr, FAKE_BASE)[0x60:]))
        if a.verify and h in cached and not verified.get(h):
            cp = os.path.join(a.cache, "%016x" % h)
            if os.path.exists(cp + ".hdr"):
                live = open(cp + ".hdr", "rb").read()
                mine = live_header(hdr, struct.unpack_from("<Q", live, 0x10)[0], header_base_of(hdr, live))
                verified[h] = mine == live and open(cp + ".bin", "rb").read() == code
        r = progs.get(h)
        if r:
            r["n"] += 1
            if not trin and r["trin"]:
                r.update(group=grp, src=rel, off=off, trin=False)
            continue
        progs[h] = dict(stage=stage_of(header_regs(hdr)), size=len(code), group=grp, src=rel, off=off, trin=trin, n=1)
        if a.out:
            name = os.path.join(a.out, "%016x" % h)
            if not os.path.exists(name + ".bin"):
                open(name + ".bin", "wb").write(code)
                open(name + ".hdr", "wb").write(live_header(hdr, FAKE_BASE | ((h & 0xFFFFF) << 12)))

    found = set(progs)
    st = sources.stats
    print("read: %d csdr files (unparsed %d), %d eboot programs; %d program instances, %d distinct programs" % (
        st["csdr files"], st["unparsed"], st["eboot programs"], total, len(found)))
    print("  by source:", dict(collections.Counter(v["group"] for v in progs.values())))
    print("  only in *_trinity files (PS5 Pro variants):", sum(1 for v in progs.values() if v["trin"]))
    by_stage = collections.Counter(v["stage"] for v in progs.values())
    print("by stage: all / dumped / converted (.dxil) / new")
    for s in sorted(by_stage):
        ks = [k for k, v in progs.items() if v["stage"] == s]
        print("  %-5s %6d / %6d / %6d / %6d" % (s, len(ks), sum(k in cached for k in ks), sum(k in converted for k in ks), sum(k not in cached for k in ks)))
    print("cache dumps found offline: %d of %d (%.2f%%)" % (len(cached & found), len(cached), 100.0 * len(cached & found) / max(1, len(cached))))
    miss = sorted(cached - found)
    if miss:
        print("  dumps NOT found offline:", " ".join("%016x" % m for m in miss[:20]), "..." if len(miss) > 20 else "")
    multi = [k for k, v in variants.items() if len(v) > 1]
    print("code with more than one header (a dump keeps the header the game creates first): %d %s" % (
        len(multi), " ".join("%016x" % k for k in multi[:10])))
    if a.verify:
        bad_v = [k for k, v in verified.items() if not v]
        print("verify: %d of %d dumped programs rebuilt byte-identical (.bin and .hdr)%s" % (
            len(verified) - len(bad_v), len(verified), (", different: " + " ".join("%016x" % k for k in bad_v[:10])) if bad_v else ""))
    for lvl, s in levels.items():
        print("  level pack %-24s %5d shaders, %5d found offline (%.1f%%)" % (lvl, len(s), len(s & found), 100.0 * len(s & found) / max(1, len(s))))

    if a.manifest:
        os.makedirs(os.path.dirname(a.manifest), exist_ok=True)
        with open(a.manifest, "w", encoding="utf-8", newline="\n") as o:
            o.write("# every GPU program of the game (tools/allshaders.py). hash = FNV-1a64 of the code bytes, as libagc.cpp dump_shader.\n"
                    "# source: file relative to the game folder; offset: of the code in that file. archive: data/shaders top folder or eboot.\n"
                    "# levels: levels whose pipeline pack (cache/packs) used it so far ('-' = none recorded; shaders are global, not per level).\n"
                    "# variants: distinct headers for the same code. dumped: cache/shaders/<hash>.bin; converted: cache/hlsl/<hash>.dxil\n")
            o.write("hash\tstage\tsize\tsource\toffset\tarchive\tlevels\ttrinity_only\tcopies\tvariants\tdumped\tconverted\n")
            for h in sorted(progs):
                v = progs[h]
                lv = ",".join(l for l, s in levels.items() if h in s) or "-"
                o.write("%016x\t%s\t%d\t%s\t0x%x\t%s\t%s\t%d\t%d\t%d\t%d\t%d\n" % (
                    h, v["stage"], v["size"], v["src"], v["off"], v["group"], lv, v["trin"], v["n"], len(variants[h]),
                    h in cached, h in converted))
        print("manifest: %s (%d lines)" % (a.manifest, len(progs)))


if __name__ == "__main__":
    main()
