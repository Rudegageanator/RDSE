import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import trail_data as TD
u=lambda v:(v[0]*100,v[2]*100,v[1]*100)
out=[]
for k,(n,mu,sc,ed) in sorted(TD.all_().items()):
    if not k.startswith('wp_'): continue
    out.append('%s %d %s %g %g %g %g'%(k.replace("'",''),len(ed),' '.join('%g'%x for a,b in ed for x in u(a)+u(b)),mu or 1,*[100*(x or y) for x,y in zip(sc,(.035,.02,.01))]))
open('E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/blades.txt','w',newline='\n').write('\n'.join(out)+'\n'); print(len(out))
