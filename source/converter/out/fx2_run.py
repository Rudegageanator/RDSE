import fx2_emu, gl_run as GR, gl_emu as G, re, struct
from fx2_map import F,P
def params(b):
    r=lambda o:struct.unpack_from('<I',b,o)[0]; sz,n=r(8),r(12); p,h,t=88+r(88),92+r(92),96+r(96)
    return dict(size=sz,block=b[p:p+sz],items=[(r(h+4*i),r(t+8*i),r(t+8*i+4)) for i in range(n)]) if n else dict(size=0,block=b'',items=[])
def emitters(f):
    f=next(x for x in F if x.endswith('/'+f)); b=open(P+f+'.cprt','rb').read(); n=f.split('/')[-1]; L=[100+4*i+struct.unpack_from('<I',b,100+4*i)[0] for i in range(struct.unpack_from('<I',b,4)[0])]
    R=[]
    for i,o in enumerate(L):
        e=L[i+1] if i+1<len(L) else len(b); blk=b[o:e]; s=list(re.finditer(rb'\$/[ -~]+?\.(csdr|ctxr|cmdl|\w+)\0',blk)); nm=re.search(re.escape(n.encode())+rb':([^\0]+)',blk)
        p=[m[0].decode('latin1').strip('\0') for m in s]
        R.append(dict(i=i,name=nm[1].decode('latin1') if nm else '?',prog=[x.split('/')[-1][:8] for x in p if x.endswith('csdr')][0],tex=[x.split('/')[-1] for x in p if x.endswith('ctxr')],paths=p,raw=blk,off=o)); R[-1]['par']=params(b)
    return R
def LV(t):
    t=re.sub(r'(?m)T=res_lookup_\(.*$','T=0',t)
    return re.sub(r'fmt_load_v_\(vs,a,(\d)\)',lambda m:'['+','.join(['0']*(4-int(m[1]))+['LD(a+4*%d)'%k for k in range(int(m[1]))])+']',t)
def prog(p):
    if p not in GR.PRG: ns=dict(vars(G)); exec(compile(LV(G.compile_('fx2_hlsl/'+p+'.hlsl')),p,'exec'),ns); GR.PRG[p]=ns
    return GR.PRG[p]
GR.emitters=emitters; GR.prog=prog
def cb(e): return [struct.unpack_from('<f',e['raw'],0x40+4*k)[0] for k in range(struct.unpack_from('<I',e['raw'],0)[0]//4)]
def show():
    for f in F:
        for e in emitters(f.split('/')[-1]):
            print('=====',f,e['i'],e['name'],e['prog'],'max',struct.unpack_from('<I',e['raw'],0x18)[0]); print('  hdr',e['raw'][:0x40].hex(' ',4)); print('  ',[x for x in e['paths'] if 'csdr' not in x]); print('  cb',{4*k:float('%.4g'%x) if 1e-6<abs(x)<1e8 else hex(struct.unpack('<I',struct.pack('<f',x))[0]) for k,x in enumerate(cb(e)) if x!=0})
if __name__=='__main__': show()
