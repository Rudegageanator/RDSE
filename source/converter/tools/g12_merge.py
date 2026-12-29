import json,os,shutil
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'NexusUE/Content/Ds/Data/'; G=R+'export_b12/game/'; O=G+'merged/'; os.makedirs(O,exist_ok=True); J=lambda p:json.load(open(p,encoding='utf8')); N={}
def new(a,b,w):
    n=0
    for k,v in b.items():
        if k in a and a[k] and a[k]!=v: raise SystemExit('CLASH %s %s'%(w,k))
        n+=k not in a or a[k]!=v; a[k]=v
    N[w]=n
def put(o,n): json.dump(o,open(O+n,'w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
g=J(D+'game.json'); a=J(G+'game_add.json')
for k in('npc','atk','moves','nbeh'): new(g[k],a[k],'game.'+k)
m=a['maps']['Boletaria12']; b=g['maps']['Boletaria']; ids=lambda l:{x['ent'] for x in l if x['ent']>0}
for k in m: assert not ids(b[k])&ids(m[k]),k; b[k]+=m[k]; N['game.map.'+k]=len(m[k])
g['maps']['Boletaria12']=m; put(g,'game.json')
e=J(D+'ev.json'); a=J(G+'ev_add.json'); new(e['text'],a['text'],'ev.text'); m=a['levels']['Boletaria12']; e['levels']['Boletaria12']=m
for k in m: assert not {x['id'] for x in e['levels']['Boletaria'][k]}&{x['id'] for x in m[k]}; e['levels']['Boletaria'][k]+=m[k]; N['ev.'+k]=len(m[k])
put(e,'ev.json')
for f in('objects','parts','dmy','film'): x=J(D+f+'.json'); new(x,J(G+f+'_add.json'),f); put(x,f+'.json')
x=J(D+'ppl.json'); new(x['people'],J(G+'ppl_add.json')['people'],'ppl'); put(x,'ppl.json')
x=J(D+'talk.json'); t=J(G+'talk_add.json')
for k in('talks','lines'): new(x[k],t[k],'talk.'+k)
if isinstance(t.get('ui'),dict): new(x['ui'],t['ui'],'talk.ui')
put(x,'talk.json')
p=J(D+'brk_Boletaria.json'); q=J(G+'brk_Boletaria12.json'); nk=len(p['kinds']); np=len(p['places']); ix={m['n']:i for i,m in enumerate(p['models'])}; mp=[]
for m in q['models']:
    if m['n'] not in ix: ix[m['n']]=len(p['models']); p['models'].append(m)
    mp.append(ix[m['n']])
p['kinds']+=q['kinds']; p['places']+=[dict(x,k=x['k']+nk,m=mp[x['m']] if x['m']>=0 else -1,l=[v+np for v in x['l']]) for x in q['places']]; new(p['sounds'],q['sounds'],'brk.sounds'); put(p,'brk_Boletaria.json')
json.dump([[r[0]+np,*r[1:]] for r in J(G+'brk/brk_tag.json')],open(G+'brk/brk_tag_joined.json','w')); N['brk offset']=np
open(O+'ai.lua','w',encoding='utf8',newline='\n').write(open(D+'ai.lua',encoding='utf8').read()+'\n'+open(G+'ai_add.lua',encoding='utf8').read())
open(O+'ev_Boletaria.lua','w',encoding='utf8',newline='\n').write(open(D+'ev_Boletaria.lua',encoding='utf8').read()+'\n'+open(G+'ev_Boletaria12_own.lua',encoding='utf8').read())
shutil.copy(R+'export_b12/nav_Boletaria_joined.bin',O+'nav_Boletaria.bin'); print(N); print({f:os.path.getsize(O+f) for f in sorted(os.listdir(O))})
