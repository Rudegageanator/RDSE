import sys; R='E:/DemonsSouls/source/nexus_ue/'; s=open(R+'tools/snd_fall.py',encoding='utf8').read(); s=s[s.index('import json'):]
for a,b in(('(1510,1520,1770,1780,6020,6030,6041,6042)','(400,410,420)'),("'a00_%04d'%i","'a14_%04d'%i"),('str(i) in K','str(140000+i) in K'),('K[str(i)]=row','K[str(140000+i)]=row')): assert a in s,a; s=s.replace(a,b)
s=s.replace("json.load(open(R+'NexusUE/Content/Ds/Data/snd.json'","json.load(open(__import__('os').path.dirname(p)+'/snd.json'"); exec(s)

s2=s.replace('(400,410,420)','(400,)').replace('a14_%04d','a16_%04d').replace('140000+i','160000+i'); exec(s2)
