import sys,glob,os,re
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; import fx2_prefab as PF; PF.L.CUT=100000
W={'m01':'Nexus','m02':'Boletaria','m03':'Storms','m04':'Latria','m05':'Valley','m06':'Stonefang'}; O=sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/camvol.txt'
def fnv(s,h=0x811c9dc5):
    for c in s.encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
H=fnv('CameraHintVolume').to_bytes(4,'little'); L=[]; n={}
for p in sorted(glob.glob('E:/DemonsSouls/data/other/scripts/worlds/**/*.cgpr',recursive=True)):
    if H not in open(p,'rb').read(): continue
    m=re.search(r'worlds[\\/](m\d\d)_(\d\d)_',p)
    if not m: print('no world',p); continue
    w=W.get(m[1]) or {'m0800':'Tutorial','m0801':'Tutorial','m0802':'TutorialDragon'}[m[1]+m[2]]
    for x in PF.dump(p):
        for q in x[-1]:
            if q[1]!='CameraHintVolume': continue
            d=q[2]; b,=[r[2]['#f7642d1d'] for r in x[-1] if r[1]=='BaseGameProperties']; T=list(b['Transform']); assert len(T)==12 and x[3]==-1,(p,x[1]); T[10]-=480 if w=='Nexus' else 0
            assert d['#3bd8f97f']==1; S=list(b['Scale']); F=d['#51ff9b4c']; h=d.get('#e0272ae5',-1) if d.get('#2b8141bd')==1 else -1
            L.append('%s %d %.5g %.5g %s %s'%(w,d.get('Priority',0),d['MaxDistance'],h,' '.join('%.5g'%round(v,5) for v in T[9:]+T[:9]+S+list(F)),os.path.basename(p)[:-5])); n[w]=n.get(w,0)+1
open(O,'w',newline='\n').write('\n'.join(L)+'\n'); print(len(L),n)
