import struct,json
P='E:/DemonsSouls/data/maps/cp11demonssouls/dvdroot/map/mapstudio/'
def sections(f):
    b=open(P+f+'.msb','rb').read(); s=0; o={}
    while 1:
        no,n=struct.unpack_from('<QI',b,s+8); of=struct.unpack_from('<%dQ'%n,b,s+24); o[b[no:b.index(b'\0',no)].decode()]=of[:-1]
        if not of[-1]: return b,o
        s=of[-1]
def nm(b,e,o): e+=o; return b[e:b.index(b'\0',e)].decode('shift_jis','replace')
