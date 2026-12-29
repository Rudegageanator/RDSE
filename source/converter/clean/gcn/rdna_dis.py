import collections
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LITERAL = 255
DPP16, DPP8, SDWA = 0xFA, 0xE9, 0xF9


def decode_one(code, i):
    w = code[i]
    top9, top7, top6, top4, top2 = w >> 23, w >> 25, w >> 26, w >> 28, w >> 30
    if top9 == 0b101111101:
        n = 1 + (1 if (w & 0xFF) == LITERAL else 0)
        return "SOP1", (w >> 8) & 0xFF, n
    if top9 == 0b101111110:
        n = 1 + (1 if (w & 0xFF) == LITERAL or ((w >> 8) & 0xFF) == LITERAL else 0)
        return "SOPC", (w >> 16) & 0x7F, n
    if top9 == 0b101111111:
        return "SOPP", (w >> 16) & 0x7F, 1
    if top4 == 0b1011:
        op = (w >> 23) & 0x1F
        return "SOPK", op, 2 if op == 0x15 else 1
    if top2 == 0b10:
        n = 1 + (1 if (w & 0xFF) == LITERAL or ((w >> 8) & 0xFF) == LITERAL else 0)
        return "SOP2", (w >> 23) & 0x7F, n
    if top7 == 0b0111111:
        src0 = w & 0x1FF
        return "VOP1", (w >> 9) & 0xFF, 1 + vop_extra(src0)
    if top7 == 0b0111110:
        src0 = w & 0x1FF
        return "VOPC", (w >> 17) & 0xFF, 1 + vop_extra(src0)
    if (w >> 31) == 0:
        src0 = w & 0x1FF
        op = (w >> 25) & 0x3F
        extra = vop_extra(src0)
        if op in (0x20, 0x21, 0x2C, 0x2D, 0x37):
            extra = max(extra, 1)
        return "VOP2", op, 1 + extra
    if top6 == 0b110101:
        w1 = code[i + 1]
        srcs = [w1 & 0x1FF, (w1 >> 9) & 0x1FF, (w1 >> 18) & 0x1FF]
        return "VOP3", (w >> 16) & 0x3FF, 2 + (1 if LITERAL in srcs else 0)
    if (w >> 24) == 0b11001100:
        w1 = code[i + 1]
        srcs = [w1 & 0x1FF, (w1 >> 9) & 0x1FF, (w1 >> 18) & 0x1FF]
        return "VOP3P", (w >> 16) & 0x7F, 2 + (1 if LITERAL in srcs else 0)
    if top6 == 0b111101:
        return "SMEM", (w >> 18) & 0xFF, 2
    if top6 == 0b110010:
        return "VINTRP", (w >> 16) & 0x3, 1
    if top6 == 0b110110:
        return "DS", (w >> 18) & 0xFF, 2
    if top6 == 0b110111:
        seg = (w >> 14) & 3
        return ("FLAT", "SCRATCH", "GLOBAL", "FLAT?")[seg], (w >> 18) & 0x7F, 2
    if top6 == 0b111000:
        return "MUBUF", (w >> 18) & 0x7F, 2
    if top6 == 0b111010:
        w1 = code[i + 1]
        return "MTBUF", ((w >> 16) & 0x7) | (((w1 >> 21) & 1) << 3), 2
    if top6 == 0b111100:
        nsa = (w >> 1) & 3
        return "MIMG", ((w >> 18) & 0x7F) | (((w >> 0) & 1) << 7), 2 + nsa
    if top6 == 0b111110:
        return "EXP", 0, 2
    return "UNKNOWN", w, 1


def vop_extra(src0):
    if src0 == LITERAL or src0 in (DPP16, DPP8, SDWA):
        return 1
    return 0


SOPP_BRANCHES = {0x02, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x17, 0x18, 0x19, 0x1A}


def decode(code):
    i = 0
    out = []
    furthest = 0
    while i < len(code):
        enc, op, n = decode_one(code, i)
        out.append((i, enc, op, n))
        if enc == "SOPP" and op in SOPP_BRANCHES:
            simm = code[i] & 0xFFFF
            simm = simm - 0x10000 if simm & 0x8000 else simm
            furthest = max(furthest, i + 1 + simm)
        i += n
        if enc == "SOPP" and op == 1 and i > furthest:
            break
    return out


def main():
    files = sys.argv[1:] or glob.glob(os.path.join(HERE, "..", "out", "shaders", "*.bin"))
    by_enc = collections.Counter()
    by_op = collections.Counter()
    unknown = 0
    total = 0
    shaders_with_unknown = 0
    for f in files:
        data = open(f, "rb").read()
        code = struct.unpack("<%dI" % (len(data) // 4), data[: len(data) // 4 * 4])
        bad = 0
        for _, enc, op, _n in decode(code):
            total += 1
            by_enc[enc] += 1
            by_op[(enc, op)] += 1
            if enc == "UNKNOWN":
                bad += 1
        unknown += bad
        shaders_with_unknown += bad > 0
    print("%d shaders, %d instructions, %d distinct (encoding, opcode) pairs" % (len(files), total, len(by_op)))
    print("unknown encodings: %d instructions in %d shaders" % (unknown, shaders_with_unknown))
    print("by encoding:", ", ".join("%s %d" % kv for kv in by_enc.most_common()))
    print("top opcodes:")
    for (enc, op), c in by_op.most_common(40):
        print("  %-7s 0x%03x  %8d" % (enc, op, c))


if __name__ == "__main__":
    main()
