import struct
D='E:/DemonsSouls/data/effects/particles/fogdoors/_cmn/'
def size(n):
    from leave import thing
    with thing(n): return _size(n)
    return 3.,4.
def _size(n):
    b=open(D+n+'.cprt','rb').read(); F=lambda i:struct.unpack_from('<f',b,i)[0]
    for q in range(300,700,4):
        if b[q+4:q+12]==struct.pack('<2f',.25,.25) and F(q)>0 and F(q-40)>0 and F(q-32)>0: return round(F(q-40),3),round(F(q-32),3)
    raise ValueError('no size in '+n)
