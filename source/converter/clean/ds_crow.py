import sys,os,re,glob,struct
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; OUT=R+'NexusUE/Content/Clean/'; AN='E:/DemonsSouls/data/animations/characters/'; SCR='E:/DemonsSouls/data/other/scripts/worlds/'
for q in(R+'tools',R+'clean'):
    if q not in sys.path: sys.path.append(q)
WHO='o5995'
CLIP={100:'wall01',101:'wall02',102:'wall03',103:'lookingdown01',104:'lookingdown02',105:'pillar01',106:'pillar02',107:'crowhorse01',108:'crowhorse02',200:'perchtofly',300:'bpcrow_flying',301:'bpcrow_flyingreverse',302:'bpcrow_flyingleft',303:'bpcrow_flyingright'}
WORLD=(('Boletaria','m02_00_00_00',[1090,1091]+list(range(1093,1116))),('Boletaria','m02_01_00_00',list(range(1230,1251))),('Boletaria','m02_02_00_00',list(range(1565,1595))),('Valley','m05_00_00_00',list(range(1041,1050))))
def turn(a,b,c):
    import numpy as np
    m=np.array([a,b,c],float).T; w=np.sqrt(max(0,1+m[0,0]+m[1,1]+m[2,2]))/2
    if w>1e-3: return [(m[2,1]-m[1,2])/(4*w),(m[0,2]-m[2,0])/(4*w),(m[1,0]-m[0,1])/(4*w),w]
    i=int(np.argmax(np.diag(m))); j,k=(i+1)%3,(i+2)%3; s=np.sqrt(max(1e-9,1+m[i,i]-m[j,j]-m[k,k]))*2; q=[0,0,0,(m[k,j]-m[j,k])/s]; q[i]=s/4; q[j]=(m[j,i]+m[i,j])/s; q[k]=(m[k,i]+m[i,k])/s; return q
def places():
    import brk_props as P
    O=[]
    for w,m,ids in WORLD:
        L=[]
        for x in P.tree(SCR+'%s/_cmn/%s_legacy_instances.cgpr'%(m,m)):
            if not x.n.startswith(WHO+'_') or x.p>=0 or len(x.c)<2: continue
            t=P.xform(x)[0]; L.append((x.n,t,next((v for c in x.c[1:] for v in [struct.unpack_from('<i',c.b,c.o+216)[0] if c.e-c.o>=220 else -1] if v>=0),0)))
        L.sort(key=lambda x:x[0]); assert len(L)==len(ids),(m,len(L),len(ids))
        V=lambda a:[a[0],a[2],a[1]]
        for i,(n,t,k) in zip(ids,L):
            q=turn(V(t[0:3]),V(t[6:9]),V(t[3:6])); O.append('C %s %d %.1f %.1f %.1f %.5f %.5f %.5f %.5f %d'%(w,i,*[100*v for v in V(t[9:12])],*q,k))
    return O
def main():
    import conv_body as B,snd_build as S
    from ds_pairs import sounds
    f=AN+'bp_crow/animation/_cmn/'; sk=B.Skel(next(iter(glob.glob('E:/DemonsSouls/data/models/characters/bp_crow/_cmn/*.cskl')+glob.glob(AN+'bp_crow/_cmn/*.cskl')))); B.O=OUT; os.makedirs(OUT,exist_ok=True)
    r=B.write(WHO+'__perch',sk,[],[('a%02d_%04d'%(k//10000,k%10000),f+n+'.cani') for k,n in sorted(CLIP.items())],own=list(range(len(sk.N)))); assert r['moves']==len(CLIP) and not r['faults'],r
    O=places(); s=sounds(S.Caws('bp_crow'),set(CLIP.values())); num={n:k for k,n in CLIP.items()}
    O+=['S %s %d %g %s %s'%(WHO,num[c],t,x,b) for c in sorted(s) for t,x,b in sorted(s[c])]
    os.makedirs(D,exist_ok=True); open(D+'crow.txt','w',encoding='utf8',newline='\n').write('\n'.join(O)+'\n'); print('crows',sum(x[:2]=='C ' for x in O),'movements',r['moves'],'sounds',sum(x[:2]=='S ' for x in O)); return 0
if __name__=='__main__': sys.exit(main())
