import sys,struct,re,json,collections; import numpy; sys.path.append('E:/DemonsSouls/source/nexus_ue/tools'); sys.path.append('E:/DemonsSouls/source/tools')
import numpy,cgpr,os
import bol_convert as B
def comps(room):
    W='E:/DemonsSouls/data/other/scripts/worlds/'; p=next((x for x in (W+room[:3]+'_00_00_00/'+room+'/_cmn/'+room+'.cgpr',W+room[:3]+'_00_00_00/_cmn/'+room+'.cgpr',W+room[:3]+'_01_00_00/'+room+'/_cmn/'+room+'.cgpr',W+room[:3]+'_01_00_00/_cmn/'+room+'.cgpr') if os.path.exists(x)),None)
    if not p: import glob; p=(glob.glob(W+'**/'+room+'.cgpr',recursive=True)+[None])[0]
    if not p: print('no file',room,file=sys.stderr); return []
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b); out=[]
    for name,fl,ix,par in E: out.append((name,fl,par,[(c[i][0],b[c[i][1]:c[i][1]+c[i][2]]) for i in ix]))
    return out
if __name__=='__main__':
    print(B.objlist_path(sys.argv[1]))
    for n,fl,par,C in comps(sys.argv[1]):
        if re.search(sys.argv[2],n):
            print('##',n,fl,par)
            for h,q in C:
                if h!='c1a69458': print('  ',h,len(q),q.hex(' ',4)[:2600]); print('      ',re.findall(rb'[ -~]{4,}',q)[:40])
