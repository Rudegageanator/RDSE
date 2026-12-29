import sys,os,re,json,math,shutil,subprocess,inspect; T=os.path.dirname(os.path.abspath(__file__))+'/'; sys.path.insert(0,T)
import events_build as B, obj_export as X
R='E:/DemonsSouls/source/nexus_ue/'; O=R+'export_void/tut/'; D=R+'NexusUE/Content/Ds/Data/'; A=set(sys.argv[1:]); J=lambda f:json.load(open(f,encoding='utf8'))
def blocks(t):
    o=[]; i=0
    while 1:
        k=t.find('--[[',i)
        if k<0: return ''.join(o)+t[i:]
        o.append(t[i:k]); d=1; j=k+4
        while d:
            a,b=t.find('[[',j),t.find(']]',j)
            if b<0: raise ValueError('open comment at %d'%k)
            if 0<=a<b: d+=1; j=a+2
            else: d-=1; j=b+2
        i=j
q=inspect.getsource(B.read); z=r"s=re.sub(r'--\[\[.*?\]\]','',s,flags=re.S)"; assert z in q; B.blocks=blocks; exec(q.replace(z,'s=blocks(s)'),B.__dict__)
def script(m):
    s,_=B.script(m); g=B.read('global_event.lua')
    for x in re.finditer(r'(?m)^ *(\w+) *= *\{[^{}]*\n[^{}]*\}',g):
        h=x.group(0).split('\n')[0].rstrip(); assert s.count('\n'+h+'\n')==1,h; s=s.replace('\n'+h+'\n','\n'+re.sub(r'\s+','',x.group(0)).replace(',}','}')+';\n')
    return s
def join(a,b):
    F,_=B.funcs(a); H,top=B.funcs(b); L=set(a.split('\n')); more=[l for l in top.split('\n') if l.strip() and l not in L]; clash=[n for n in H if n in F and re.sub(r'\s','',F[n])!=re.sub(r'\s','',H[n])]
    return a+'\n'+'\n'.join(more)+'\n'+'\n'.join(H[n] for n in H if n not in F)+'\n',clash,more
def reach(s,start):
    F,_=B.funcs(s); todo=list(start); seen=set()
    while todo:
        n=todo.pop()
        if n in seen or n not in F: continue
        seen.add(n); todo+=re.findall(r'\w+',F[n])
    return sorted(set(re.findall(r'proxy *: *(\w+)','\n'.join(F[n] for n in seen)))),seen,sorted({h for n in seen for h in re.findall(r'"((?:OnEvent|Check|Second|Player)\w*)"',F[n])}-set(F))
def quat(x,y,z):
    m=[[x[i],y[i],z[i]] for i in range(3)]; t=m[0][0]+m[1][1]+m[2][2]
    if t>0: s=math.sqrt(t+1)*2; q=[(m[2][1]-m[1][2])/s,(m[0][2]-m[2][0])/s,(m[1][0]-m[0][1])/s,s/4]
    else:
        i=max(range(3),key=lambda i:m[i][i]); j,k=(i+1)%3,(i+2)%3; s=math.sqrt(max(0,1+m[i][i]-m[j][j]-m[k][k]))*2; q=[0]*4; q[i]=s/4; q[j]=(m[j][i]+m[i][j])/s; q[k]=(m[k][i]+m[i][k])/s; q[3]=(m[k][j]-m[j][k])/s
    return [round(v,6) for v in q]
deg=lambda a,b:math.degrees(math.atan2(a,b)); yaw=lambda a:round(deg(a[1],a[0]),2)
def rotator(x,y):
    p,w=deg(x[2],math.hypot(x[0],x[1])),deg(x[1],x[0]); c,s=math.cos(math.radians(w)),math.sin(math.radians(w)); z=[x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]]; return [round(p,3),round(w,3),round(deg(z[0]*-s+z[1]*c,y[0]*-s+y[1]*c),3)]
def axes(r):
    p,w,l=[math.radians(v) for v in r]; sp,cp,sy,cy,sr,cr=math.sin(p),math.cos(p),math.sin(w),math.cos(w),math.sin(l),math.cos(l); return [[cp*cy,cp*sy,sp],[sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp],[-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp]]
PL={}
for m in('m08_00','m08_01','m08_02'):
    for n,par,b in X.ents(X.SCR+'worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(m,m)):
        if par<0 and X.tr(b): PL.setdefault((m,n),X.place(X.tr(b)))
def thing(i,m,n,mesh,full):
    p=PL[m,n]; o=dict(id=i,n=mesh,pos=p['ue_pos_cm'],yaw=yaw(p['ue_axis_x']))
    if full: o['q']=quat(p['ue_axis_x'],p['ue_axis_y'],p['ue_axis_z'])
    return o
def gifts(m):
    import struct, map_data as M; b,S=M.sections(m); P=[]; o=[]
    for e in S['PARTS_PARAM_ST']: q=struct.unpack_from('<Q',b,e)[0]; o1=struct.unpack_from('<Q',b,e+0x68)[0]; P.append((M.nm(b,e,q),struct.unpack_from('<i',b,e+o1)[0]))
    for e in S['EVENT_PARAM_ST']:
        if struct.unpack_from('<QIII',b,e)[2]!=4: continue
        a=struct.unpack_from('<16i',b,e+struct.unpack_from('<QQ',b,e+0x18)[1])
        if 0<=a[2]<len(P): o.append((P[a[2]][1],P[a[2]][0],next(x for x in a[4:14:2] if x>0)))
    return sorted(o)
def points(m): return [dict(n='',ent=r['id'],shape=r['sh'],dim=r['dim'] or [0,0,0],pos=r['pos'],yaw=round((r['yaw']-90+180)%360-180,2)) for r in B.level(m)['reg']]
def make():
    os.makedirs(O,exist_ok=True); s0,s1,s2=[script('m08_0%d_00_00'%i) for i in range(3)]; both,clash,more=join(s0,s1)
    for f,s in(('ev_Tutorial.lua',both),('ev_TutorialDragon.lua',s2)): open(O+f,'w',encoding='utf8',newline='\n').write(s)
    G=J(D+'game.json'); Bo=J(D+'bodies.json'); I=J(O+'idles.json')
    lv=dict(obj=[thing(1042,'m08_00','o0301_0000','o0301_neutral',1),thing(1043,'m08_00','o0400','o0400',1),thing(1271,'m08_01','o8111','o8111',0),thing(1272,'m08_01','o8110_1000','o8110',0),thing(1310,'m08_01','o0301_1000','o0301_neutral',1),thing(1311,'m08_01','o0400_1000','o0400',1)],reg=[],start='Initialize_m08_00_00_00',hall='Initialize_m08_01_00_00')
    drg=dict(obj=[],reg=[],start='Initialize_m08_02_00_00')
    van=PL['m08_01','c1030_0000']; corr={'c1030_0000':dict(pos=van['ue_pos_cm'])}
    T0=Bo['maps']['Tutorial']; at=PL['m08_00','o0502_BP_00']['ue_pos_cm']; pl=next((x for x in T0['place'] if abs(x['pos'][0]-at[0])<1 and abs(x['pos'][1]-at[1])<1),None); ref=next(x for x in T0['treasure'] if x['ent']==14312); have=any(x['ent']==99933 for x in T0['treasure'])
    if pl:
        assert pl['mesh']==ref['mesh']; a=axes(ref['rot']); b=[pl['ax'],pl['ay'],pl['az']]; mv=lambda v:[round(sum(sum(v[i]*a[k][i] for i in range(3))*b[k][j] for k in range(3)),2) for j in range(3)]
        grass=dict(ent=99933,mesh=pl['mesh'],pos=pl['pos'],rot=rotator(pl['ax'],pl['ay']),glow=mv(ref['glow']),use=mv(ref['use']),rar=1,body=1); err=max(abs(u-v) for r,s in zip(axes(grass['rot']),b) for u,v in zip(r,s)); assert err<2e-3,err
    else: grass=next(x for x in T0['treasure'] if x['ent']==99933)
    lot={r['id']:r for r in J(R+'export_bol/data/ItemLotParam.json')}
    def lots(n):
        r=lot[n]; o=[[4,r['lotItemId0%d'%k],r.get('lotItemNum0%d'%k) or 1,r['lotItemBasePoint0%d'%k]] for k in range(1,9) if r.get('lotItemId0%d'%k,0)>0]; o=[[*x[:3],100] for x in o] if len(o)==1 else o; return o
    try: L9=lots(99933)
    except KeyError: L9=None
    dr=PL['m08_02','c6050_0000']; bodies=gifts('m08_02_00_00')
    dm=dict(enemies=[dict(n='c6050_0000',npc=605000,chara=-1,talk=0,ent=599,pos=dr['ue_pos_cm'],yaw=yaw(dr['ue_axis_x'])-90)],treasure=[dict(part=n,pos=PL['m08_02',n]['ue_pos_cm'],yaw=yaw(PL['m08_02',n]['ue_axis_x']),lots=[l],ent=e) for e,n,l in bodies],points=points('m08_02_00_00'))
    out=dict(levels=dict(Tutorial=lv,TutorialDragon=drg),enemy_corrections=corr,stay=I['stand'],grass=grass,grass_lot=L9,dragon_map=dm,objects={'o8110':dict(marks={},size=[420,20,420]),'o8111':dict(marks={},size=[240,20,300])}
   )
    json.dump(out,open(O+'tut_data.json','w',encoding='utf8'),ensure_ascii=False,indent=1); return both,s2,clash,more,out
def check(both,s2,clash,more,o):
    cp=''.join(open(R+'NexusUE/Source/NexusUE/'+f,encoding='utf8').read() for f in('DsEventVerbs.cpp','DsEvents.cpp')); md=R+'out/tut_join.md'; new=open(md,encoding='utf8').read() if os.path.exists(md) else ''
    F,_=B.funcs(both); print('names both scripts have with another meaning:',clash,'| lines taken over from m08_01 outside functions:',len(more)); assert set(clash)<={'ConnectPartyEvent','BossInit'},clash
    for f,s,st in(('ev_Tutorial.lua',both,['Initialize_m08_00_00_00']),('ev_Tutorial.lua hall',both,['Initialize_m08_01_00_00']),('ev_TutorialDragon.lua',s2,['Initialize_m08_02_00_00'])):
        v,seen,lost=reach(s,st); has=lambda t,x:re.search(r'TEXT\("%s"\)|VERB\("%s"\)'%(x,x),t); print(f,'functions',len(seen),'commands',len(v),'| not in the port now:',[x for x in v if not has(cp,x)],'| not in out/tut_join.md either:',[x for x in v if not has(cp,x) and not has(new,x)],'| handlers without a body:',lost)
    for f in('ev_Tutorial.lua','ev_TutorialDragon.lua'): r=subprocess.run([sys.executable,T+'luacheck.py',O+f],capture_output=True,text=True,encoding='utf8'); print('syntax',f,(r.stdout+r.stderr).strip() or 'good')
    G=J(D+'game.json'); P={p['ent']:p for p in G['maps']['Tutorial']['points']}; need={int(x) for x in re.findall(r'OnRegionJustIn\( *\d+ *, *10000 *, *(\d+)',both)}|{2290,2280,2292,2050,2051,2052}; print('regions the script asks for',len(need),'missing',sorted(need-set(P)),'| creatures missing',[i for i in(120,121,122,123,300) if not any(e['ent']==i for e in G['maps']['Tutorial']['enemies'])])
    bad=[p for p in points('m08_00_00_00')+points('m08_01_00_00') if p['ent'] in P and (math.dist(P[p['ent']]['pos'],p['pos'])>1 or abs((P[p['ent']]['yaw']-p['yaw']+180)%360-180)>.1)]; print('region places against the original map files, different:',len(bad))
    TX=J(D+'ev.json')['text']; print('prompts',{k:TX.get(k) for k in('10010180','10010403')}); E={e['n'] for e in G['maps']['Tutorial']['enemies']}; st=o['stay']['Tutorial']; print('waiting moves',len(st),'not a placement of the port:',sorted(set(st)-E),'| grass',o['grass'],o['grass_lot'])
def put(f,v):
    print(f,'changed'); t=D+f
    if not os.path.exists(t+'.before_tut'): shutil.copy2(t,t+'.before_tut')
    json.dump(v,open(t+'.new','w',encoding='utf8'),separators=(',',':'),ensure_ascii=False); os.replace(t+'.new',t)
def into(o):
    E=J(D+'ev.json'); E['levels'].update(o['levels']); put('ev.json',E)
    G=J(D+'game.json'); M=G['maps']; n=0
    for e in M['Tutorial']['enemies']:
        if e['n'] in o['enemy_corrections']: e.update(o['enemy_corrections'][e['n']])
    for m in['Tutorial']+(['Boletaria'] if '--11' in A else []):
        for e in M[m]['enemies']:
            if e['n'] in o['stay'][m]: e['stay']=o['stay'][m][e['n']]; n+=1
    if o['grass_lot']:
        G['lots']['99933']=o['grass_lot']; t=M['Tutorial']['treasure']; t[:]=[x for x in t if x['ent']!=99933]+[dict(part='o0502_BP_00',pos=o['grass']['pos'],yaw=o['grass']['rot'][1],lots=[99933],ent=99933)]
    M['TutorialDragon']={**o['dragon_map'],'enemies':[]}
    put('game.json',G); print('waiting moves given to',n)
    B_=J(D+'bodies.json'); t=B_['maps']['Tutorial']; g=o['grass']; t['place']=[x for x in t['place'] if x['pos']!=g['pos']]; t['treasure']=[x for x in t['treasure'] if x['ent']!=99933]+[g]; B_['rar']['99933']=1; put('bodies.json',B_)
    P=J(D+'parts.json')
    for q in P['c2010']:
        if q['file']=='part_sword_sheath': q['mask']=0
    put('parts.json',P); V=J(D+'objects.json'); V.update(o['objects']); put('objects.json',V)
    for f in('ev_Tutorial.lua','ev_TutorialDragon.lua'): shutil.copy2(O+f,D+f); print(f,'copied')
if __name__=='__main__':
    r=make(); print('made',O)
    if '--check' in A: check(*r)
    if '--join' in A: into(r[4]); print('FINISHED')
