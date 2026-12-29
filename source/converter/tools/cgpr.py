import struct
def varint(b,o):
    v=0; s=0
    while 1:
        c=b[o]; o+=1; v|=(c&127)<<s; s+=7
        if not c&128: return v,o
def comps(b):
    n=struct.unpack_from('<I',b,0)[0]; o=4; out=[]
    for k in range(n):
        h=b[o:o+4].hex(); z,p=varint(b,o+4)
        if p+z>len(b): return out,o,n
        out.append((h,p,z)); o=p+z
    return out,o,n
def entities(b):
    c,o,n=comps(b); out=[]
    def ent(o,par):
        ln,o2=varint(b,o+16); name=b[o2:o2+ln].decode('latin1'); o=o2+ln; fl,k=struct.unpack_from('<II',b,o); o+=8; ix=[]
        if k>64: raise ValueError('component count %d at %d'%(k,o))
        for _ in range(k): ix.append(struct.unpack_from('<I',b,o+16)[0]); o+=20
        me=len(out); out.append((name,fl,ix,par)); ch=struct.unpack_from('<I',b,o)[0]; o+=4
        if ch>5000: raise ValueError('children %d at %d'%(ch,o))
        for _ in range(ch): o=ent(o,me)
        return o
    cnt=struct.unpack_from('<I',b,o)[0]; o+=4
    for _ in range(cnt): o=ent(o,-1)
    return c,out,o
