import json, re, os, sys
R = 'E:/DemonsSouls/source/nexus_ue/'; D = R + 'export_bol/data/'; TX = 'E:/DemonsSouls/data/text/text/'
P = sys.argv[1] if len(sys.argv) > 1 else R + 'NexusUE/Content/Ds/Data/pages.json'
J = lambda n: json.load(open(D + n + '.json', encoding='utf8'))


def words(path):
    O = {}
    for l in open(TX + path, encoding='utf-8-sig').read().split('\n'):
        m = re.match(r'([^:]+):[0-9A-F]+=(.*?)\r?$', l)
        if m: O[m[1]] = m[2].replace('\\n', '\n').strip()
    return O


UI, INFO = words('common/_cmn/ui.en-gb.ctxt'), words('ds/_cmn/weapon_info.en-gb.ctxt'); FILM = 'archstonetravel/1080_gui/nexus_1080'
assert os.path.exists('E:/DemonsSouls/data/videos/movies/' + FILM + '.bk2'), 'the film of the Nexus is missing'
O = json.load(open(P, encoding='utf8')); before = {k: json.dumps(v, ensure_ascii=False) for k, v in O.items()}
O['n'] = [words('ds/_cmn/text_tag.en-gb.ctxt')['TEXT_TAG_200101'], UI['ARCHSTONE_DESCRIPTION_NEXUS'], FILM]
E = {r['id']: r for r in J('SpEffectParam')}; K = []; I = {}; none = []
for r in J('EquipParamWeapon'):
    add = [0.0, 0.0, 0.0]
    for n in (0, 1, 2):
        e = E.get(r['spEffectBehaviorId%d' % n]) if r['spEffectBehaviorId%d' % n] >= 0 else None
        if not e: continue
        v = 60 / e['motionInterval'] * e['changeHpPoint'] if e['motionInterval'] > 0 else 0
        if e['poizonAttackPower'] > 0: add[0] += v
        elif e['registIllness'] > 0: add[1] += v
        elif e['registBlood'] > 0: add[2] += v
    w = INFO.get('WEAPON_INFO_%d' % r['id'], '')
    if not w: none.append(r['id'])
    if w not in K: K.append(w)
    I[r['id']] = [sum(b for b, f in ((1, 'isNormalAttackType'), (2, 'isBlowAttackType'), (4, 'isSlashAttackType'), (8, 'isThrustAttackType')) if r[f] == 1), int(r['throwAtkRate'])] + [int(x + .5) for x in add] + [int(r['bowDistRate']), int(r['correctType']), K.index(w)]
O['k'] = K; O['i'] = I
for k, v in before.items(): assert k in 'nki' or json.dumps(O[k], ensure_ascii=False) == v
json.dump(O, open(P, 'w', encoding='utf8', newline=''), ensure_ascii=False, separators=(',', ':'))
print(P, os.path.getsize(P) >> 10, 'KB;', len(I), 'weapons,', len(K), 'kinds; without a word:', none); print(O['n']); print(K)
for i in (10000, 20000, 60000, 90000, 110000, 120000): print(i, I.get(i))
