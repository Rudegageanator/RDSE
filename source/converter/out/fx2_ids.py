import struct
D='E:/DemonsSouls/data/other/cp11demonssouls/_cmn/'
def raw(f):
    b=open(D+f,'rb').read(); n=struct.unpack_from('<I',b,0)[0]; R={}
    for i in range(n):
        h,o=struct.unpack_from('<II',b,4+8*i); p=8+8*i+o; R[h]=b[p:b.find(b'\0',p)].decode('utf8','replace')
    return R
def fnv(s):
    h=0x811c9dc5
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def ids(f='cp11effects.crmp',top=200000):
    R=raw(f); return {i:R[h] for i in range(top) for h in (fnv(str(i)),) if h in R}
if __name__=='__main__':
    R=raw('cp11effects.crmp'); I=ids(); print(len(R),len(I)); N=ids('cp11effectnames.crmp')
    import json,sys
    print(len(N)); json.dump({str(i):(I.get(i),N.get(i)) for i in sorted(set(I)|set(N))},open('E:/DemonsSouls/source/nexus_ue/out/fxids.json','w'),indent=0)
    for i in sorted(set(I)|set(N)):
        if not (I.get(i) or '').startswith('$/particles/debug') or 1 and 0: print(i,I.get(i),'|',N.get(i))
