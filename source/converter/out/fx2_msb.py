import struct,sys
def load(m): return open('E:/DemonsSouls/data/maps/cp11demonssouls/dvdroot/map/mapstudio/%s_00_00.msb'%m,'rb').read()
def sj(b,o): return b[o:b.find(b'\0',o)].decode('shift_jis','replace')
def sections(b):
    o=0; R={}
    while 1:
        z,_,nm,_,n,_=struct.unpack_from('<6I',b,o); E=[struct.unpack_from('<Q',b,o+0x18+8*i)[0] for i in range(n-1)]; nx=struct.unpack_from('<Q',b,o+0x18+8*(n-1))[0]; R[sj(b,nm)]=E
        if not nx: return R
        o=nx
def sfx(m):
    b=load(m); S=sections(b); reg=[sj(b,o+struct.unpack_from('<I',b,o)[0]) for o in S['POINT_PARAM_ST']]; out=[]
    for o in S['EVENT_PARAM_ST']:
        h=struct.unpack_from('<12I',b,o)
        out.append((o,h,sj(b,o+h[0])))
    return b,S,reg,out
if __name__=='__main__':
    for m in sys.argv[1:]:
        b,S,reg,out=sfx(m); print({k:len(v) for k,v in S.items()}); import collections; seen=collections.Counter()
        for (o,h,n),o2 in zip(out,[x[0] for x in out[1:]]+[out[-1][0]+96]):
            seen[h[3]]+=1
            if seen[h[3]]<3 or 'SFX' in n or '光' in n or '壁' in n: print(n,h,b[o+48:o2].hex(' ',4)[:260])
