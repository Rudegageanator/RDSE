import re,os,pickle
P='E:/DemonsSouls/source/nexus_ue/export_light/_names.pkl'
def fnv(s):
    h=0x811c9dc5
    for c in s.encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def names():
    if os.path.exists(P): return pickle.load(open(P,'rb'))
    b=open('E:/DemonsSouls/source/out/eboot.elf','rb').read(); W=set()
    for m in re.finditer(rb'[A-Za-z_][\w:]{2,90}',b):
        s=m.group().decode(); W.add(s); W.update(x for x in s.split(':') if x)
        if len(s)>4: W.add(s[1:])
    H={}
    for w in sorted(W,key=len,reverse=True): H[fnv(w)]=w
    pickle.dump(H,open(P,'wb')); return H
if __name__=='__main__':
    if os.path.exists(P): os.remove(P)
    H=names(); print(len(H)); open('w.txt','w').write('\n'.join(sorted(set(H.values()))))
