import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','tools'))
from tae_data import bnd,R
from ai_window import events
from fight_extra import blows,KINDS
OUT='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
def main():
    L=[]; n=0
    for c in sorted(os.listdir(R)):
        f=R+'%s/%s.anibnd'%(c,c)
        if not c.startswith('c') or c=='c0000' or not os.path.exists(f): continue
        T=[(k[:-4],b) for k,b in bnd(f).items() if k.endswith('.tae')]
        if len(T)!=1 or T[0][0]==c: continue
        t,b=T[0]; n+=1; L.append('same %s %s'%(c,t)); E=events(b); Q={}
        for k,ev in sorted(E.items()):
            w=[(s,e) for s,e,ty,a in ev if ty==0 and a==23]
            if w: L.append('win %s %d %.3f %.3f'%(c,k,min(x[0] for x in w),max(x[1] for x in w)))
            Z=blows(b,k)
            if any(p[3]!=q[3] and p[0]<q[1] and q[0]<p[1] for p in Z for q in Z): L+=['slot %s %d %d %d'%(c,k,i,x[3]) for i,x in enumerate(Z) if x[3]]
            H=sorted({(s,e) for s,e,ty,a in ev if ty==0 and a==7})
            if len(H)>1: L+=['hold %s %d %.3f %.3f'%(c,k,s,e) for s,e in H]
            L+=['%s %s %d %.3f %.3f'%(KINDS[a],c,k,s,e) for s,e,ty,a in ev if ty==0 and a in KINDS]
            w=[(a,s,e) for s,e,ty,a in ev if ty==229 and a>0]
            if w: a,s,e=max(w); L.append('noise %s %d %d %.3f %.3f'%(c,k,a,s,e))
    os.makedirs(OUT,exist_ok=True); L=list(dict.fromkeys(L)); open(OUT+'odd.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print('creatures with a timing file of another name: %d, %d lines'%(n,len(L)))
    if not n: sys.exit(1)
main()
