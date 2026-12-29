import json,re,os,sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import ui_tree as U
R='E:/DemonsSouls/source/nexus_ue/'; D=R+'export_bol/data/'; X='E:/DemonsSouls/data/text/text/ds/_cmn/%s.en-gb.ctxt'; J=lambda n:json.load(open(D+n+'.json',encoding='utf8'))
def words(n): return {int(a):b.replace('\\n','\n').strip() for a,b in re.findall(r'^%s_(\d+):\w+=(.*)$'%n.upper(),open(X%n,encoding='utf-8-sig').read(),re.M)}
M={r['id']:[x for i in range(1,6) for x in(r['materialId0%d'%i],r['itemNum0%d'%i]) if r['materialId0%d'%i]>0] for r in J('EquipMtrlSetParam')}
o={'w':{},'a':{},'g':{},'s':{},'m':{},'t':[]}
for r in J('EquipParamWeapon'): o['w'][r['id']]=[max(0,r['originEquipWep']),r['basicPrice'],r['fixPrice'],r['durabilityMax'],r['customShopType'],M.get(r['materialSetId'],[])]
for r in J('EquipParamProtector'): o['a'][r['id']]=[r['durabilityMax'],r['fixPrice']]
for r in J('EquipParamGoods'): o['g'][r['id']]=[r['maxQuantity'],r['maxStorageQuantity']]
G=json.load(open(R+'NexusUE/Content/Ds/Data/game.json',encoding='utf8'))['magic']; I,C=words('magic_info'),words('magic_caption')
for r in J('Magic'):
    if str(r['id']) in G: o['s'][r['id']]=[I.get(r['id'],''),C.get(r['id'],''),'magic_'+G[str(r['id'])]['img'],max(0,r['faithForGet'])]
for r in J('ShopLineupParam'):
    if r['mtrlId']>=0 and M.get(r['mtrlId']): o['m'][r['id']]=M[r['mtrlId']]
T,A=words('text_tag'),words('action_event_info'); s=str([U.val(b) for H,h,F in U.load('uiarchstonetravel')[42]['comps'] for _,b in F]); V='E:/DemonsSouls/data/videos/movies/'
for t,a,f in re.findall(r"TEXT_TAG_(\d+).*?ACTION_EVENT_INFO_(\d+).*?([\w\\ \-]+\.bk2)",s):
    f='archstonetravel/1080_gui/'+f.split('\\')[-1]; o['t'].append([{2:0,6:1,4:2,3:3,5:4}[int(t)//100%10],T[int(t)],A[int(a)],f[:-4] if os.path.exists(V+f) else ''])
json.dump(o,open(R+'NexusUE/Content/Ds/Data/pages.json','w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
print({k:len(v) for k,v in o.items()}); print('films missing:',[v[2] for v in o['s'].values() if not os.path.exists(V+'magic/'+v[2]+'.bk2')],[v[1] for v in o['t'] if not v[3]])
