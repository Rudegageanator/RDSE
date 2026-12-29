import json,os,shutil,sys
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; G=R+'export_nexusdeep/game/'; B=R+'out/bak_fight/data_before_nexusdeep/'; os.makedirs(B,exist_ok=True)
L=lambda p:json.load(open(p,encoding='utf-8'))
def save(n,J):
    if not os.path.exists(B+n): shutil.copy(D+n,B+n)
    json.dump(J,open(D+n,'w',encoding='utf-8'),ensure_ascii=False,separators=(',',':'))
for n,a in (('film.json','film_add.json'),('objects.json','objects_add.json')):
    J=L(D+n); A=L(G+a); add=[k for k in A if k not in J]; same=[k for k in A if k in J]
    for k in add: J[k]=A[k]
    save(n,J); print(n,'added',len(add),'already there (kept)',same)
J=L(D+'ev.json'); A=L(G+'ev_add.json'); N=J['levels']['Nexus']
for f in ('obj','reg'):
    have={(x.get('id'),) for x in N.get(f,[])}; new=[x for x in A['levels']['Nexus'][f] if (x.get('id'),) not in have]; N.setdefault(f,[]).extend(new); print('ev.json Nexus',f,'added',len(new),'of',len(A['levels']['Nexus'][f]))
if A.get('text'): print('ev_add text (not merged, look):',str(A['text'])[:300])
save('ev.json',J)
shutil.copy(G+'ev_NexusDeep_own.lua',D+'ev_NexusDeep_own.lua')
for w in ('credits_good_ending.wav','credits_bad_ending.wav'):
    s=G+'film/sound/'+w
    if os.path.exists(s): shutil.copy(s,R+'NexusUE/Content/Ds/snd/'+w)
for f in os.listdir(G+'film/sound'):
    t=R+'NexusUE/Content/Ds/film_snd/'+f
    if f.endswith('.wav') and not os.path.exists(t): shutil.copy(G+'film/sound/'+f,t)
print('ND MERGE DONE')
