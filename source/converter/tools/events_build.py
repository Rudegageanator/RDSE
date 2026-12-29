import re,os,json,struct,sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import map_data as M
from leave import thing
D='E:/DemonsSouls/data/'; S=D+'scripts/cp11demonssouls/dvdroot/script/'; OUT='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
LV={'Boletaria':'m02_00_00_00'}
NATIVE='''
function BP_ShowTextEffect(proxy,param,e) proxy:X_Text(e); end
function OnEvent_ArchstoneWarp(proxy,param) proxy:X_Warp(param:GetParam2()); end
function Lua_RequestUnlockTrophy(proxy,id) end
function Lua_MultiDoping(proxy,id) end
function OnCloseAreaName(proxy,param) end
function BP_ApplyPendingQwc(proxy) end
function BP_SetArchstoneAsHomeByCollectingSoul(proxy,i) end
function BP_SetArchstoneAsHomeByTouch(proxy,i) end
'''
def read(f):
    s=open(S+f,'rb').read().decode('cp932','replace').replace('\r',''); s=re.sub(r'--\[\[.*?\]\]','',s,flags=re.S); o=[]
    for l in s.split('\n'):
        q=False; k=0
        while k<len(l):
            if l[k]=='"': q=not q
            if not q and l[k:k+2]=='--': l=l[:k]; break
            k+=1
        l=re.sub(r'(?<![\w.:])print *\((?:[^()"]|"[^"]*"|\((?:[^()"]|"[^"]*")*\))*\) *;?','',l)
        l=re.sub(r'(\w) +("OnEvent_\w+")',r'\1 , \2',l)
        if l.strip(): o.append(re.sub(r'[ \t]+',' ',l.rstrip()))
    return '\n'.join(o)
def funcs(s):
    L=s.split('\n'); F={}; rest=[]; i=0
    while i<len(L):
        m=re.match(r'function +(\w+)',L[i])
        if not m: rest.append(L[i]); i+=1; continue
        j=i; d=0
        while 1:
            t=re.sub(r'"[^"]*"','',L[j]); d+=len(re.findall(r'\b(?:function|if|do|repeat)\b',t))-len(re.findall(r'\b(?:end|until)\b',t)); j+=1
            if d<=0: break
        F[m.group(1)]='\n'.join(L[i:j]); i=j
    return F,'\n'.join(rest)
def script(m):
    own=read(m+'.lua')+'\n'+read(m+'_eventboss.lua'); G,top=funcs(read('global_event.lua')); O,_=funcs(own); N=set(re.findall(r'function (\w+)',NATIVE)); need={}; todo=set(re.findall(r'\w+',own))
    while todo:
        n=todo.pop()
        if n in G and n not in need and n not in O and n not in N: need[n]=G[n]; todo|=set(re.findall(r'\w+',G[n]))
    top='\n'.join(l for l in top.split('\n') if re.match(r' *\w+ *= *[-\w."{} ]+;? *$',l))
    return read('event_define.lua')+'\n'+top+'\n'+'\n'.join(need.values())+'\n'+own+'\n'+NATIVE,sorted(need)
X=lambda v:[round(-v[0]*100,1),round(v[2]*100,1),round(v[1]*100,1)]
def level(f):
    b,o=M.sections(f); nm=lambda e:b[e+struct.unpack_from('<Q',b,e)[0]:].split(b'\0',1)[0].decode('cp932','replace'); P=[]; R=[]; names=[]
    for e in o['PARTS_PARAM_ST']:
        t=struct.unpack_from('<I',b,e+8)[0]; v=struct.unpack_from('<9f',b,e+0x20); o1,o2=struct.unpack_from('<QQ',b,e+0x68); ent=struct.unpack_from('<i',b,e+o1)[0]; names.append((nm(e),ent,t))
        if ent>0 and t==1: P.append(dict(id=ent,n=nm(e)[:5],pos=X(v),rot=[round(x,2) for x in v[3:6]]))
    for e in o['POINT_PARAM_ST']:
        sh=struct.unpack_from('<I',b,e+16)[0]; v=struct.unpack_from('<6f',b,e+20); q=struct.unpack_from('<4Q',b,e+0x30); ent=struct.unpack_from('<i',b,e+q[3])[0]
        if ent>0: R.append(dict(id=ent,sh=sh,pos=X(v),yaw=round(v[4],2),dim=[round(x,3) for x in struct.unpack_from('<3f',b,e+q[2])] if sh in(2,3,5) else []))
    return dict(obj=P,reg=R)
def fit(L,PL):
    import math
    d=[]
    for o in L:
        q=min(PL.get(o['n'],[]),key=lambda p:math.dist(p[0],o['pos']),default=None); a=(180-o['rot'][1]) if 0 else o['rot'][1]
        if q and math.dist(q[0],o['pos'])<100: d.append((o['n'],o['id'],o['rot'][1],q[1],round(math.dist(q[0],o['pos'])))); o['pos'],o['yaw']=q[0],q[1]
        else: o['yaw']=None
    off=[((y+r+180)%360-180,(y-r+180)%360-180) for _,_,r,y,_ in d]; print('turn against the old map: sums',sorted({round(a) for a,_ in off}),'differences',sorted({round(b) for _,b in off}))
    for o in L:
        if o['yaw'] is None: o['yaw']=round(((o['rot'][1]+180)+180)%360-180,2) if 0 else o['rot'][1]
        o.pop('rot')
    print('placed exactly',len(d),[x for x in d if x[4]>5][:8]); print([x for x in d if x[0] in('o2211','o2221','o2241','o2191','o2700','o2170')]); print('not matched',sorted({(o['n']) for o in L if not any(o['id']==x[1] for x in d)}))
def port():
    import math
    J=json.load(open('E:/DemonsSouls/source/nexus_ue/export_bol/obj/objects.json',encoding='utf8')); O={}; place={}
    yaw=lambda a:round(math.degrees(math.atan2(a[1],a[0])),2)
    for n,o in J['objects'].items():
        e={'marks':{str(m['id']):[*m['ue_pos_cm'],yaw(m['ue_axis_y'])] for m in o['markers'] if m['id']!=200},'boxes':[]}
        for c in o.get('collision',[]):
            b=c.get('bone_local') or c.get('object')
            if c.get('bone') and b: a,z=b['min'],b['max']; e['boxes'].append(dict(bone=c['bone'],mid=[round((z[i]+a[i])*50,1) for i in(0,2,1)],half=[round(max(2,(z[i]-a[i])*50),1) for i in(0,2,1)],quat=[0,0,0,1]))
        O[n]=e; place[n]=[(p['ue_pos_cm'],yaw(p['ue_axis_x'])) for p in o.get('placed',[])]
    for o in J['fog']:
        w,h=o['card_width_height_m']; O[o['name']]={'marks':{str(m['id']):[*m['ue_pos_cm'],yaw(m['ue_axis_y'])] for m in o['markers'] if m['id']!=200},'size':[w*100,20,h*100]}; place[o['name']]=[(p['ue_pos_cm'],yaw(p['ue_axis_x'])) for p in o['placed']]
    return O,place
def core():
    import flver_dmy,struct
    d,_=flver_dmy.load('c5001'); P={i:p for i,_,_,p in d if 1<=i<=38}; b=open(flver_dmy.M+'c5001/c5001.flver','rb').read(); A={}
    for i in range(struct.unpack_from('<I',b,20)[0]):
        o=0x80+64*i; A[struct.unpack_from('<h',b,o+28)[0]]=struct.unpack_from('<3f',b,o+16)+struct.unpack_from('<3f',b,o+32)
    t=lambda v:[round(-float(v[0]),4),round(float(v[2]),4),round(float(v[1]),4)]
    return [[round(-float(P[i][0])*100,1),round(float(P[i][2])*100,1),round(float(P[i][1])*100,1)]+t(A[i][:3])+t(A[i][3:]) for i in range(1,39)]
def lean():
    import os
    f=next(q for q in((os.environ.get('DS_PATCH') or '').rstrip('/')+'/Data/ev.json',OUT+'ev.json') if os.path.exists(q)); J=json.load(open(f,encoding='utf8')); J['core']=core(); assert len(J['core'])==38 and all(len(x)==9 for x in J['core'])
    os.makedirs(OUT,exist_ok=True); json.dump(J,open(OUT+'ev.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); print('places round the Phalanx with their lean: %d'%len(J['core']))
if __name__=='__main__' and __import__('sys').argv[1:2]==['core']: lean(); __import__('sys').exit(0)
if __name__=='__main__':
    import math
    OB,PL=port(); json.dump(OB,open(OUT+'objects.json','w'),separators=(',',':'))
    J={'text':{},'levels':{},'core':[]}; W=''
    with thing('the ring of the Phalanx'): J['core']=core()
    with thing('the words of what one can do'): W=open(D+'text/text/ds/_cmn/action_event_info.en-gb.ctxt',encoding='utf-8-sig').read()
    for l in W.split('\n'):
        m=re.match(r'ACTION_EVENT_INFO_(\d+):[0-9A-F]+=(.*)',l)
        if m: J['text'][m.group(1)]=m.group(2).replace('\\n','\n')
    for k,f in LV.items():
        with thing(k):
         s,need=script(f); open(OUT+'ev_%s.lua'%k,'w',encoding='utf8',newline='\n').write(s); J['levels'][k]=level(f); fit(J['levels'][k]['obj'],PL); print(k,len(s.split('\n')),'lines; shared functions',len(need),need)
         defined=set(re.findall(r'function +(\w+)',s)); called=set(re.findall(r'(?<![\w.:])(\w+) *\(',s))-{'function','if','and','or','not','while','return','elseif','for'}; print(' called but missing:',sorted(called-defined)); h=set(re.findall(r'"(\w+)"',s)); print(' named but missing:',sorted(x for x in h if re.match('OnEvent|Check|Boss',x) and x not in defined))
         print(' objects',len(J['levels'][k]['obj']),'regions',len(J['levels'][k]['reg']),' leftovers with print:',len(re.findall(r'\bprint\b',s)), 'not ascii:',sum(ord(c)>127 for c in s))
         print(' api',len(set(re.findall(r'proxy *: *(\w+)',s))),sorted(set(re.findall(r'proxy *: *(\w+)',s))))
    json.dump(J,open(OUT+'ev.json','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False)
