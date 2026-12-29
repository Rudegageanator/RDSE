import sys, os, re, json, glob, collections
sys.stdout.reconfigure(encoding='utf-8')
R = 'E:/DemonsSouls/source/nexus_ue/'; TX = 'E:/DemonsSouls/data/text/text/'; PAR = R + 'export_bol/data/'


def opt(n, d=None): return sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d
LANG = opt('--lang', 'en-gb'); OTHER = {'en-gb': 'en', 'en': 'en-gb'}[LANG]; DATA = opt('--data', R + 'NexusUE/Content/Ds/Data').rstrip('/\\') + '/'; OUT = opt('--write'); CUT = 100000 if '--full' in sys.argv else 110


def words(lang):
    O = {}
    for p in glob.glob(TX + 'ds/_cmn/*.%s.ctxt' % lang) + [TX + 'common/_cmn/ui.%s.ctxt' % lang]:
        for l in open(p, encoding='utf-8-sig').read().split('\n'):
            m = re.match(r'([^:]+):[0-9A-F]+=(.*?)\r?$', l)
            if m: O[m[1]] = m[2]
    return O
NEW = words(LANG); ALT = words(OTHER)
PS3 = json.load(open(PAR + 'text.json', encoding='utf8'))
OLD = {'GOODS_NAME': 'アイテム名', 'GOODS_INFO': 'アイテム説明', 'GOODS_CAPTION': 'アイテムうんちく', 'WEAPON_NAME': '武器名', 'PROTECTOR_NAME': '防具名', 'ACCESSORY_NAME': 'アクセサリ名', 'ACCESSORY_CAPTION': 'アクセサリうんちく', 'ACCESSORY_INFO': 'アクセサリ説明',
       'MAGIC_NAME': '魔法名', 'MAGIC_INFO': '魔法説明', 'MAGIC_CAPTION': '魔法うんちく', 'NPC_NAME': 'NPC名', 'TALK_MSG': '会話', 'ACTION_EVENT_INFO': 'イベントテキスト', 'LINE_HELP': '一行ヘルプ', 'DIALOG': 'ダイアログ', 'MENU_COMMON': 'メニュー共通テキスト'}


def row(key): return NEW[key] if key in NEW else ALT.get(key)
def lines(s): return s.replace('\\n', '\n')
def whole(s): return lines(s).strip()
def plain(s): return re.sub(r'\s{2,}', ' ', re.sub(r'#x[0-9a-f]+:[^#]*##e\d+#', '[button]', s)).strip()
def flat(s): return re.sub(r'\s+', ' ', s.replace('\\n', ' ').replace('|', ' ')).strip()
def junk(s): return not re.search(r'[A-Za-z0-9]', s)
def dress(s): return whole(s).replace('<?categoryChangeL?>', '{mouse_r}')
def ps3(key):
    t, i = key.rsplit('_', 1); return PS3[OLD[t]].get(i) if t in OLD else None



def game(J):
    C = dict(zip(range(1000, 1010), 'SOLDIER KNIGHT HUNTER PRIEST MAGICIAN WANDERER BARBARIAN THIEF TEMPLEKNIGHT ROYALTY'.split()))
    for i, c in enumerate(J['classes']): yield 'class', ('classes', i, 'name'), 'PLAYER_STAT_CLASS_' + C[c['id']], whole
    P = {str(r['id']): r['nameId'] for r in json.load(open(PAR + 'NpcParam.json', encoding='utf8'))}
    for i in J['npc']: yield 'name of a person', ('npc', i, 'nm'), 'NPC_NAME_%s' % P.get(i, '?'), whole
    for k, t, F in (('wep', 'WEAPON', 'n'), ('arm', 'PROTECTOR', 'n'), ('ring', 'ACCESSORY', 'nic'), ('goods', 'GOODS', 'nic'), ('magic', 'MAGIC', 'nc')):
        for i in J[k]:
            for f, a, b in (('n', 'name', 'NAME'), ('i', 'info', 'INFO'), ('c', 'desc', 'CAPTION')):
                if f in F: yield k + ' ' + a, (k, i, a), '%s_%s_%s' % (t, b, i), whole


def people(J):
    P = {r['id']: r['nameId'] for r in json.load(open(PAR + 'NpcParam.json', encoding='utf8'))}; T = PS3[OLD['NPC_NAME']]
    for i, p in J['people'].items():
        have = lambda n: p['nm'] in (T.get(str(n)), row('NPC_NAME_%s' % n), ALT.get('NPC_NAME_%s' % n)); n = P.get(p['npc'], -1)
        if not have(n): n = next((x for x in T if have(x)), 'none')
        yield 'name in the log', ('people', i, 'nm'), 'NPC_NAME_%s' % n, whole


def talk(J):
    P = {str(r['id']): r['msgId'] for r in json.load(open(PAR + 'TalkParamNA.json', encoding='utf8'))}
    for i in J['lines']: yield 'spoken line', ('lines', i, 't'), 'TALK_MSG_%s' % P.get(i, '?'), lines
    for i in J['ui']: yield 'choice', ('ui', i), next((k for k in (t + '_' + i for t in ('ACTION_EVENT_INFO', 'LINE_HELP', 'DIALOG', 'MENU_COMMON')) if row(k) is not None), 'ACTION_EVENT_INFO_' + i), lines


def events(J):
    for i in J['text']: yield 'event text', ('text', i), 'ACTION_EVENT_INFO_' + i, lines


def pages(J):
    for i in J['s']:
        yield 'spell, short line', ('s', i, 0), 'MAGIC_INFO_' + i, whole; yield 'spell, page', ('s', i, 1), 'MAGIC_CAPTION_' + i, whole
    n = collections.Counter()
    for i, t in enumerate(J['t']):
        n[t[0]] += 1; w = {0: 2, 1: 6, 2: 4, 3: 3, 4: 5}[t[0]]; yield 'place', ('t', i, 1), 'TEXT_TAG_200%d%02d' % (w, n[t[0]]), whole; yield 'about a place', ('t', i, 2), 'ACTION_EVENT_INFO_400%d%02d00' % (w, n[t[0]]), whole


def helps(J):
    yield 'help page', ('menu_title',), 'SETTINGS_TOOLTIP_ACCESSIBILITY_HELP_MENU', str; yield 'help page', ('loading_text',), 'UI_LOADING', str
    for a, s in enumerate(J['sections']):
        yield 'help page', ('sections', a, 'title'), s['key'], str
        for b, e in enumerate(s['entries']):
            for f, k, h in (('label', 'label_key', str), ('heading', 'heading_key', str), ('raw', 'desc_key', str), ('text', 'desc_key', plain)): yield 'help page', ('sections', a, 'entries', b, f), e[k], h


def spells(J):
    for i in J['spell']: yield 'spell', ('spell', i, 'n'), 'MAGIC_NAME_' + i, whole
FILES = {'game.json': game, 'ppl.json': people, 'talk.json': talk, 'ev.json': events, 'pages.json': pages, 'help.json': helps, 'spells.json': spells}



TOK = re.compile(r'"(?:[^"\\]|\\.)*"|[{}\[\],:]|[^\s{}\[\],:"]+')
def walk(s):
    O = {}; st = []; key = None
    for m in TOK.finditer(s):
        c = m[0]; top = st[-1] if st else None
        if c in '{[':
            if top is not None and c: O[tuple(x[1] for x in st)] = (m.start(), m.start())
            st.append([c, None if c == '{' else 0]); key = None
        elif c in '}]': st.pop()
        elif c == ',':
            if top[0] == '[': top[1] += 1
            else: top[1] = None
        elif c == ':': pass
        elif top[0] == '{' and top[1] is None: top[1] = json.loads(c)
        else: O[tuple(x[1] for x in st)] = (m.start(), m.end())
    return O
def at(J, p):
    for x in p[:-1]: J = J[x]
    return J.get(p[-1]) if isinstance(J, dict) else J[p[-1]]


seen = collections.OrderedDict(); LOST = []; ODD = []; UNUSED = []; WRITE = {}
def note(f, kind, where, key, a, b):
    c = seen.setdefault((f, kind), [0, []]); c[0] += 1
    if a != b: c[1].append((where, key, a, b))


def json_file(f):
    s = open(DATA + f, encoding='utf8', newline='').read(); J = json.loads(s); W = walk(s); asc = s.isascii(); E = []; hit = set()
    for kind, p, key, how in FILES[f](J):
        a = at(J, p); r = row(key); b = how(r) if r is not None else ''; where = '/'.join(str(x) for x in p); lost = not b and bool(a) and (a == '—' or not junk(a))
        if lost: b = a; LOST.append((f, where, key, a))
        if a is None and not b: continue
        note(f, kind, where, key, a, b)
        if r == 'UNUSED DATA': UNUSED.append((f, where, a))
        if a and a != b and flat(a) not in {flat(y) for x in (ps3(key), ALT.get(key)) if x is not None for y in (x, how(x))}: ODD.append((f, where, key, a, b))
        if a == b: continue
        t = json.dumps(b, ensure_ascii=asc); hit.add(p)
        if a is None: q = W[p[:-1] + ('name',)][1]; E.append((q, q, ', "%s": %s' % (p[-1], t) if '": ' in s[:400] else ',"%s":%s' % (p[-1], t)))
        else: E.append((*W[p], t))
    if not E: return
    n = s
    for x, y, t in sorted(E, reverse=True): n = n[:x] + t + n[y:]
    K = json.loads(n); A, B = dict(leaves(J)), dict(leaves(K))
    bad = [p for p in set(A) | set(B) if repr(A.get(p)) != repr(B.get(p)) and p not in hit]; assert not bad, (f, bad[:5])
    WRITE[f] = n
def leaves(J, p=()):
    if isinstance(J, dict):
        for k, v in J.items(): yield from leaves(v, p + (k,))
    elif isinstance(J, list):
        for k, v in enumerate(J): yield from leaves(v, p + (k,))
    else: yield p, J


def line_files():
    s = open(DATA + 'bossnames.txt', encoding='utf8', newline='').read(); O = []
    for l in s.split('\n'):
        if '\t' in l:
            i, a = l.split('\t', 1); b = whole(row('NPC_NAME_' + i) or a); note('bossnames.txt', 'name on the bar', i, 'NPC_NAME_' + i, a, b); l = i + '\t' + b
        O.append(l)
    if '\n'.join(O) != s: WRITE['bossnames.txt'] = '\n'.join(O)
    def by_words(f, t, pick, sep):
        inv = collections.defaultdict(set)
        for D in (NEW, ALT):
            for k, v in D.items():
                if k.startswith(t): inv[flat(v)].add(k)
        s = open(DATA + f, encoding='utf8', newline='').read(); L = s.split('\n')
        for n, l in enumerate(L):
            a = pick(l)
            if not a: continue
            K = inv.get(flat(a), ()); B = {row(k).replace('\\n', sep) for k in K}; b = B.pop() if len(B) == 1 else a
            if not K: LOST.append((f, str(n + 1), t + '?', a))
            if flat(a) == flat(b): b = a
            note(f, 'words of a film', str(n + 1), min(K, default=t + '?'), a, b); L[n] = l.replace(a, b)
        if '\n'.join(L) != s: WRITE[f] = '\n'.join(L)
    by_words('subtitles.txt', 'MOVIE_SUBTITLE_', lambda l: l.rstrip('\r').split('\t')[3] if l.count('\t') > 2 else '', '|')
    F = json.load(open(DATA + 'film.json', encoding='utf8')); inv = {flat(v) for k, v in NEW.items() if k.startswith('TALK_MSG_')}
    for k, v in F.items():
        for x in v.get('sub', ()):
            note('film.json', 'words of a scene', k, 'TALK_MSG_?', x[2], x[2])
            if flat(x[2]) not in inv: LOST.append(('film.json', k, 'TALK_MSG_? (by its words)', x[2]))
    bare = lambda x: re.sub(r'[\s+]+', ' ', re.sub(r'#x[^#]*#|#e\d+#|<\?\w+\?>|\{\w+\}|\\n', ' ', x)).strip()
    for l in open(DATA + 'messages.txt', encoding='utf8').read().split('\n'):
        if '=' in l:
            i, a = l.split('=', 1); same = bare(a) == bare(row('BLOOD_MSG_' + i) or ''); note('messages.txt', 'message', i, 'BLOOD_MSG_' + i, a, a)
            if not same: LOST.append(('messages.txt', i, 'BLOOD_MSG_%s says %s' % (i, row('BLOOD_MSG_' + i)), a))


def captions():
    J = json.load(open(DATA + 'game.json', encoding='utf8')); O = {}
    for k, t in (('wep', 'WEAPON'), ('arm', 'PROTECTOR')):
        G = collections.OrderedDict()
        for i in J[k]:
            c = dress(row('%s_CAPTION_%s' % (t, i)) or '')
            if c: G.setdefault(c, []).append(int(i))
        O[k] = [[c] + ids for c, ids in G.items()]
    n = json.dumps(O, ensure_ascii=False, separators=(',', ':')); was = open(DATA + 'captions.json', encoding='utf8').read() if os.path.exists(DATA + 'captions.json') else ''
    left = set(re.findall(r'<\?\w+\?>', n)); assert not left, left
    print('captions.json: %d texts for %d weapons, %d texts for %d pieces of armour, %s' % (len(O['wep']), sum(len(x) - 1 for x in O['wep']), len(O['arm']), sum(len(x) - 1 for x in O['arm']), 'as it is' if n == was else 'changed' if was else 'new'))
    if n != was: WRITE['captions.json'] = n


def code():
    norm = lambda s: re.sub(r'\s+', ' ', re.sub(r'#x[^#]*##(?:\[[^\]]*\]|[^#]*#) ?', '', s).replace('\\n', ' ')).strip()
    A, B = {norm(v) for v in NEW.values()}, {norm(v) for v in ALT.values()}
    for p in sorted(glob.glob(R + 'NexusUE/Source/NexusUE/Ds*.cpp') + glob.glob(R + 'NexusUE/Source/NexusUE/Ds*.h')):
        for n, l in enumerate(open(p, encoding='utf8').read().split('\n'), 1):
            if 'UE_LOG' in l or 'TOURSAY' in l: continue
            for w in re.findall(r'TEXT\("((?:[^"\\]|\\.)*)"\)', l):
                if not re.search(r'[A-Za-z]{2}', w) or re.fullmatch(r'[\w/.:=+?&|%*<>()\[\]\\-]+', w) and not re.fullmatch(r'[A-Z][a-z]+|[A-Z]{3,}\.?', w): continue
                x = norm(w.replace('\\"', '"'))
                if x not in A: print('%s:%d  %s  "%s"' % (os.path.basename(p), n, 'other English only' if x in B else 'not in the remake', w))


if __name__ == '__main__':
    if '--code' in sys.argv: code(); sys.exit()
    for f in FILES: json_file(f)
    line_files(); captions(); z = lambda s: 'nothing' if s is None else repr(s if len(s) <= CUT else s[:CUT] + '..')
    print('\n%-14s %-20s %7s %8s' % ('file', 'field', 'texts', 'changed'))
    for (f, kind), (n, C) in seen.items(): print('%-14s %-20s %7d %8d' % (f, kind, n, len(C)))
    print('all: %d texts, %d changed\n' % (sum(n for n, _ in seen.values()), sum(len(C) for _, C in seen.values())))
    for (f, kind), (n, C) in seen.items():
        for where, key, a, b in C: print('%s %s  %s\n    %s\n    %s' % (f, where, key, z(a), z(b)))
    print('\nNO ROW OF THIS ID IN THE REMAKE, the text stays (%d)' % len(LOST)); [print('  %s %s  %s  %s' % (f, w, k, z(a))) for f, w, k, a in LOST]
    print('\nTHE REMAKE CALLS IT "UNUSED DATA" (%d)' % len(UNUSED)); [print('  %s %s  was %s' % (f, w, z(a))) for f, w, a in UNUSED]
    print('\nTHE OLD TEXT WAS NEITHER THE PS3 ROW NOR THE OTHER ENGLISH OF THIS ID, look at it (%d)' % len(ODD)); [print('  %s %s  %s\n    %s\n    %s' % (f, w, k, z(a), z(b))) for f, w, k, a, b in ODD]
    if OUT:
        os.makedirs(OUT, exist_ok=True)
        for f, t in WRITE.items(): open(os.path.join(OUT, f), 'w', encoding='utf8', newline='').write(t)
        print('\nwritten to %s: %s' % (OUT, ', '.join(WRITE) or 'nothing'))
