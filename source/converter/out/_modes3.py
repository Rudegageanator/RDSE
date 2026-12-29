import pickle, struct, collections, fx2_run as RR, glob, re
P=RR.P; fs=[f.replace('\\','/') for f in glob.glob(P+'**/*.cprt',recursive=True)]; RR.F[:]=['./'+f[len(P):-5] for f in fs]; out={}; miss=[]
for f in RR.F:
    try: es=RR.emitters(f[2:])
    except Exception as x: continue
    seen={}
    for e in es:
        seen[e['name']]=seen.get(e['name'],0)+1; nm=e['name'] if seen[e['name']]==1 else '%s (%d)'%(e['name'],seen[e['name']])
        b=e['raw']; ok=None
        for m in re.finditer(rb'\.csdr\0',b):
            i=m.end()+4
            if i+88>len(b): continue
            w=struct.unpack_from('<2I8f12I',b,i)
            if 0<w[2]<65 and 0<w[3]<65 and abs(w[4]*w[2]-1)<.01: ok=w; break
        t=[x.split('/')[-1][:-5] for x in e['paths'] if x.endswith('.ctxr')]; o=[x.split('/')[-1] for x in e['paths'] if not x.endswith(('.ctxr','.csdr'))]
        if ok: out[(f.split('/')[-1],nm)]=(ok,t,o)
        else: miss.append((f.split('/')[-1],nm,t,o))
print('found',len(out),'not',len(miss)); pickle.dump((out,miss),open('_flags.pkl','wb'))
print('combine',collections.Counter(((v[0][14]>>14)&3,len(v[1])) for v in out.values()))
B=collections.Counter(); [B.update([k]) for v in out.values() for k in range(32) if v[0][14]>>k&1]; print('bits',sorted(B.items()))
print('missing kinds',collections.Counter(tuple(x.split('.')[-1] for x in m[3]) for m in miss).most_common(6))
