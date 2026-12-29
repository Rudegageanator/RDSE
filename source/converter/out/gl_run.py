import gl_emu as G,struct,re,sys
CP='E:/DemonsSouls/data/effects/particles/pickups/loot/_cmn/'
def emitters(f):
    b=open(CP+f+'.cprt','rb').read(); P=bytes.fromhex('0c0000001000000004000000'); L=[];k=b.find(P)
    while k>=0: L.append(k-4); k=b.find(P,k+4)
    R=[]
    for i,o in enumerate(L):
        e=L[i+1] if i+1<len(L) else len(b); blk=b[o:e]; s=list(re.finditer(rb'\$/[ -~]+?\.(csdr|ctxr)',blk)); nm=re.search(re.escape(f.encode())+rb':([^\0]+)',blk)
        R.append(dict(i=i,name=nm[1].decode('latin1'),prog=[m[0].decode().split('/')[-1][:8] for m in s if m[1]==b'csdr'][0],tex=[m[0].decode().split('/')[-1] for m in s if m[1]==b'ctxr'],raw=blk,off=o))
    return R
NAMES={1:'USR',2:'CB',3:'CTX',4:'FRM',5:'LIST',6:'INST',7:'IVAR',8:'PART',9:'OUT'}
class Mem:
    def __init__(s): s.d={}; s.log={}; s.st={}
    def key(s,a): return NAMES.get(a>>40 if a>>40 else 0,'?%x'%(a>>32)),a&0xffffffff
    def LD(s,a):
        v=s.d.get(a,0); s.log.setdefault(s.key(a),v); return v
    def ST(s,a,v): s.d[a]=v&0xffffffff; s.st[s.key(a)]=v&0xffffffff
    def AT(s,a,op,v,c):
        x=s.LD(a); y=(x+v)&0xffffffff if op==0 else max(x,v) if op==5 else min(x,v) if op==3 else x|v if op==7 else v; s.log.setdefault(('AT',op)+s.key(a),v); s.d[a]=y; return x
    def f(s,seg,o,x): s.d[(seg<<40)+o]=struct.unpack('<I',struct.pack('<f',x))[0]
    def u(s,seg,o,x): s.d[(seg<<40)+o]=x&0xffffffff
    def p(s,seg,o,t): s.u(seg,o,0); s.u(seg,o+4,t<<8)
    def vs(s,seg,o,t): s.u(seg,o,0); s.u(seg,o+4,t<<8); s.u(seg,o+8,0xffffffff); s.u(seg,o+12,3<<28)
PRG={}
def prog(p):
    if p not in PRG: ns=dict(vars(G)); exec(compile(G.compile_('gl_hlsl/'+p+'.hlsl'),p,'exec'),ns); PRG[p]=ns
    return PRG[p]
if __name__=='__main__':
    for f in('loot_core_blue_v5','loot_souls_yellow_v5','loot_souls_blue_v5'):
        for e in emitters(f): print(f,e['i'],e['name'],e['prog'],e['tex'],len(e['raw']),e['raw'][:56].hex(' ',4))
