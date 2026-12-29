import re,glob
R='E:/DemonsSouls/source/nexus_ue/'; T=dict(re.findall(r'^NPC_NAME_(\d+):\w+=(.*)$',open('E:/DemonsSouls/data/text/text/ds/_cmn/npc_name.en-gb.ctxt',encoding='utf-8-sig').read(),re.M))
ids=sorted({int(x) for f in glob.glob(R+'NexusUE/Content/Ds/Data/ev_*.lua') for x in re.findall(r'SetBossGauge\([^,]*,[^,]*,\s*(\d+)\s*\)',open(f,encoding='utf8',errors='replace').read())})
miss=[i for i in ids if str(i) not in T]; open(R+'NexusUE/Content/Ds/Data/bossnames.txt','w',encoding='utf8',newline='\n').write(''.join('%d\t%s\n'%(i,T[str(i)]) for i in ids if str(i) in T)); print(len(ids),'names, missing',miss)
