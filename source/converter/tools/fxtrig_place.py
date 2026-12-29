import sys, os, re, json, glob, math, shutil, hashlib, collections, time
B = 'E:/DemonsSouls/source/nexus_ue/'; O = B + 'out/'; H = O + 'fxtrig/'; DD = B + 'NexusUE/Content/Ds/Data/'; X2 = B + 'export_fx2/'
sys.path[:0] = [O, B + 'tools']; os.chdir(O); os.makedirs(H, exist_ok=True)
NM = json.load(open(B + 'tools/lv_names.json'))
WORLD = lambda un: un.rstrip('0123456789')
PART = 'E:/DemonsSouls/data/effects/particles/'
OUTJ = H + 'place_lv.json'
MARK_B = '# 1-3 / 1-4 (m02_02, m02_03): from here written by tools/fxtrig_place.py'
ST = O + 'fxtrig_stage/NexusUE/Content/Ds/Data/'
LJ = lambda p: json.load(open(p, encoding='utf8')) if os.path.exists(p) else {}

def rel_paths():
    R = {}
    for p in glob.glob(PART + '**/*.cprt', recursive=True):
        p = p.replace('\\', '/'); R.setdefault(os.path.basename(p)[:-5], p[len(PART):-5])
    return R

def todo():
    X = []
    for lv, un in sorted(NM.items()):
        for x in LJ(X2 + 'placements_lv_%s.json' % lv).get('placements', []):
            sc = [abs(round(q, 2)) or .01 for q in (x['s'] or [1, 1, 1])]; v = x['values'] or {}
            key = hashlib.md5(json.dumps([x['fx'], sc, v], sort_keys=True).encode()).hexdigest()[:8]
            X.append(dict(lv=lv, map=un, world=WORLD(un), fx=x['fx'], room=x['room'], n=x['n'], fl=x.get('fl', 0), t=x['t'], s=sc, values=v, config=key))
    return X

def old_sets():
    C = {}; E = {}
    for f in ('placements.json', 'placements_m01.json', 'placements_m08_02.json', 'placements_m02_01.json'):
        J = LJ(X2 + f); C.update(J.get('configs', {})); E.update(J.get('effects', {}))
    return C, E

def do_sim():
    import multiprocessing as M
    import fx2_map as MP
    RP = rel_paths(); X = todo()
    for f in {x['fx'] for x in X}:
        if f in RP and RP[f] not in MP.F: MP.F.append(RP[f])
    import numpy, inspect, fx2_place
    src = open(O + 'fxaudit/sim_all.py', encoding='utf8').read(); k = src.index('def copy_programs'); e = src.index('import fx2_game as GM')
    g = {'os': os, 're': re, 'json': json, 'shutil': shutil, 'sys': sys, 'P': PART, 'PATH': RP, 'HERE': H}; exec(src[k:e], g)
    g['copy_programs'](sorted({x['fx'] for x in X if x['fx'] in RP}))
    while 'E:/DemonsSouls/source/tools' in sys.path: sys.path.remove('E:/DemonsSouls/source/tools')
    from fx2_place import sim, emitters, static, table, r, VIEWBOX
    J = LJ(OUTJ) or dict(_notes='tools/fxtrig_place.py sim: configs of export_fx2/placements_lv_*.json measured by out/fx2_place.py sim()', configs={}, effects={}, errors={})
    OLD, OLDE = old_sets(); jobs = []; t0 = time.time()
    for f in sorted({x['fx'] for x in X}):
        if f in J['effects'] or f not in RP: continue
        if f in OLDE: J['effects'][f] = OLDE[f]; continue
        try: E = emitters(f)
        except Exception as x: J['errors'][f] = 'emitters: ' + repr(x)[:120]; continue
        J['effects'][f] = dict(file=RP[f], parameters={k: (v[2] if len(v[2]) > 1 else r(v[2][0], 6)) for k, v in table(E[0]).items()} if E else {}, emitters={})
        for e in E: jobs.append((('D', f, e['name']), (f, e['i'], (50., 50., 50.) if f in VIEWBOX else (1., 1., 1.), {}, 24)))
    for x in X:
        k = x['config']
        if (k in J['configs'] and (J['configs'][k]['emitters'] or k in OLD)) or x['fx'] not in RP: continue
        if k in OLD: J['configs'][k] = OLD[k]; continue
        J['configs'][k] = dict(fx=x['fx'], box_scale=x['s'], values=x['values'], emitters={})
        try: E = emitters(x['fx'])
        except Exception: continue
        for e in E: jobs.append((('C', k, e['name']), (x['fx'], e['i'], tuple(x['s']), x['values'], 14)))
    jobs = [j for j in jobs if not (j[0][0] == 'C' and j[0][2] in J['configs'][j[0][1]]['emitters'] or j[0][0] == 'D' and j[0][2] in J['effects'][j[0][1]]['emitters'])]
    print('placements', len(X), 'configs', len({x['config'] for x in X}), 'jobs', len(jobs), flush=True)
    if 'dry' in sys.argv: return
    def save(): json.dump(J, open(OUTJ + '.tmp', 'w'), separators=(',', ':')); os.replace(OUTJ + '.tmp', OUTJ)
    with M.Pool(int(os.environ.get('PROCS', '10')), maxtasksperchild=20) as p:
        for n, ((w, k, en), o) in enumerate(zip([j[0] for j in jobs], p.imap(safe_sim, [j[1] for j in jobs], 1))):
            if o is None: J['errors']['%s %s %s' % (w, k, en)] = 'sim failed'; continue
            if 'sim_error' in o: J['errors']['%s %s %s' % (w, k, en)] = o['sim_error']; continue
            if w == 'C': J['configs'][k]['emitters'][en] = {a: b for a, b in o.items() if b is not None}
            else: J['effects'][k]['emitters'][en] = {**static(next(q for q in emitters(k) if q['name'] == en)), **o}
            if n % 50 == 0: save(); print(n, round(time.time() - t0), 's', flush=True)
    save(); print('done', round(time.time() - t0), 's errors', len(J['errors']))

def safe_sim(a):
    import fx2_map as MP
    RP = getattr(safe_sim, 'RP', None)
    if RP is None: RP = safe_sim.RP = rel_paths()
    if RP.get(a[0]) and RP[a[0]] not in MP.F: MP.F.append(RP[a[0]])
    from fx2_place import sim
    try: return sim(a)
    except Exception as x: return dict(sim_error=repr(x)[:150])

def do_write():
    import numpy as np, cmsh
    J = LJ(OUTJ); OLD, OLDE = old_sets(); X = todo(); log = collections.Counter(); assumed = collections.Counter()
    EF = {}
    for f in (O + 'fxwire/fx_new.json', O + 'fxaudit/all_fx.json'):
        for k, v in LJ(f).items():
            if isinstance(v, dict) and v.get('emitters'): EF.setdefault(k, v)
    for k, v in LJ(X2 + 'gameplay_fx.json').get('effects', {}).items():
        if v.get('emitters'): EF.setdefault(k, v)
    EF.update({k: v for k, v in OLDE.items() if v.get('emitters')}); EF.update({k: v for k, v in J.get('effects', {}).items() if v.get('emitters')})
    CF = {**OLD, **J.get('configs', {})}
    SP = H + 'start_meshes.json'; S = LJ(SP).get('meshes', {}); rng = np.random.default_rng(1)
    for f in {x['fx'] for x in X}:
        for o in (EF.get(f) or {}).get('emitters', {}).values():
            m = o.get('start_mesh'); b = m and m.split('/')[-1]
            if not m or b in S or not m.startswith('$/'): continue
            d = m.replace('$/', 'E:/DemonsSouls/data/models/').rsplit('/', 1)[0]; q = d + '/_cmn/' + b
            if not os.path.exists(q): log['no surface file ' + b] += 1; continue
            try: a = cmsh.read(q)
            except Exception as ex: log['surface not readable %s %s' % (b, repr(ex)[:40])] += 1; continue
            p = a['pos'].astype(float); t = a['idx'].reshape(-1, 3); A, C, D = p[t[:, 0]], p[t[:, 1]], p[t[:, 2]]
            ar = np.linalg.norm(np.cross(C - A, D - A), axis=1) / 2; k = rng.choice(len(t), 300, p=ar / ar.sum()); u = rng.random((300, 2)); fl = u.sum(1) > 1; u[fl] = 1 - u[fl]
            w = A[k] + (C[k] - A[k]) * u[:, :1] + (D[k] - A[k]) * u[:, 1:]
            S[b] = dict(file=q, triangles=len(t), area_m2=round(float(ar.sum()), 2), points_cm=[[round(float(v) * 100, 1) for v in (z[0], z[2], z[1])] for z in w])
    json.dump(dict(meshes=S), open(SP, 'w'), separators=(',', ':'))
    src = open(B + 'tools/fxp_export.py', encoding='utf8').read(); head = src[:src.index('\nat={}')]
    assert "'/vfx_m02_' in w0" in head and 'executioner|' in head
    head = head.replace('executioner|', '').replace('pts=pts[::3]; ', '')
    fxp = open(DD + 'fxp.txt', encoding='utf8').read().split('\n')
    tex_all = set(); summary = {}
    for world in sorted({x['world'] for x in X}):
        FP = DD + 'fxp_%s.txt' % world; PL = [x for x in X if x['world'] == world and not (x['fl'] & 1 and not x['fl'] & 4)]
        if world == 'Boletaria':
            bk = O + 'bak_fight/fxp_Boletaria_pre_trig22.txt'
            if not os.path.exists(bk): shutil.copyfile(FP, bk)
            old = open(FP, encoding='utf8').read().split('\n')
            if MARK_B in old: old = old[:old.index(MARK_B)]
            while old and not old[-1].strip(): old.pop()
        else:
            if os.path.exists(FP):
                bk = O + 'bak_fight/fxp_%s_pre_trig22.txt' % world
                if not os.path.exists(bk): shutil.copyfile(FP, bk)
            old = ['# more: meshes counted from here (tools/fxtrig_place.py: the placed effects of %s, export_fx2/placements_lv_*.json)' % world]
        have = {}
        for L in (fxp, old):
            cur = None
            for l in L:
                w = l.split(' ')
                if w[0] == 'C': cur = w[1].strip(); have.setdefault(cur, 0)
                elif w[0] in ('E', 'D') and cur: have[cur] += 1
        g = {'__file__': B + 'tools/fxp_export.py'}; exec(head, g)
        g['J'] = {**g['J'], **EF}; g['SM'] = {**g['SM'], **S}; g['NM'][0] = sum(1 for l in old if l.startswith('M '))
        if world == 'Boletaria': g['out'].append(MARK_B)
        g['at'] = {x['config']: (x['t'][9] * 100, x['t'][11] * 100, x['t'][10] * 100) for x in PL}
        for c in sorted({x['config'] for x in PL}):
            if c in have and have[c]: g['used'].add(c); continue
            if c in have:
                for x in PL:
                    if x['config'] == c: x['config'] = c + 'w'
                c = c + 'w'
                if c in have: continue
            x0 = next(x for x in PL if x['config'] == c)
            if x0['fx'] not in g['J']: log['%s: effect not measured %s' % (world, x0['fx'])] += 1; continue
            cf = CF.get(c) or (CF.get(c[:-1]) if c.endswith('w') else None)
            if not cf or not cf.get('emitters'):
                cf = dict(fx=x0['fx'], box_scale=x0['s'], values=x0['values'], emitters={}); assumed[x0['fx']] += 1
            try: g['emit'](c, cf)
            except Exception as ex: log['%s: rows failed %s %s' % (world, x0['fx'], repr(ex)[:60])] += 1; g['out'][:] = [l for l in g['out'] if l != 'C ' + c]
        n = collections.Counter(); seen = set(); V = lambda a: (a[0], a[2], a[1])
        for x in PL:
            t = x['t']; k = (x['fx'], tuple(round(q, 1) for q in t[9:12]))
            if x['config'] not in g['used'] or k in seen: n['left out ' + x['fx']] += 1; continue
            seen.add(k); n['placed'] += 1
            g['out'].append('P %s %s %.1f %.1f %.1f ' % (world, x['config'], t[9] * 100, t[11] * 100, t[10] * 100) + ' '.join('%.4f' % v for a in (t[0:3], t[6:9], t[3:6]) for v in V(a)))
        os.makedirs(ST, exist_ok=True); SF = ST + os.path.basename(FP)
        open(SF + '.tmp', 'w', encoding='utf8', newline='\n').write('\n'.join(old + g['out']) + '\n'); os.replace(SF + '.tmp', SF)
        tex_all |= g['tex']
        summary[world] = dict(placed=n['placed'], left_out=sum(v for k, v in n.items() if k.startswith('left')), kinds=len({x['fx'] for x in PL}),
                              lines=dict(collections.Counter(l.split(' ')[0] for l in g['out'])), skipped=dict(g['skip']))
        print(world, summary[world]['placed'], 'placed', summary[world]['left_out'], 'left out', summary[world]['lines'], flush=True)
    need = [t for t in sorted(tex_all) if not os.path.exists(B + 'NexusUE/Content/Ds/fxp/T_%s.uasset' % t)]
    os.makedirs(H + 'tex', exist_ok=True); import fx2_png
    DDS = {}
    for root in ('E:/DemonsSouls/data/textures_dds/particles', 'E:/DemonsSouls/data/textures_dds/textures/vfx', 'E:/DemonsSouls/data/textures_dds'):
        for rr, _, fs in os.walk(root):
            for f in fs:
                if f.endswith('.dds') and f[:-4] in need: DDS.setdefault(f[:-4], os.path.join(rr, f).replace('\\', '/'))
        if all(t in DDS for t in need): break
    ok = []; bad = []
    for t in need:
        if os.path.exists(B + 'export_fx2/' + t + '.png') or os.path.exists(H + 'tex/' + t + '.png'): ok.append(t); continue
        if t not in DDS: bad.append(t); continue
        try: fx2_png.dds(DDS[t], H + 'tex/' + t + '.png'); ok.append(t)
        except Exception as ex: bad.append(t + ' ' + repr(ex)[:60])
    open(H + 'tex_new.txt', 'w', newline='\n').write('\n'.join(ok) + '\n')
    json.dump(dict(worlds=summary, assumed_default_values=dict(assumed), log=dict(log), pictures_to_import=ok, pictures_missing=bad), open(H + 'place_write.json', 'w'), indent=1)
    print('pictures to import', len(ok), 'missing', len(bad), 'configs on file values (ASSUMED)', sum(assumed.values()), 'log', len(log))

if __name__ == '__main__':
    if 'sim' in sys.argv: do_sim()
    if 'write' in sys.argv: do_write()
