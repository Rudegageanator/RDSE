import sys,os,json,struct,re,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np; from PIL import Image
import ui_atlas as A, game_data as g
B='E:/DemonsSouls/source/nexus_ue/export_bol/'; D=g.D
def h(s):
    x=0x811c9dc5
    for c in s.upper().encode('latin1','ignore'): x=((x^c)*0x1000193)&0xffffffff
    return x
NM=json.load(open(B+'ui/names_raw.json')); ENT={}; PG={}
for k in A.A:
    P,w,hh=A.pages(A.A[k][1]); PG[k]=P
    for hs,uv,pg in A.ctal(A.A[k][0]): ENT.setdefault(hs,(k,uv,pg,w,hh))
def cut(hs):
    k,uv,pg,w,H=ENT[hs]; x=[v*w for v in uv[0::2]]; y=[v*H for v in uv[1::2]]
    im=PG[k][pg][int(round(min(y))):int(round(max(y))),int(round(min(x))):int(round(max(x)))]
    if abs(x[0]-x[1])<.6:
        if x[0]>x[3]: im=im[:,::-1]
        if y[0]>y[1]: im=im[::-1]
    else:
        im=im.transpose(1,0,2)
        if x[0]>x[1]: im=im[::-1]
        if y[0]>y[3]: im=im[:,::-1]
    return Image.fromarray(im.copy(),'RGBA')
def rows(n):
    b=g.bnd(D+'param/gameparam/gameparamna.parambnd')[n+'.param']; c=struct.unpack_from('<H',b,10)[0]
    return b,[struct.unpack_from('<III',b,0x30+12*i) for i in range(c)]
def key(b,p):
    v=struct.unpack_from('<Q',b,p)[0]; return b[v:b.index(b'\0',v)].decode('latin1') if 0<v<len(b) else ''
if __name__=='__main__':
    for d in('ui/hud','ui/menu','item/icon'): os.makedirs(B+d,exist_ok=True)
    J={}; isH=re.compile(r'HUD|StatBar|Souls?Counter|StatusIcon|StatusMessage|Prompt|AmmoIcon|NetPlayer|Enemy|Crosshair|Cursor|Area|LockOn|TendencyIcon_(?!LG)|Durab|Boss',re.I)
    for hx,n in sorted(NM.items(),key=lambda x:x[1]):
        hs=int(hx,16)
        if hs not in ENT or n.startswith('Tex_InvIcon_'): continue
        im=cut(hs); d='ui/hud/' if isH.search(n) else 'ui/menu/'; f=d+n+'.png'; im.save(B+f); J[n]=dict(file=f,size=im.size)
    json.dump(J,open(B+'ui/ui.json','w'),indent=0); print('named sprites',len(J))
    T=json.load(open(B+'data/text.json',encoding='utf-8')); I={}; miss=[]; saved={}
    mod={os.path.basename(p)[:-5].lower() for p in glob.glob(A.U[:0]+'E:/DemonsSouls/data/models/parts/**/*.cmdl',recursive=True)}; wp={m.group(1):os.path.basename(p) for p in glob.glob('E:/DemonsSouls/data/models/weapons/wp_a_*') for m in [re.match(r'wp_a_(\d{4})_',os.path.basename(p))]}
    L=lambda n:{r['id']:r for r in json.load(open(B+'data/'+n+'.json',encoding='utf-8'))}
    def put(tb,i,name,c,icon):
        for k in filter(None,c):
            x=h('Tex_InvIcon_'+k)
            if x in ENT:
                if x not in saved: im=cut(x); saved[x]=re.sub(r"[^\w\-]",'',k).lower(); im.save(B+'item/icon/'+saved[x]+'.png')
                I.setdefault(tb,{})[str(i)]=dict(name=name,iconId=icon,file='icon/'+saved[x]+'.png'); return
        miss.append((tb,i,name,c[:2]))
    b,R=rows('EquipParamWeapon'); Q=L('EquipParamWeapon')
    for i,o,_ in R: put('weapon',i,T['武器名'].get(str(i)),[key(b,o+176) and 'wp_a_%04d_%s'%(Q[i]['equipModelId'],key(b,o+176)),wp.get('%04d'%Q[i]['equipModelId'],'-')],Q[i]['iconId'])
    b,R=rows('EquipParamProtector'); Q=L('EquipParamProtector')
    for i,o,_ in R:
        q=Q[i]; s='hd' if q['headEquip'] else 'bd' if q['bodyEquip'] else 'am' if q['armEquip'] else 'lg'
        km,kf=key(b,o+144),key(b,o+152); C=lambda c,k:k and '%s_%s_%04d_%s'%(s,c,q['equipModelId'],k)
        own=[] if not(km or kf) else sorted(x for x in mod if re.match('%s_[amf]_%04d_'%(s,q['equipModelId']),x) and x.count('_')==3)
        for sx,l in(('m',[C('m',km),C('a',km),C('f',kf),C('f',km)]+own),('f',[C('f',kf),C('f',km),C('m',km),C('a',km)]+own)): put('armor_'+sx,i,T['防具名'].get(str(i)),l,q['iconId'+sx.upper()])
    for n,tb,t in(('EquipParamGoods','goods','アイテム名'),('EquipParamAccessory','ring','アクセサリ名'),('Magic','magic','魔法名')):
        b,R=rows(n); Q=L(n)
        ks={'goods':64,'ring':64}.get(tb)
        for i,o,_ in R: put(tb,i,T[t].get(str(i)),[key(b,o+ks)] if ks else [key(b,o+48)],Q[i].get('iconId'))
    json.dump(I,open(B+'item/icons.json','w',encoding='utf-8'),ensure_ascii=False,indent=0); print({k:len(v) for k,v in I.items()},'pngs',len(saved),'missing',len(miss)); print(miss[:70])
