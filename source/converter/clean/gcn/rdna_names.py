import collections
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import rdna_dis

from rdna_ops import T as _T


def name(enc, op):
    t = _T.get
    if enc == "VOP3":
        if op < 0x100:
            n = t("VOPC", {}).get(str(op))
            return ("%s_e64" % n) if n else None
        native = t("VOP3", {}).get(str(op))
        if native:
            return native
        if op < 0x140:
            n = t("VOP2", {}).get(str(op - 0x100))
            return ("%s_e64" % n) if n else None
        if 0x180 <= op < 0x200:
            n = t("VOP1", {}).get(str(op - 0x180))
            return ("%s_e64" % n) if n else None
        return None
    if enc in ("FLAT?",):
        enc = "FLAT"
    if enc == "EXP":
        return "exp"
    if enc == "VINTRP":
        return {0: "v_interp_p1_f32", 1: "v_interp_p2_f32", 2: "v_interp_mov_f32"}.get(op)
    n = t(enc, {}).get(str(op))
    if not n and enc in ("GLOBAL", "SCRATCH"):
        f = t("FLAT", {}).get(str(op))
        if f:
            n = enc.lower() + f[len("flat"):] if f.startswith("flat") else f
    return n


def main():
    freq = collections.Counter()
    for f in glob.glob(os.path.join(HERE, "..", "out", "shaders", "*.bin")):
        d = open(f, "rb").read()
        code = struct.unpack("<%dI" % (len(d) // 4), d[: len(d) // 4 * 4])
        for _, e, o, _ in rdna_dis.decode(code):
            freq[(e, o)] += 1
    unnamed = [(k, c) for k, c in freq.items() if not name(*k)]
    print("%d distinct opcodes, %d unnamed" % (len(freq), len(unnamed)))
    for (e, o), c in sorted(unnamed, key=lambda x: -x[1]):
        print("  UNNAMED %-7s 0x%03x %8d" % (e, o, c))
    print("top 30:")
    for (e, o), c in freq.most_common(30):
        print("  %-7s 0x%03x %-28s %8d" % (e, o, name(e, o), c))


if __name__ == "__main__":
    main()
