import fx2_run as R, struct, re, glob
def fnv(s):
    h=0x811c9dc5
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def par(e): return {4*i:struct.unpack_from('<I',e['par']['block'],4*i)[0] for i in range(e['par']['size']//4)}
_H={}
def names():
    if not _H:
        import os,json
        if os.path.exists('fx2_hash.json'): _H.update({int(k):v for k,v in json.load(open('fx2_hash.json')).items()})
        else:
            for p in glob.glob('E:/DemonsSouls/data/other/**/*.cgpr',recursive=True):
                for m in re.finditer(rb'\x25\x93\xf5\x7b(.)(.)([ -~]+)',open(p,'rb').read(),re.S):
                    w=m[3][:m[2][0]].decode(); _H[fnv(w)]=w
            json.dump(_H,open('fx2_hash.json','w'))
    return _H
def table(e):
    H=names(); return {H.get(h,'hash_%08x'%h):(o,s,list(struct.unpack_from('<%df'%(s//4),e['par']['block'],o))) for h,o,s in sorted(e['par']['items'],key=lambda x:x[1])}
if __name__=='__main__':
    for f in R.F:
        E=R.emitters(f.split('/')[-1]); print('==',f.split('/')[-1],[(x['i'],x['name'],struct.unpack_from('<I',x['raw'],0x18)[0],[t[:-9] for t in x['tex']]) for x in E])
        print('    ',{k:(v[0],[round(x,4) for x in v[2]]) for k,v in table(E[0]).items()})
