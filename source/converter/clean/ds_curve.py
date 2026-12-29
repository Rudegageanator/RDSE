import os,sys,glob
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
for _p in(H_,H_+'../tools'):
    if _p not in sys.path: sys.path.append(_p)
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/shaders/coredata/enginesupport/shaders/_ps5/postprocessing/'
def steps(step): step('curve','ds_curve','')
def degree4(S,x,y,memo):
    if x is y: return [0.,1.]
    if S.num(x): return [float(x)]
    if not isinstance(x,S.E) or x.id in memo and memo[x.id] is None: return None
    if x.id in memo: return memo[x.id]
    memo[x.id]=None; r=None
    if x.op in('+','-','*'):
        a,b=(degree4(S,z,y,memo) for z in x.a)
        if a and b:
            if x.op=='*': r=[0.]*(len(a)+len(b)-1); [r.__setitem__(i+j,r[i+j]+u*v) for i,u in enumerate(a) for j,v in enumerate(b)]
            else: n=max(len(a),len(b)); s=-1 if x.op=='-' else 1; r=[(a[i] if i<len(a) else 0.)+s*(b[i] if i<len(b) else 0.) for i in range(n)]
            if len(r)>5: r=None
    memo[x.id]=r; return r
def curves(S):
    o=[]
    for s in list(S.ORDER):
        if s.op!='saturate': continue
        x=s.a[0]
        while isinstance(x,S.E) and x.op=='max' and 0 in[z for z in x.a if S.num(z)]: x=next(z for z in x.a if not S.num(z))
        if not(isinstance(x,S.E) and x.op=='*'): continue
        for r,n in(x.a,x.a[::-1]):
            if not(isinstance(r,S.E) and r.op=='rcp' and isinstance(n,S.E)): continue
            st=[n]; seen=set()
            while st:
                y=st.pop()
                if not isinstance(y,S.E) or y.id in seen or len(seen)>60: continue
                seen.add(y.id); a=degree4(S,n,y,{}); b=degree4(S,r.a[0],y,{}) if a and len(a)==5 else None
                if b and len(b)==5 and y.op not in('+','-','*'): o.append((a,b)); break
                st+=[z for z in y.a if isinstance(z,S.E)]
    return o
def main():
    import ds_surf as SU, fx_vm as F
    S=SU.tools()['S']; got={}; n=0
    for f in sorted(glob.glob(D+'ps_postprocess_*.csdr')):
        L=F.parts(open(f,'rb').read())
        for i,st in enumerate(SU.stages(L)):
            if st!='ps': continue
            n+=1
            try: S.run(SU.text(L,i,True),collapse=True)
            except SU.No: continue
            for a,b in curves(S): got.setdefault((tuple(float('%.7g'%v) for v in a),tuple(float('%.7g'%v) for v in b)),[]).append(os.path.basename(f))
    if len(got)!=1: print('tone curve: %d different ones in %d programs'%(len(got),n),list(got.values())[:3]); sys.exit(1)
    (a,b),_=next(iter(got.items())); q=[*a[:0:-1],*b[:0:-1],a[0],b[0],1.,0.]; f=R+'NexusUE/Content/Ds/Data/curve.txt'; os.makedirs(os.path.dirname(f),exist_ok=True); open(f,'w',newline='\n').write(' '.join('%.7g'%v for v in q)+'\n'); print('tone curve: found in %d of %d programs, always the same'%(len(set(next(iter(got.values())))),n))
if __name__=='__main__': main()
