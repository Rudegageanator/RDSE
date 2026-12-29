import struct
def bnd(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,0x10)[0]; o={}
    for i in range(n):
        _,sz,off,_,no,_=struct.unpack_from('<6I',b,0x20+i*24); e=b.index(b'\0',no); o[b[no:e].decode('shift_jis').split('\\')[-1]]=b[off:off+sz]
    return o
