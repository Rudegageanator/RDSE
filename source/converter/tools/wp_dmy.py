import sys,os,glob,re
H_=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); B=os.path.dirname(H_)+'/'
src=open(H_+'/fxg_more.py',encoding='utf8').read().split('PARTS_=0')[0]; G={'__file__':H_+'/fxg_more.py','__name__':'more'}; exec(compile(src,'fxg_more','exec'),G)
PF=G['PF']; floats=G['floats']
u=lambda v:(v[0]*100,v[2]*100,v[1]*100); out=[]
for p in sorted(glob.glob('E:/DemonsSouls/data/other/scripts/cp11/weapons/_cmn/wp_*.cgpr')):
    P={}
    for x in PF.dump(p):
        m=re.match(r'dmy\d+_(\d+)_',str(x[1]))
        if not m or int(m[1]) in P: continue
        o=None
        for c in x[6]:
            if c[1]=='BaseGameProperties':
                for v in c[2].values():
                    if isinstance(v,dict) and 'Transform' in v: o=floats(v['Transform'])
        if o: P[int(m[1])]=u(o[9:12])
    if P: out.append(os.path.basename(p)[:-5].replace("'",'')+' '+' '.join('%d %g %g %g'%(k,*[round(a,2) for a in v]) for k,v in sorted(P.items())))
open(B+'NexusUE/Content/Ds/Data/wpdmy.txt','w',newline='\n').write('\n'.join(out)+'\n'); print(len(out)); print(out[:2])
