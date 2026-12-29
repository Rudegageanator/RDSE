import json,os,shutil,sys
R='E:/DemonsSouls/source/nexus_ue/'; V=R+'export_void/'; C=R+'NexusUE/Content/Ds/'; D=C+'Data/'; CHECK='--check' in sys.argv
J=lambda f:json.load(open(f,encoding='utf8')); N=J(V+'nexus_people.json')
def put(f,o):
    print(f,'changed')
    if CHECK: return
    if not os.path.exists(D+f+'.before_nexus'): shutil.copy2(D+f,D+f+'.before_nexus')
    json.dump(o,open(D+f+'.new','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); os.replace(D+f+'.new',D+f)
P=J(D+'ppl.json'); P['people'].update({k:{a:b for a,b in v.items() if a!='body'} for k,v in N['people'].items()}); put('ppl.json',P)
T=J(D+'talk.json'); clash=[k for k,v in N['talk']['lines'].items() if k in T['lines'] and T['lines'][k]!=v]; assert not clash,clash
for a in('talks','lines'): T[a].update(N['talk'][a])
for k,v in N['talk']['ui'].items(): T['ui'].setdefault(k,v)
put('talk.json',T)
E=J(D+'ev.json'); E['levels']['Nexus']=N['level']; [E['text'].setdefault(k,v) for k,v in N['event_text'].items()]; put('ev.json',E)
F=J(D+'film.json'); F.update(J(V+'wake/film_add.json')); put('film.json',F)
n=0
for s,d in((V+'nexus/ev_Nexus.lua',D),*[(V+'nexus/voice/'+f,C+'voice/') for f in os.listdir(V+'nexus/voice')],*[(V+'wake/sound/'+f,C+'film_snd/') for f in os.listdir(V+'wake/sound')]):
    t=d+os.path.basename(s)
    if os.path.exists(t) and os.path.getsize(t)==os.path.getsize(s) and not t.endswith('.lua'): continue
    n+=1
    if not CHECK: shutil.copy2(s,t)
print('files copied',n); print('FINISHED',len(P['people']),'people',len(T['talks']),'conversations',len(T['lines']),'lines, films',list(F))
