import sys,struct,os,json; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
R='E:/DemonsSouls/data/animations/cp11demonssouls/dvdroot/chr/'
def bnd(f):
    b=open(f,'rb').read(); fm,_,n=struct.unpack_from('<III',b,12)[0],0,struct.unpack_from('<I',b,0x10)[0]; st=24 if fm&4 else 20; o={}
    for i in range(n):
        _,sz,off,_,no=struct.unpack_from('<5I',b,0x20+i*st); o[b[no:b.index(b'\0',no)].decode('shift_jis').replace('/','\\').split('\\')[-1]]=b[off:off+sz]
    return o
def tae(b):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); cnt=u('I',0x44)[0]; tab=u('Q',0x48)[0]; out={}
    for i in range(cnt):
        aid,off=u('QQ',tab+i*16) 
        out[aid]=off
    return out
if __name__=='__main__':
    b=bnd(R+'c2000/c2000.anibnd')['c2000.tae']; u=lambda f,o:struct.unpack_from('<'+f,b,o)
    print(b[0x40:0x70].hex(' ',4)); print(b[0x80:0x100].hex(' ',4)); t=tae(b); print(list(t.items())[:12])
    for k in list(t)[:60]:
        if k in(3000,0,2000,200) : o=t[k]; print(k,hex(o),b[o:o+0x60].hex(' ',4)); e=u('Q',o)[0]; print('  ev',b[e:e+0x90].hex(' ',4)) if e<len(b) else 0
    for c in('c0000/c0000.anibnd','c0000/c0000_a2x.anibnd'):
        d=bnd(R+c); print(c,[(k,len(v)) for k,v in d.items()][:40])
