import sys,json
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); import flver_dmy
t=open(R+'tools/game_build.py',encoding='utf8').read(); t=t[:t.index("G={'classes'")]; g={'__file__':R+'tools/game_build.py'}; exec(t,g); N=g['I']('NpcParam')
G=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8')); O=sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/lockon.txt'
L=[]; none=[]
for c in sorted({e['n'][:5] for m in G['maps'].values() for e in m['enemies']}|{'c0000'}):
    try: d,_=flver_dmy.load(c)
    except Exception as x: print(c,repr(x)[:80]); continue
    r=[(i,b,p) for i,_,b,p in d if 220<=i<228]
    if not r: none.append(c)
    for i,b,p in r: L.append('p %s %d %s %.1f %.1f %.1f'%(c,i,((b or '-').lower().replace(c+' ','').replace(' ','_')) or '-',-float(p[0])*100,float(p[2])*100,float(p[1])*100))
for i,v in sorted(N.items(),key=lambda x:int(x[0])):
    if v['lockDist']: L.append('r %s %d'%(i,v['lockDist']))
import glob,os,struct; sys.path.insert(0,R+'out'); import fx2_prefab as PF; PF.L.CUT=100000; own={}
WHAT={'PlayerHeight':'h','CameraDistance':'d','#52b37e35':'d','TargetYOffset':'y','#03efe030':'y','PitchShift':'s'}
def keys(v):
    if 'Value' in v: return '- 1 0 %.5g 0 0'%v['Value']
    h=bytes.fromhex(v['#a6d90da4'][4:]) if '#a6d90da4' in v else bytes.fromhex(v['SplineData'][4:]); n=struct.unpack_from('<I',h,3)[0]; assert len(h)==7+24*n; i=v['Input']; assert not any(i[k] for k in('Scale','Offset','Min','Max'))
    q=[]
    for k in range(n): x,a,ix,iy,ox,oy=struct.unpack_from('<6f',h,7+24*k); q+=[x,a,iy/ix if abs(ix)>1e-6 else 0,oy/ox if abs(ox)>1e-6 else 0]
    if all(q[4*k+1]==q[1] for k in range(n)): return '- 1 0 %.5g 0 0'%q[1]
    return '%s %d %s'%({'CameraControl_PlayerToEnemy_Distance':'e','CameraControl_PercentOfDesiredCameraDistance':'p'}[i['Name']],n,' '.join('%.5g'%x for x in q))
for f in sorted(glob.glob('E:/DemonsSouls/data/**/c????_*.cgpr',recursive=True)):
    c=os.path.basename(f)[:5]
    for x in PF.dump(f):
        for q in x[-1]:
            if q[1]=='CameraTargetControls':
                k={WHAT.get(a,a):v for a,v in q[2].items() if v!=0.0}; assert set(k)<=set('hdys'),(f,list(k)); r=['c %s %s %s'%(c,a,keys(v)) for a,v in sorted(k.items())]
                if own.setdefault(c,r)!=r: print('differs from the first of its kind, left out:',os.path.basename(f),r)
for c in sorted(own): L+=own[c]
open(O,'w',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'rows; no lock point:',' '.join(none))
