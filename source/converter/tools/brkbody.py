import json,os
R='E:/DemonsSouls/source/nexus_ue/'; out=[]
for k,m in json.load(open(R+'tools/lv_names.json')).items():
    f=R+'export_'+k+'/collision.json'
    if not os.path.exists(f): continue
    n=0
    for i in json.load(open(f,encoding='utf8'))['inst']:
        if i['n']=='Unbroken' and not (i['fl']&1 and not i['fl']&4): t=i['t']; out.append('%s %s %.2f %.2f %.2f'%(m,i['m'],t[9]*100,t[11]*100,t[10]*100)); n+=1
    print(m,n)
open(R+'NexusUE/Content/Ds/Data/brkbody.txt','w',newline='\n').write('# tools/brkbody.py: map shape x y z\n'+'\n'.join(sorted(out))+'\n'); print('rows',len(out))
