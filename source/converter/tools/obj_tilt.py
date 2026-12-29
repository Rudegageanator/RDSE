import json,math,re,sys
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
def quat(x,y,z):
    m=[[x[i],y[i],z[i]] for i in range(3)]; t=m[0][0]+m[1][1]+m[2][2]
    if t>0: s=math.sqrt(t+1)*2; q=[(m[2][1]-m[1][2])/s,(m[0][2]-m[2][0])/s,(m[1][0]-m[0][1])/s,s/4]
    else:
        i=max(range(3),key=lambda i:m[i][i]); j,k=(i+1)%3,(i+2)%3; s=math.sqrt(max(0,1+m[i][i]-m[j][j]-m[k][k]))*2; q=[0]*4; q[i]=s/4; q[j]=(m[j][i]+m[i][j])/s; q[k]=(m[k][i]+m[i][k])/s; q[3]=(m[k][j]-m[j][k])/s
    return [round(v,6) for v in q]
R='E:/DemonsSouls/source/nexus_ue/'; P=R+'NexusUE/Content/Ds/Data/ev.json'
OB=json.load(open(R+'export_bol/obj/objects.json',encoding='utf8'))['objects']; J=json.load(open(P,encoding='utf8')); n=0
def start_stones():
    import brk_props as B, os
    for m in('m02_00','m03_01','m04_00','m05_00','m06_00'):
        f='E:/DemonsSouls/data/other/scripts/worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(m,m)
        if not os.path.exists(f): print('LEFT OUT the archstone at the start of',m,': no',f); continue
        T=B.tree(f); T=T if T else []; S=[x for x in T if x.n.split('_')[0] in('o0301','o4005')]
        if not S: print('LEFT OUT the archstone at the start of',m,': not in the list of the map')
        for x in S:
            t,_=B.xform(x); c=next((c for c in x.c if c.cls==0x9fe48589),None); e=c.get(0x936e7e94,0x16774b52) if c else None
            if not t or not e: print('LEFT OUT the archstone at the start of',m,': its place or number cannot be read'); continue
            v=lambda a:(a[0],a[2],a[1]); q=quat(v(t[0:3]),v(t[6:9]),v(t[3:6])); pos=[round(t[9]*100,2),round(t[11]*100,2),round(t[10]*100,2)]; e=int.from_bytes(e,'little',signed=True); e=e if e>0 else 1974; k=0
            for lv,L in J['levels'].items():
                O=L.get('obj',[])
                if not any(o['n']=='o0400' and math.dist(o['pos'],pos)<300 for o in O): continue
                O[:]=[o for o in O if not(o['id']==e and o['n']=='o0301_neutral')]
                if any(o['id']==e for o in O): print('LEFT OUT the archstone at the start of',m,'in',lv,': its number',e,'is taken'); continue
                O.append(dict(id=e,n='o0301_neutral',pos=pos,yaw=round(math.degrees(math.atan2(t[2],t[0])),2),q=q)); k+=1
            print('archstone at the start of',m,e,pos,'in',k,'levels')
start_stones()
for lv,L in J['levels'].items():
    for o in L.get('obj',[]):
        if 'q' in o or o['n'] not in OB: continue
        p=min(OB[o['n']]['placed'],key=lambda x:math.dist(x['ue_pos_cm'],o['pos']),default=None)
        if not p or math.dist(p['ue_pos_cm'],o['pos'])>5: continue
        if math.degrees(math.acos(max(-1,min(1,p['ue_axis_z'][2]))))<0.5: continue
        o['q']=quat(p['ue_axis_x'],p['ue_axis_y'],p['ue_axis_z']); n+=1; print(lv,o['id'],o['n'],o['q'])
open(P,'w',encoding='utf8',newline='').write(json.dumps(J,ensure_ascii=False,separators=(',',':'))); print(n,'objects tilted')
