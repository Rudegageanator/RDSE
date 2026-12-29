import os,re,json,glob
R='E:/DemonsSouls/source/nexus_ue/'; DD=R+'NexusUE/Content/Ds/Data/'; PART='E:/DemonsSouls/data/effects/particles/'
def all_cprt():
    C={}
    for p in glob.glob(PART+'**/*.cprt',recursive=True): C.setdefault(os.path.basename(p)[:-5].lower(),p.replace('\\','/'))
    return C
W=re.compile(r'[A-Za-z0-9_\-]+')
def have_words():
    h=set()
    fs=[f for f in glob.glob(DD+'*') if os.path.isfile(f) and re.search(r'(fx|film|spells|game|objects|evbeh|bodies|gen|ev_).*\.(txt|json|lua)$',os.path.basename(f)) and '.before' not in f and not os.path.basename(f).startswith('fxwire')]
    for f in fs:
        if os.path.getsize(f)>200e6: continue
        t=open(f,encoding='utf8',errors='replace').read().lower()
        for w in W.findall(t): h.add(w[2:] if w.startswith('g:') else w)
        for w in re.findall(r'g:([a-z0-9_\-]+)',t): h.add(w)
    for f in glob.glob(R+'export_fx2/placements*.json'):
        P=json.load(open(f,encoding='utf8'))
        for c in (P.get('configs') or {}).values():
            if isinstance(c,dict) and c.get('fx'): h.add(c['fx'].lower())
    for f in glob.glob(R+'NexusUE/Source/NexusUE/*.cpp'):
        for w in W.findall(open(f,encoding='utf8',errors='replace').read().lower()): h.add(w)
    return h,fs
if __name__=='__main__':
    C=all_cprt(); h,fs=have_words(); miss=sorted(n for n in C if n not in h)
    print('cprt',len(C),'wired',len(C)-len(miss),'unwired',len(miss),'files',len(fs))
    import collections; print(collections.Counter(C[n][len(PART):].split('/')[0] for n in miss).most_common())
