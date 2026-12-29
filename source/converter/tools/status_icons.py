import sys,os; H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import ui_export as U
O=os.path.dirname(H).replace('\\','/')+'/NexusUE/Content/Ds/ui/menu/'; os.makedirs(O,exist_ok=True); got=[]
for i in list(range(0,10000)):
    n='Tex_StatusIcon_%d'%i; hs=U.h(n)
    if hs in U.ENT: U.cut(hs).save(O+n+'.png'); got.append(i)
print('status icons cut:',got)
