import fx2_run as R, fx2_all as A, struct
_e=R.emitters
def rb(e):
    b=e['raw']; k=b.find(b'.csdr\0')
    while k>=0:
        j=k+6
        for a in range(j,min(j+8,len(b)-60)):
            if struct.unpack_from('<I',b,a)[0]==0x58: 
                g=struct.unpack_from('<4f',b,a+8); f=(g[0],g[2],g[3],g[1]); fl=struct.unpack_from('<II',b,a+56); return dict(off=a,grid=f,flags=fl[0],mode=fl[1],fl2=struct.unpack_from('<6f',b,a+64),raw=b[a:a+0x58+16].hex(' ',4))
        k=b.find(b'.csdr\0',k+6)
_rb=rb
def rb(e): return _rb(e) or dict(off=0,grid=(1.,1.,1.,1.),flags=0,mode=-1,fl2=(0.,float('inf'),100.,-0.,0.,0.),raw='')
if __name__=='__main__':
    for f in R.F:
        for e in _e(f.split('/')[-1]):
            r=rb(e); print(f.split('/')[-1],e['i'],e['name'],e['tex'][:2],r and ([round(x,3) for x in r['grid']],hex(r['flags']),r['mode'],[float('%.3g'%x) for x in r['fl2']]))
