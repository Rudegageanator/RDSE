import struct,sys,collections,re
def load(m): return open('E:/DemonsSouls/data/maps/cp11demonssouls/dvdroot/map/mapstudio/%s_00_00.msb'%m,'rb').read()
def sj(b,o): return b[o:b.find(b'\0',o)].decode('shift_jis','replace')
def sections(b):
    o=0; R={}
    while 1:
        z,_,nm,_,n,_=struct.unpack_from('<6I',b,o); E=[struct.unpack_from('<Q',b,o+0x18+8*i)[0] for i in range(n-1)]; nx=struct.unpack_from('<Q',b,o+0x18+8*(n-1))[0]; R[sj(b,nm)]=E
        if not nx: return R
        o=nx
def parts(m):
    b=load(m); P=sections(b)['PARTS_PARAM_ST']; out=[]; names=[]
    for o,e in zip(P,P[1:]+[len(b)]):
        h=struct.unpack_from('<30I',b,o); n=sj(b,o+h[0]); f=struct.unpack_from('<30f',b,o); names.append(n)
        out.append(dict(n=n,t=h[2],i=h[3],m=h[4],pos=f[8:11],rot=f[11:14],dg=h[17:25],gen=b[o+h[26]:o+h[28]] if h[28]>h[26] else b'',typ=b[o+h[28]:min(e,o+h[28]+96)],raw=h))
    return out
if __name__=='__main__':
    for m in sys.argv[1:] or ['m02_00','m02_01','m02_02','m02_03']:
        L=parts(m); print('==',m,collections.Counter(p['t'] for p in L))
        for p in L:
            if p['t']==5: print('%-16s ent %-6d filter %3d sound %3d | %s | draw %s'%(p['n'],struct.unpack_from('<i',p['gen'])[0],p['typ'][0],p['typ'][1],p['typ'][:88].hex(' ',4),' '.join('%x'%x for x in p['dg'])))
            if p['t']==11: print('%-16s CONNECT | %s'%(p['n'],p['typ'][:48].hex(' ',4)))
