import pickle,glob,os,sys,re
R='E:/DemonsSouls/source/nexus_ue/'; D={}
for p in sorted(glob.glob(R+'out/caws/*.pkl')):
    c=os.path.basename(p).split('_')[0]
    q_=pickle.load(open(p,'rb'))
    if isinstance(q_,tuple): q_=q_[2]
    if not isinstance(q_,dict): continue
    for (clip,state),L in q_.items():
        m=re.match(r'a(\d+)_(\d+)$',clip)
        if not m: continue
        for q in L:
            if 'FlagType_Dead' in str(q[1]): k=(c,int(m[1])*10000+int(m[2])); D[k]=min(D.get(k,1e9),q[0])
for (clip,state),L in pickle.load(open(R+'out/caws_player.pkl','rb')).items():
    m=re.match(r'a(\d+)_(\d+)$',clip)
    if not m or int(m[1]): continue
    for q in L:
        if str(q[1])=='kCP11ChrCtrlFlagType_Dead': k=('knight',int(m[2])); D[k]=min(D.get(k,1e9),q[0])
o=sys.argv[1] if len(sys.argv)>1 else R+'NexusUE/Content/Ds/Data/deadat.txt'
open(o,'w',newline='\n').write('# creature clip second: when the original flags it dead (tools/deadat.py)\n'+''.join('%s %d %.3f\n'%(c,n,t) for (c,n),t in sorted(D.items())))
print(len(D),'clips of',len({c for c,_ in D}),'creatures ->',o); print([ (c,n,round(t,2)) for (c,n),t in sorted(D.items()) if t>1.5])
