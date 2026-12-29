import os
import re
import sys
import time

sys.setrecursionlimit(100000)


class StructureError(Exception):
    pass


class Block(object):
    __slots__ = ("lines", "term", "synth", "assign")

    def __init__(self, lines, term, synth=False, assign=None):
        self.lines = list(lines)
        self.term = tuple(term)
        self.synth = synth
        self.assign = assign


def _succs(term):
    if term[0] == "jump":
        return [term[1]]
    if term[0] == "cond":
        return [term[2], term[3]]
    return []


_EXIT = ("sc_exit",)


def _normalize(blocks, entry):
    out = {}
    need_exit = False
    if entry not in blocks:
        raise StructureError("entry %r is not a block" % (entry,))
    work = [entry]
    while work:
        b = work.pop()
        if b in out:
            continue
        src = blocks[b]
        t = tuple(src.term)
        if t[0] not in ("jump", "cond", "end"):
            raise StructureError("bad terminator %r" % (t,))
        fix = lambda x: x if x in blocks else _EXIT
        if t[0] == "jump":
            t = ("jump", fix(t[1]))
        elif t[0] == "cond":
            t = ("cond", t[1], fix(t[2]), fix(t[3]))
            if t[2] == t[3]:
                t = ("jump", t[2])
        out[b] = Block(src.lines, t, getattr(src, "synth", False), getattr(src, "assign", None))
        for s in _succs(t):
            if s is _EXIT or s == _EXIT:
                need_exit = True
            else:
                work.append(s)
    if need_exit:
        out[_EXIT] = Block([], ("end",), synth=True)
    return out


class _Graph(object):

    def __init__(self, blocks, entry):
        self.blocks = blocks
        self.entry = entry
        self.succ = dict((b, _succs(blk.term)) for b, blk in blocks.items())
        self.pred = dict((b, []) for b in blocks)
        for b, ss in self.succ.items():
            for s in ss:
                self.pred[s].append(b)
        seen = set([entry])
        post = []
        stack = [(entry, 0)]
        while stack:
            b, i = stack.pop()
            ss = self.succ[b]
            if i < len(ss):
                stack.append((b, i + 1))
                s = ss[i]
                if s not in seen:
                    seen.add(s)
                    stack.append((s, 0))
            else:
                post.append(b)
        self.rpo = post[::-1]
        self.idx = dict((b, i) for i, b in enumerate(self.rpo))
        if len(self.rpo) != len(blocks):
            raise StructureError("unreachable blocks after normalisation")
        idom = {entry: entry}
        idx = self.idx
        changed = True
        while changed:
            changed = False
            for b in self.rpo[1:]:
                new = None
                for p in self.pred[b]:
                    if p not in idom:
                        continue
                    if new is None:
                        new = p
                    else:
                        a, c = p, new
                        while a != c:
                            while idx[a] > idx[c]:
                                a = idom[a]
                            while idx[c] > idx[a]:
                                c = idom[c]
                        new = a
                if idom.get(b) != new:
                    idom[b] = new
                    changed = True
        self.idom = idom
        kids = dict((b, []) for b in blocks)
        for b in self.rpo[1:]:
            kids[idom[b]].append(b)
        self.tin, self.tout = {}, {}
        t = 0
        stack = [(entry, 0)]
        self.tin[entry] = 0
        while stack:
            b, i = stack.pop()
            if i < len(kids[b]):
                stack.append((b, i + 1))
                t += 1
                self.tin[kids[b][i]] = t
                stack.append((kids[b][i], 0))
            else:
                t += 1
                self.tout[b] = t

    def dom(self, a, b):
        return self.tin[a] <= self.tin[b] and self.tout[b] <= self.tout[a]

    def natural_loops(self):
        loops = {}
        for u in self.rpo:
            for h in self.succ[u]:
                if self.dom(h, u):
                    body = loops.setdefault(h, set([h]))
                    work = [u]
                    while work:
                        n = work.pop()
                        if n in body:
                            continue
                        body.add(n)
                        work.extend(self.pred[n])
        return loops


def _sccs(nodes, succ):
    index = {}
    low = {}
    on = set()
    st = []
    out = []
    cnt = [0]
    for root in nodes:
        if root in index:
            continue
        work = [(root, 0)]
        index[root] = low[root] = cnt[0]
        cnt[0] += 1
        st.append(root)
        on.add(root)
        while work:
            v, i = work.pop()
            ss = [s for s in succ[v] if s in nodes]
            if i < len(ss):
                work.append((v, i + 1))
                w = ss[i]
                if w not in index:
                    index[w] = low[w] = cnt[0]
                    cnt[0] += 1
                    st.append(w)
                    on.add(w)
                    work.append((w, 0))
                elif w in on:
                    low[v] = min(low[v], index[w])
            else:
                if low[v] == index[v]:
                    comp = []
                    while True:
                        w = st.pop()
                        on.discard(w)
                        comp.append(w)
                        if w == v:
                            break
                    if len(comp) > 1 or v in succ[v]:
                        out.append(set(comp))
                if work:
                    p = work[-1][0]
                    low[p] = min(low[p], low[v])
    return out


def _find_irreducible(g):
    work = [set(g.rpo)]
    while work:
        nodes = work.pop()
        for comp in _sccs(sorted(nodes, key=lambda b: g.idx[b]), g.succ):
            entries = set(n for n in comp if n == g.entry or any(p not in comp for p in g.pred[n]))
            if len(entries) > 1:
                return comp, entries
            if len(entries) == 1:
                work.append(comp - entries)
    return None


def _add_dispatch(blocks, g, comp, entries, k):
    var = "sc_pc%d" % k
    ents = sorted(entries, key=lambda b: g.idx[b])
    n = len(ents)
    if n < 2:
        return g.entry
    d = [("sc_d", k, j) for j in range(n - 1)]
    for j in range(n - 1):
        blocks[d[j]] = Block([], ("cond", ("eq", var, j + 1), ents[j], d[j + 1] if j + 1 < n - 1 else ents[n - 1]), synth=True)
    num = dict((e, j + 1) for j, e in enumerate(ents))

    def setter(t, inside):
        key = ("sc_s", k, num[t], 1 if inside else 0)
        if key not in blocks:
            blocks[key] = Block(["%s = %du;" % (var, num[t])], ("jump", d[0]), synth=True, assign=(var, num[t]))
        return key

    for u in list(g.rpo):
        blk = blocks[u]
        t = blk.term
        ins = u in comp
        if t[0] == "jump" and t[1] in entries:
            blk.term = ("jump", setter(t[1], ins))
        elif t[0] == "cond" and (t[2] in entries or t[3] in entries):
            blk.term = ("cond", t[1],
                        setter(t[2], ins) if t[2] in entries else t[2],
                        setter(t[3], ins) if t[3] in entries else t[3])
    if g.entry in entries:
        return setter(g.entry, False)
    return g.entry



def _build_tree(blocks, g):
    loops = g.natural_loops()
    idx = g.idx
    inside = dict((b, []) for b in blocks)
    follow = dict((h, []) for h in loops)
    hoisted = set()
    for y in g.rpo[1:]:
        x = g.idom[y]
        best = None
        for h, body in loops.items():
            if x in body and y not in body and (best is None or len(body) > len(loops[best])):
                best = h
        if best is None:
            inside[x].append(y)
        else:
            follow[best].append(y)
            hoisted.add(y)
    nfwd = {}
    for b in blocks:
        nfwd[b] = sum(1 for p in g.pred[b] if not g.dom(b, p))

    def inline(x, t):
        return t not in hoisted and t != g.entry and g.idom[t] == x and nfwd[t] == 1

    def branch(x, t):
        if g.dom(t, x):
            if t not in loops:
                raise StructureError("back edge to a non-header")
            return [("br", "cont", t)]
        if inline(x, t):
            return tree(t)
        return [("br", "exit", t)]

    def tree(x):
        term = blocks[x].term
        acc = [("code", x)]
        if term[0] == "end":
            acc.append(("return",))
        elif term[0] == "jump":
            acc += branch(x, term[1])
        else:
            acc.append(("if", term[1], branch(x, term[2]), branch(x, term[3])))
        for y in sorted(inside[x], key=lambda b: idx[b]):
            if not inline(x, y):
                acc = [("block", y, acc)] + tree(y)
        if x in loops:
            acc = [("loop", x, acc)]
            for y in sorted(follow[x], key=lambda b: idx[b]):
                acc = [("block", y, acc)] + tree(y)
        return acc

    return tree(g.entry), len(loops)



BR_VAR = "sc_br"


class _Restart(Exception):
    pass


class _Frame(object):
    __slots__ = ("kind", "label", "brk", "cnt", "breakable", "passthru")

    def __init__(self, kind, label, brk, cnt, breakable):
        self.kind, self.label, self.brk, self.cnt, self.breakable = kind, label, brk, cnt, breakable
        self.passthru = {}


class _Lowerer(object):
    def __init__(self, needed):
        self.needed = needed
        self.nfresh = 0
        self.ids = {}
        self.multilevel = 0
        self.once = 0

    def fresh(self):
        self.nfresh += 1
        return self.nfresh

    def seq(self, stmts, cont, ctx):
        out = []
        n = len(stmts)
        for i, s in enumerate(stmts):
            follow = cont if i == n - 1 else self.fresh()
            k = s[0]
            if k == "code" or k == "return":
                out.append(s)
            elif k == "if":
                out.append(("if", s[1], self.seq(s[2], follow, ctx), self.seq(s[3], follow, ctx)))
            elif k == "loop":
                fr = _Frame("L", s[1], follow, self.fresh(), True)
                body = self.seq(s[2], fr.cnt, ctx + [fr])
                out.append(("loop", body))
                out += self.post(fr, ctx)
            elif k == "block":
                fr = _Frame("B", s[1], follow, None, s[1] in self.needed)
                body = self.seq(s[2], follow, ctx + [fr])
                if fr.breakable:
                    self.once += 1
                    out.append(("once", body))
                    out += self.post(fr, ctx)
                else:
                    out += body
            elif k == "br":
                out += self.br(s, follow, ctx)
            else:
                raise StructureError("bad node %r" % (k,))
        return out

    def br(self, s, follow, ctx):
        kind, label = s[1], s[2]
        t = None
        for fr in reversed(ctx):
            if kind == "cont" and fr.kind == "L" and fr.label == label:
                t = fr.cnt
                break
            if kind == "exit" and fr.kind == "B" and fr.label == label:
                t = fr.brk
                break
        if t is None:
            raise StructureError("branch to %r: label is not in scope" % (label,))
        if t == follow:
            return []
        brk = [fr for fr in reversed(ctx) if fr.breakable]
        for j, fr in enumerate(brk):
            act = None
            if fr.kind == "L" and t == fr.cnt:
                act = "continue"
            elif t == fr.brk:
                act = "break"
            if act is None:
                continue
            if j == 0:
                return [(act,)]
            key = (id(fr), act)
            if key not in self.ids:
                self.ids[key] = len(self.ids) + 1
            n = self.ids[key]
            for inner in brk[:j]:
                inner.passthru[n] = (fr, act)
            self.multilevel += 1
            return [("set", BR_VAR, n), ("break",)]
        for fr in reversed(ctx):
            if fr.kind == "B" and fr.brk == t and not fr.breakable:
                self.needed.add(fr.label)
                raise _Restart()
        raise StructureError("branch to %r: no construct to leave" % (label,))

    def post(self, fr, ctx):
        if not fr.passthru:
            return []
        parent = None
        for p in reversed(ctx):
            if p.breakable:
                parent = p
                break
        if parent is None:
            raise StructureError("multi-level branch without an outer construct")
        out = []
        generic = False
        for n in sorted(fr.passthru):
            tfr, act = fr.passthru[n]
            if tfr is parent:
                out.append(("if", ("eq", BR_VAR, n), [("set", BR_VAR, 0), (act,)], []))
            else:
                generic = True
        if generic:
            out.append(("if", ("ne0", BR_VAR), [("break",)], []))
        return out


def _falls(seq):
    if not seq:
        return True
    k = seq[-1][0]
    if k in ("break", "continue", "return"):
        return False
    if k == "if":
        return _falls(seq[-1][2]) or _falls(seq[-1][3])
    return True


def _flatten(stmts):
    out = []
    for s in stmts:
        k = s[0]
        if k == "if":
            a, b = _flatten(s[2]), _flatten(s[3])
            if b and not _falls(a):
                out.append(("if", s[1], a, []))
                out += b
            elif a and b and not _falls(b):
                out.append(("if", ("not", s[1]), b, []))
                out += a
            else:
                out.append(("if", s[1], a, b))
        elif k in ("loop", "once"):
            out.append((k, _flatten(s[1])))
        else:
            out.append(s)
    return out


def _cond_str(c):
    if isinstance(c, str):
        return c
    if c[0] == "eq":
        return "%s == %du" % (c[1], c[2])
    if c[0] == "ne0":
        return "%s != 0u" % c[1]
    if c[0] == "not":
        return "!(%s)" % _cond_str(c[1])
    raise StructureError("bad condition %r" % (c,))


def _emit(stmts, blocks, guard, ind, step, out, depth, st):
    st["max_depth"] = max(st["max_depth"], depth)
    for s in stmts:
        k = s[0]
        if k == "code":
            for ln in blocks[s[1]].lines:
                out.append(ind + ln)
        elif k == "if":
            c, a, b = s[1], s[2], s[3]
            if not a and not b:
                continue
            if not a:
                c, a, b = ("not", c), b, []
            out.append("%s[branch] if (%s) {" % (ind, _cond_str(c)))
            _emit(a, blocks, guard, ind + step, step, out, depth + 1, st)
            if b:
                out.append(ind + "} else {")
                _emit(b, blocks, guard, ind + step, step, out, depth + 1, st)
            out.append(ind + "}")
        elif k == "loop":
            st["loops"] = st.get("loops", 0) + 1
            gk = "gk%d" % st["loops"]
            out.append("%s[loop] for (uint %s = 0; %s < %du; ++%s) {" % (ind, gk, gk, guard, gk))
            _emit(s[1], blocks, guard, ind + step, step, out, depth + 1, st)
            out.append(ind + "}")
        elif k == "once":
            out.append(ind + "do {")
            _emit(s[1], blocks, guard, ind + step, step, out, depth + 1, st)
            out.append(ind + "} while (false);")
        elif k == "set":
            out.append("%s%s = %du;" % (ind, s[1], s[2]))
        else:
            out.append("%s%s;" % (ind, k))


def structure_tree(blocks, entry, force_dispatch=False):
    blks = _normalize(blocks, entry)
    st = {"blocks": sum(1 for b in blks.values() if not b.synth),
          "unreachable": sum(1 for b in blocks if b not in blks),
          "fallback_regions": 0, "fallback_entries": [], "whole_program_fallback": False}
    for attempt in (0, 1):
        g = _Graph(blks, entry)
        if attempt == 1 or force_dispatch:
            st["whole_program_fallback"] = True
            entry = _add_dispatch(blks, g, set(g.rpo), set(g.rpo), st["fallback_regions"])
            st["fallback_regions"] += 1
            g = _Graph(blks, entry)
        while True:
            irr = _find_irreducible(g)
            if irr is None:
                break
            st["fallback_entries"].append(sorted((e for e in irr[1]), key=lambda b: g.idx[b]))
            entry = _add_dispatch(blks, g, irr[0], irr[1], st["fallback_regions"])
            st["fallback_regions"] += 1
            g = _Graph(blks, entry)
        try:
            tree, nloops = _build_tree(blks, g)
            needed = set()
            while True:
                low = _Lowerer(needed)
                try:
                    out = low.seq(tree, 0, [])
                    break
                except _Restart:
                    continue
        except StructureError:
            if attempt == 1 or force_dispatch:
                raise
            continue
        break
    st["loops"] = nloops
    st["do_once_blocks"] = low.once
    st["multilevel_breaks"] = low.multilevel
    st["uses_br"] = bool(low.ids)
    return _flatten(out), blks, st


def structure(blocks, entry, guard=262144, indent="    ", stats=None, force_dispatch=False):
    tree, blks, st = structure_tree(blocks, entry, force_dispatch)
    out = []
    if st["uses_br"]:
        out.append("%suint %s = 0u;" % (indent, BR_VAR))
    for k in range(st["fallback_regions"]):
        out.append("%suint sc_pc%d = 0u;" % (indent, k))
    st["max_depth"] = 0
    _emit(tree, blks, guard, indent, "    ", out, 0, st)
    if stats is not None:
        stats.update(st)
    return out



def _cv(seed, bias, b, n):
    return (hash((seed, b, n)) & 0xffff) % 100 < bias


def _run_cfg(blocks, entry, seed, bias, maxv):
    seq = []
    cnt = {}
    b = entry
    while True:
        if b not in blocks:
            return seq, "end"
        if len(seq) >= maxv:
            return seq, "fuel"
        seq.append(b)
        cnt[b] = cnt.get(b, 0) + 1
        t = blocks[b].term
        if t[0] == "end":
            return seq, "end"
        if t[0] == "jump":
            b = t[1]
        else:
            b = t[2] if _cv(seed, bias, b, cnt[b]) else t[3]


class _Fuel(Exception):
    pass


def _run_tree(tree, blks, seed, bias, maxv):
    seq = []
    cnt = {}
    env = {}
    steps = [0]
    NORMAL, BRK, CNT, RET = 0, 1, 2, 3

    def ev(c):
        if isinstance(c, str):
            b = int(c[1:])
            return _cv(seed, bias, b, cnt[b])
        if c[0] == "eq":
            return env.get(c[1], 0) == c[2]
        if c[0] == "ne0":
            return env.get(c[1], 0) != 0
        return not ev(c[1])

    def ex(stmts):
        for s in stmts:
            k = s[0]
            if k == "code":
                b = blks[s[1]]
                if b.synth:
                    if b.assign:
                        env[b.assign[0]] = b.assign[1]
                else:
                    if len(seq) >= maxv:
                        raise _Fuel()
                    seq.append(s[1])
                    cnt[s[1]] = cnt.get(s[1], 0) + 1
            elif k == "if":
                r = ex(s[2] if ev(s[1]) else s[3])
                if r:
                    return r
            elif k == "loop":
                while True:
                    steps[0] += 1
                    if steps[0] > 100 * maxv + 1000:
                        raise StructureError("loop without progress")
                    r = ex(s[1])
                    if r == BRK:
                        break
                    if r == RET:
                        return RET
            elif k == "once":
                r = ex(s[1])
                if r == RET:
                    return RET
                if r == CNT:
                    raise StructureError("continue directly inside do-once")
            elif k == "set":
                env[s[1]] = s[2]
            elif k == "break":
                return BRK
            elif k == "continue":
                return CNT
            elif k == "return":
                return RET
        return NORMAL

    try:
        r = ex(tree)
        if r in (BRK, CNT):
            raise StructureError("break/continue outside a loop")
        return seq, "end"
    except _Fuel:
        return seq, "fuel"


def _check_shape(tree, inloop=False, inbrk=False):
    for s in tree:
        k = s[0]
        if k == "if":
            _check_shape(s[2], inloop, inbrk)
            _check_shape(s[3], inloop, inbrk)
        elif k == "loop":
            _check_shape(s[1], True, True)
        elif k == "once":
            _check_shape(s[1], False, True)
        elif k == "break" and not inbrk:
            raise StructureError("break outside")
        elif k == "continue" and not inloop:
            raise StructureError("continue outside loop")


def _gen_random(rng):
    n = rng.randint(1, 12)
    bl = {}
    for b in range(n):
        r = rng.random()
        tgt = lambda: rng.randint(0, n if rng.random() < 0.1 else n - 1)
        if r < 0.12:
            t = ("end",)
        elif r < 0.45:
            t = ("jump", tgt())
        else:
            t = ("cond", "c%d" % b, tgt(), tgt())
        bl[b] = Block(["B%d();" % b], t)
    return bl


def _gen_forward(rng):
    n = rng.randint(2, 16)
    bl = {}
    for b in range(n):
        def tgt():
            if rng.random() < 0.18:
                return rng.randint(0, b)
            return min(n, b + 1 + int(rng.expovariate(0.6)))
        r = rng.random()
        if r < 0.06 or b == n - 1 and r < 0.6:
            t = ("end",)
        elif r < 0.35:
            t = ("jump", tgt())
        else:
            t = ("cond", "c%d" % b, tgt(), tgt())
        bl[b] = Block(["B%d();" % b], t)
    return bl


def _gen_layout(rng):
    n = rng.randint(2, 18)
    loops = []
    for _ in range(rng.randint(0, 4)):
        a = rng.randint(0, n - 1)
        b = rng.randint(a, n - 1)
        ok = True
        for (c, d) in loops:
            if a == c or b == d or not (b < c or d < a or (c < a and b < d) or (a < c and d < b)):
                ok = False
        if ok:
            loops.append((a, b))
    bl = {}
    for b in range(n):
        enc = sorted([(c, d) for (c, d) in loops if c <= b <= d], key=lambda x: x[1] - x[0])
        latch = [(c, d) for (c, d) in enc if d == b]

        def tgt():
            r = rng.random()
            if enc and r < 0.25:
                return rng.choice(enc)[1] + 1
            if enc and r < 0.40:
                return rng.choice(enc)[0]
            if r < 0.45:
                return rng.randint(0, n)
            hi = enc[0][1] if enc else n
            return rng.randint(b + 1, max(b + 1, hi))
        r = rng.random()
        if latch:
            t = ("jump", latch[0][0]) if r < 0.4 else ("cond", "c%d" % b, latch[0][0], b + 1)
        elif r < 0.07:
            t = ("end",)
        elif r < 0.45:
            t = ("jump", b + 1 if r < 0.35 else tgt())
        else:
            t = ("cond", "c%d" % b, tgt(), b + 1)
        bl[b] = Block(["B%d();" % b], t)
    return bl


def _dump(bl):
    return "; ".join("%r: %r" % (b, bl[b].term) for b in sorted(bl))


def selftest(ncases=9000, seed=12345):
    import random
    rng = random.Random(seed)
    gens = [_gen_random, _gen_forward, _gen_layout]
    mism = 0
    runs = 0
    stat = {"reducible": 0, "with_fallback": 0, "loops": 0, "multilevel": 0, "do_once": 0, "forced": 0, "max_depth": 0}
    for case in range(ncases):
        bl = gens[case % 3](rng)
        force = case % 50 == 49
        try:
            st = {}
            lines = structure(bl, 0, stats=st, force_dispatch=force)
            tree, blks, st2 = structure_tree(bl, 0, force_dispatch=force)
            _check_shape(tree)
            text = "\n".join(lines)
            if text.count("{") != text.count("}"):
                raise StructureError("unbalanced braces")
            if re.search(r"\bpc\b|switch", text):
                raise StructureError("pc / switch in output")
            for b in blks:
                if not blks[b].synth and text.count("B%d();" % b) != 1:
                    raise StructureError("block %r emitted %d times" % (b, text.count("B%d();" % b)))
            if text.count("for (;;)") != text.count("++guard"):
                raise StructureError("loop without guard")
            if st["fallback_regions"] == 0 and "sc_pc" in text:
                raise StructureError("dispatch variable in a reducible program")
            if st["whole_program_fallback"] and not force:
                raise StructureError("whole-program fallback was needed")
        except StructureError as ex:
            mism += 1
            print("CASE %d STRUCTURE ERROR %s\n  %s" % (case, ex, _dump(bl)))
            continue
        if force:
            stat["forced"] += 1
        elif st["fallback_regions"]:
            stat["with_fallback"] += 1
        else:
            stat["reducible"] += 1
        stat["loops"] += st["loops"]
        stat["multilevel"] += st["multilevel_breaks"]
        stat["do_once"] += st["do_once_blocks"]
        stat["max_depth"] = max(stat["max_depth"], st["max_depth"])
        for trial in range(8):
            cs = rng.randint(0, 1 << 30)
            bias = rng.choice([15, 35, 50, 65, 85])
            a = _run_cfg(bl, 0, cs, bias, 300)
            try:
                b = _run_tree(tree, blks, cs, bias, 300)
            except StructureError as ex:
                b = ([], "error: %s" % ex)
            runs += 1
            if a != b:
                mism += 1
                print("CASE %d MISMATCH (cond seed %d bias %d)\n  %s\n  cfg : %r\n  tree: %r\n%s" % (case, cs, bias, _dump(bl), a, b, text))
                break
    print("selftest: %d graphs, %d executions compared, %d mismatches" % (ncases, runs, mism))
    print("  reducible (no fallback): %d   with irreducible fallback regions: %d   forced whole-program dispatch: %d" % (
        stat["reducible"], stat["with_fallback"], stat["forced"]))
    print("  loops: %d   do-once blocks: %d   multi-level breaks: %d   max nesting depth: %d" % (
        stat["loops"], stat["do_once"], stat["multilevel"], stat["max_depth"]))
    return mism == 0



HERE = os.path.dirname(os.path.abspath(__file__))
_RE_HEAD = re.compile(r"^    uint pc = 0; bool act = true; uint guard = 0;$")
_RE_GUARD = re.compile(r"^    if \(\+\+guard > (\d+)u\) return;")
_RE_CASE = re.compile(r"^    case (\d+):$")
_RE_COND = re.compile(r"^\s*pc = \((.*)\) \? (-?\d+) : (-?\d+); break;$")
_RE_JUMP = re.compile(r"^\s*pc = (-?\d+); break;$")
_RE_RET = re.compile(r"^        return;$")


def parse_switch_hlsl(text):
    lines = text.split("\n")
    h = None
    for i, ln in enumerate(lines):
        if _RE_HEAD.match(ln):
            h = i
            break
    if h is None:
        raise StructureError("not a switch-form shader (no `uint pc = 0; ... guard` line)")
    if lines[h + 1] != "    [loop] for (;;) {" or lines[h + 3] != "    switch (pc) {":
        raise StructureError("unexpected state-machine prologue")
    m = _RE_GUARD.match(lines[h + 2])
    if not m:
        raise StructureError("unexpected guard line")
    guard = int(m.group(1))
    end = len(lines)
    while end > 0 and lines[end - 1] == "":
        end -= 1
    if lines[end - 4:end] != ["    default: return;", "    }", "    }", "}"]:
        raise StructureError("unexpected state-machine epilogue")
    body = lines[h + 4:end - 4]
    order = []
    raw = {}
    cur = None
    for ln in body:
        m = _RE_CASE.match(ln)
        if m:
            cur = int(m.group(1))
            if cur in raw:
                raise StructureError("duplicate case %d" % cur)
            raw[cur] = []
            order.append(cur)
        else:
            if cur is None:
                raise StructureError("statement before the first case")
            raw[cur].append(ln)
    blocks = {}
    for n, k in enumerate(order):
        ls = raw[k]
        term = None
        cut = len(ls)
        for i, ln in enumerate(ls):
            m = _RE_COND.match(ln)
            if m:
                c = m.group(1)
                term = ("jump", int(m.group(2))) if c == "true" else ("cond", c, int(m.group(2)), int(m.group(3)))
            elif _RE_JUMP.match(ln):
                term = ("jump", int(_RE_JUMP.match(ln).group(1)))
            elif _RE_RET.match(ln):
                term = ("end",)
            if term:
                cut = i
                break
        if term is None:
            term = ("jump", order[n + 1]) if n + 1 < len(order) else ("end",)
        for ln in ls[cut + 1:]:
            if not _RE_JUMP.match(ln):
                raise StructureError("case %d: statement after the block terminator: %s" % (k, ln.strip()))
        code = ls[:cut]
        for ln in code:
            if re.search(r"\bpc\b", ln):
                raise StructureError("case %d: `pc` used inside a block: %s" % (k, ln.strip()))
            if re.match(r"^ {0,8}(break|continue);", ln):
                raise StructureError("case %d: top-level break/continue inside a block" % k)
        blocks[k] = Block([ln[8:] if ln.startswith("        ") else ln.lstrip() for ln in code], term)
    if not order or order[0] != 0:
        raise StructureError("no case 0")
    return lines[:h], blocks, 0, guard


def verify_paths(blocks, entry, trials=300, maxv=3000, seed=1):
    import random
    rng = random.Random(seed)
    num = dict((b, i) for i, b in enumerate(sorted(blocks)))
    bl = {}
    for b, blk in blocks.items():
        t = blk.term
        fix = lambda x: num.get(x, -1)
        if t[0] == "jump":
            t = ("jump", fix(t[1]))
        elif t[0] == "cond":
            t = ("cond", "c%d" % num[b], fix(t[2]), fix(t[3]))
        bl[num[b]] = Block(blk.lines, t)
    tree, blks, _ = structure_tree(bl, num[entry])
    _check_shape(tree)
    for _ in range(trials):
        cs = rng.randint(0, 1 << 30)
        bias = rng.choice([5, 15, 35, 50, 65, 85, 95])
        a = _run_cfg(bl, num[entry], cs, bias, maxv)
        b = _run_tree(tree, blks, cs, bias, maxv)
        if a != b:
            raise StructureError("path check failed (cond seed %d, bias %d)" % (cs, bias))
    return trials


def restructure_hlsl(text, stats=None):
    head, blocks, entry, guard = parse_switch_hlsl(text)
    st = {}
    body = structure(blocks, entry, guard=guard, indent="    ", stats=st)
    for ln in body:
        if re.search(r"\bpc\b|\bswitch\b", ln):
            raise StructureError("pc / switch survived: %s" % ln.strip())
    st["cases"] = len(blocks)
    st["path_checks"] = verify_paths(blocks, entry)
    st["full64"] = "#define FULL64 1" in head
    if stats is not None:
        stats.update(st)
    return "\n".join(head + ["    bool act = true; uint guard = 0;"] + body + ["}", ""])


def run_shader(h, compile_it=True):
    import subprocess
    sys.path.append(HERE)
    import shaderconv
    src = os.path.join(shaderconv.OUT, "hlsl", h + ".hlsl")
    outdir = os.path.join(shaderconv.OUT, "hlsl_exp")
    if not os.path.isdir(outdir):
        os.makedirs(outdir)
    st = {}
    text = restructure_hlsl(open(src).read(), st)
    hp = os.path.join(outdir, h + ".hlsl")
    open(hp, "w").write(text)
    old = os.path.join(shaderconv.OUT, "hlsl", h + ".dxil")
    st["dxil_before"] = os.path.getsize(old) if os.path.exists(old) else -1
    st["dxil_after"] = -1
    st["dxc_s"] = 0.0
    st["ok"] = True
    if compile_it:
        t0 = time.time()
        ok, err = shaderconv.compile_hlsl(hp, "cs")
        st["dxc_s"] = time.time() - t0
        st["ok"] = ok
        if ok:
            st["dxil_after"] = os.path.getsize(hp[:-5] + ".dxil")
        else:
            print("%s: DXC FAILED\n%s" % (h, err[:4000]))
    print("%s blocks=%d (cases=%d, unreachable=%d) loops=%d depth=%d fallback=%d do_once=%d multilevel=%d full64=%d dxc=%.1fs dxil %d -> %d" % (
        h, st["blocks"], st["cases"], st["unreachable"], st["loops"], st["max_depth"], st["fallback_regions"],
        st["do_once_blocks"], st["multilevel_breaks"], 1 if st["full64"] else 0, st["dxc_s"], st["dxil_before"], st["dxil_after"]))
    print("    path check: %d random branch-outcome runs, block order identical to the state machine" % st["path_checks"])
    if st["fallback_regions"]:
        print("    fallback region entries: %r" % (st["fallback_entries"],))
    return st["ok"]


def main():
    a = sys.argv[1:]
    if a and a[0] == "--selftest":
        ok = selftest(int(a[1])) if len(a) > 1 else selftest()
        sys.exit(0 if ok else 1)
    if a and a[0] == "--shader":
        comp = "--no-compile" not in a
        ok = True
        for h in a[1:]:
            if h.startswith("--"):
                continue
            try:
                ok = run_shader(h, comp) and ok
            except StructureError as ex:
                print("%s: %s" % (h, ex))
                ok = False
        sys.exit(0 if ok else 1)
    print('')


if __name__ == "__main__":
    main()
