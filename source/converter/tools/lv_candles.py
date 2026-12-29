import json,re
B='E:/DemonsSouls/source/nexus_ue/'; D=B+'NexusUE/Content/Ds/Data/'
W={'Boletaria':['m02_02','m02_03'],'Storms':['m03_00','m03_01','m03_02','m03_03'],'Latria':['m04_00','m04_01','m04_02'],'Valley':['m05_00','m05_01','m05_02'],'Stonefang':['m06_00','m06_01','m06_02']}
for w,P in W.items():
    L=[]; off=0
    for p in P:
        for q in json.load(open(B+'export_fx2/placements_lv_%s.json'%p,encoding='utf8')).get('placements',[]):
            if q['fx']!='candle_flame01': continue
            if q['fl']&1 and not q['fl']&4: off+=1; continue
            t=q['t']; L.append('V %.1f %.1f %.1f %g'%(t[9]*100,t[11]*100,t[10]*100,round(sum(q['s'])/3,3)))
    L=list(dict.fromkeys(L)); print(w,len(L),'switched off',off,L[:1])
    if w=='Boletaria':
        s=open(D+'scene_Boletaria.txt',encoding='utf8').read(); s=re.sub(r'# >>> candles 1-3 1-4\n.*?# <<< candles\n','',s,flags=re.S).rstrip('\n')+'\n'; s+='# >>> candles 1-3 1-4\n'+'\n'.join(L)+'\n# <<< candles\n'
    elif L: s='\n'.join(L)+'\n'
    else: continue
    open(D+'scene_%s.txt'%w,'w',encoding='utf8',newline='\n').write(s)
