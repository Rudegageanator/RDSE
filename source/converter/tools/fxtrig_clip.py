import sys, os, re, json, glob, collections
B = 'E:/DemonsSouls/source/nexus_ue/'; O = B + 'out/'; H = O + 'fxwire/'; DD = B + 'NexusUE/Content/Ds/Data/'; D_ = B + 'NexusUE/Content/Ds/'
sys.path[:0] = [O, B + 'tools']; os.chdir(O)
import fx2_anim as AN, fx2_eff as EF, flver_dmy
OT = 'E:/DemonsSouls/data/other/'
W = json.load(open(DD + 'fxwire.json', encoding='utf8'))['effects']; T = json.load(open(H + 'trig.json', encoding='utf8'))
WANT = {k for k, v in W.items() if 'clip line' in v['status'] or ('trigger path owned' in v['status'] and v['kind'] == 'clip')}
CHDIR = {os.path.basename(p)[:5]: os.path.basename(p) for p in glob.glob(OT + 'characters/c*')}
WHO = lambda c: 'knight' if c == 'c0000' else c
IDX = collections.defaultdict(list)
for root in (OT, 'E:/DemonsSouls/data/effects/'):
    for p in glob.glob(root + '**/*.*', recursive=True):
        x = p.replace('\\', '/')
        if x.endswith(('.cprt', '.cgpr', '.cesm')): IDX[os.path.basename(x).lower()].append(x)
REF = re.compile(rb'\$/[\w/*\$.\- ]+?\.(?:cprt|cgpr|cesm|particle)'); _mem = {}
def resolve(ref, depth=0, seen=None):
    seen = seen if seen is not None else set(); b = ref.split('/')[-1].lower()
    if b.endswith('.cprt'): return {b[:-5]}
    if b in seen or depth > 4 or b in ('cp11global.cgpr', 'cp11main.cgpr'): return set()
    seen.add(b)
    if b in _mem: return _mem[b]
    r = set()
    for p in IDX.get(b, [])[:1]:
        try: d = open(p, 'rb').read()
        except Exception: continue
        for m in REF.finditer(d): r |= resolve(m[0].decode('latin1'), depth + 1, seen)
    _mem[b] = r; return r
def folder(e): return (T.get(e) or {}).get('group', '')
def nr_in(name):
    for p in reversed(name.split('_')):
        p = p[1:] if p.startswith('f') else p
        if len(p) >= 5 and p.isdigit(): return int(p)
    return None
def belongs(e, c):
    g = folder(e); nm = (CHDIR.get(c) or c)[6:].lower().replace('giant', '')
    if g.split('/')[-1][:5] == c or g.startswith('character/' + c): return 'folder'
    if len(nm) >= 5 and (nm in g.lower() or nm in e.lower()): return 'name'
    n = nr_in(e)
    if n is not None and str(n).startswith('1' + c[1:4]): return 'number'
    return None
DMY = {}
def dummy(c, b):
    m = re.match(r'dummy (\d+)', b or '')
    if not m: return None
    if c not in DMY:
        try: DMY[c] = {r: o for r, _, o, _ in flver_dmy.load(c)[0]}
        except Exception: DMY[c] = {}
    return flver_dmy.bone_name(DMY[c].get(int(m[1])), c) or None
def vf(b): return b if b and b not in ('(bone)', 'None') and ' ' not in b else None
def have_clips(c):
    d = D_ + ('knight' if c == 'c0000' else c)
    return {int(m[1]) * 10000 + int(m[2]) for p in glob.glob(d + '/**/*.uasset', recursive=True) for m in [re.search(r'a(\d\d)_(\d{4})\.uasset$', p)] if m}
crs = sorted({t[1] for e in WANT for t in T[e]['triggers'] if t[0] == 'clip'})
out = ['# clip events of the original for effects the port had no trigger for (tools/fxtrig_clip.py; READ: the creature\'s own clip events, tools/caws_events.py)']
done = collections.defaultdict(list); left = collections.defaultdict(set); seen = set()
for c in crs:
    ch = CHDIR.get(c)
    if not ch: [left[e].add('no character folder ' + c) for e in WANT]; continue
    try: M = AN.events(ch)[2]
    except Exception as x: print('no events', c, repr(x)[:80]); continue
    have = have_clips(c)
    for (cf, stt), evs in M.items():
        ma = re.match(r'a(\d\d)_(\d{4})$', cf); mb = re.match(r'bp(\d\d)_(\d{4})_', cf)
        for t, en, a, x in evs:
            if str(x.get('track')).startswith('CP11Stay'): continue
            ln = x.get('2d49c7d4') or 0; src = x.get('src') or ''
            for q, b in a:
                f = q.split('/')[-1]; names = set()
                if f.startswith('id:'):
                    r = EF.E.get(int(f[3:]))
                    if r and '/' in r and '|' not in r: names = resolve(r)
                elif f.endswith(('.cprt', '.cgpr', '.cesm')): names = resolve(q)
                for e in sorted(names & WANT):
                    why = 'own event' if src == 'own' else belongs(e, c); own = bool(why)
                    if c == 'c0000' and e.startswith('storm_ruler'): own = True
                    if not own: left[e].add('%s %s: event of a shared clip, effect not in the creature\'s folder' % (c, cf)); continue
                    bone = vf(b) or dummy(c, b) or '-'
                    if ma:
                        key = int(ma[1]) * 10000 + int(ma[2])
                        if key not in have: left[e].add('%s %s: clip not in the port' % (c, cf)); continue
                        s = 'clip %s %d %g %s %s %g' % (WHO(c), key, round(t, 4), e, bone, round(ln, 4) if ln >= .1 else 0)
                    elif mb and mb[1] != '00':
                        s = 'V %s %d %g %s %s' % (c, int(mb[1]) * 10000 + int(mb[2]), round(t, 4), e, bone)
                    else: left[e].add('%s %s: alternative clip (bp00_*), not in the port' % (c, cf)); continue
                    if s in seen: continue
                    seen.add(s); out.append(s); done[e].append(s + '   (' + (why or 'player weapon') + ')')
old = set()
for f in glob.glob(DD + 'fx*.txt'):
    if os.path.getsize(f) > 100e6: continue
    for l in open(f, encoding='utf8', errors='replace'):
        if l.startswith(('clip ', 'V ')): old.add(' '.join(l.split()[:5]))
out = [out[0]] + [l for l in out[1:] if ' '.join(l.split()[:5]) not in old]
open(H + 'trig_clip.txt', 'w', newline='\n').write('\n'.join(out) + '\n')
rep = dict(wired={e: v for e, v in done.items()}, left={e: sorted(left[e]) for e in sorted(WANT - set(done))})
json.dump(rep, open(H + 'trig_clip.json', 'w'), indent=1)
print('effects', len(WANT), 'wired', len(done), 'lines', len(out) - 1, collections.Counter(l.split()[0] for l in out[1:]))
for e in sorted(WANT - set(done)): print('  left', e, sorted(left[e])[:2])
