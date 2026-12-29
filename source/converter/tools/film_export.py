import sys,os,re,json,glob,struct,ctypes,wave; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cgpr, char_anim as A, char_skel as K
D='E:/DemonsSouls/data/'; R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_bol/film/'; AN=D+'animations/'
FILMS={20001:'scn020001_phalanxdooropen',20000:'scn020000_boletarianpalaceintro'}
MODEL={'c0000':('characters/c0000_main','master','/Game/Ds/knight/char_moves',None),
 'c5000':('characters/c5000_phalanxhoplite','jyoubu','/Game/Ds/c5000/c5000_moves',None),
 'c2000':('characters/c2000_dregling','master','/Game/Ds/c2000/c2000_moves',None),
 'c2010':('characters/c2010_boletariasoldier','master','/Game/Ds/c2010/c2010_moves',None),
 'c5130':('characters/c5130_reddragon','master','/Game/Ds/c5130/c5130_moves',None),
 'o2211':('props/lever/o2211_lever_gate','o2211','/Game/Ds/obj/o2211',1000),'o2221':('props/arch/doors/o2221_gate_giant','o2221','/Game/Ds/obj/o2221',1001),
 'o2160':('props/lever/o2160_wheel_mechanism_01','o2160','/Game/Ds/obj/o2160',1140),'o2010':('props/ironworks/o2010_fancy_spear_01','master','/Game/Ds/obj/o2010',None)}
CAM='viewangle timescale bpDofOverrideEnable bpDofNearAmount bpDofNearStart bpDofNearRange bpDofFarAmount bpDofFarStart bpDofFarRange'.split()
f32=lambda b,o=0:struct.unpack_from('<f',b,o)[0]
def ue(p): p=np.asarray(p,float); return p[...,[0,2,1]]*100
def r(v,n=3): return np.round(np.asarray(v,float),n).tolist()
def fields(b):
    t=b[:4].hex(); z,o=cgpr.varint(b,4); e=o+z; n=struct.unpack_from('<H',b,o)[0]; o+=2; F={}
    for _ in range(n): h=b[o:o+4].hex(); s,o=cgpr.varint(b,o+4); F[h]=b[o:o+s]; o+=s
    assert o==e,'event record'; return t,F,b[e:]
def string(v): n,o=cgpr.varint(v,0); return v[o:o+n].decode()
def guids(b,tag): tag=bytes.fromhex(tag); return [b[m.start()+4:m.start()+20] for m in re.finditer(re.escape(tag),b)]
def caws(n):
    b=open(glob.glob(D+'other/cinematics/%s/animation/_cmn/*.caws'%n)[0],'rb').read(); L,o=cgpr.varint(b,0); b=b[o+L:]; c,e,k=cgpr.comps(b); C=[(h,b[p:p+z]) for h,p,z in c]; t=b[e:]
    n=struct.unpack_from('<I',t,20)[0]; o=24; N=[]
    for _ in range(n):
        m=struct.unpack_from('<I',t,o+21)[0]; o+=25; q=[]
        for _ in range(m): q.append((t[o:o+16],struct.unpack_from('<I',t,o+16)[0])); o+=20
        N.append(q)
    assert t[o:o+4]==b'PSWA'; return C,N
def vec(b,h):
    i=b.find(bytes.fromhex(h)); return r(struct.unpack_from('<3f',b,i+16),4) if i>=0 and b[i+4]==0x17 else None
def payload(b):
    o={}; g=[x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:cprt|cgpr|cmdl|cesm)',b)]
    if g: o['effect']=g[0].split('/')[-1]; o['file']='effects/'+g[0][2:].replace('/****/','/_cmn/') if g[0].endswith('.cprt') else g[0]
    i=b.find(bytes.fromhex('f4ea7e49'))
    if i>=0: s=string(b[i+5:]); o['bone']=s or None
    for k,h in(('offset','f7d9ae0f'),('turn_deg','24cc5387'),('scale','82977ad1')):
        v=vec(b,h)
        if v: o[k]=v
    return o
def events(n,shots):
    C,N=caws(n); by={g:i for q in N for g,i in q}; kind={}
    for q in N:
        if len(q)>1: kind[q[0][0]]=[i for _,i in q]
    E=[]
    for q in N:
        b=C[q[0][1]][1]
        if b[:4].hex()!='94f3662a': continue
        _,F,rest=fields(b); name=string(F['0673e00f']) if '0673e00f' in F else ''; clip=[fields(C[by[g]][1])[1] for g in guids(rest,'bd96a5a8')]; assert len(clip)==1; clip=string(clip[0]['0673e00f'])
        for g in guids(rest,'bdb6a3ab'):
            T=[c for c in (next(x for x in N if x[0][0]==g) if any(x[0][0]==g for x in N) else [(g,by[g])])]; d=C[T[0][1]][1]; _,F,tl=fields(d); s=f32(F['04e4e4df']) if '04e4e4df' in F else 0.; u=f32(F['2d49c7d4']) if '2d49c7d4' in F else 1.
            kg=guids(d,'d71b3a34')[0]; ks=next((x for x in N if any(y[0]==kg for y in x)),None); ci=[i for _,i in ks] if ks else []
            e=dict(name=name,clip=clip,start=max(0,round(s,4)),seconds=round(u,4)); p=b''
            for i in ci:
                h,x=C[i]; t,F,_=fields(x)
                if t in('7e885b05','f82bbca4') and '1cb7c72f' in F: e['kind']=string(F['1cb7c72f'])
                elif t=='fc024f0d': e['legacy_sound']=struct.unpack('<i',F['006c40d0'])[0]; e['at']=string(F['c105acc9'])
                elif t=='97f9b879': e['legacy_effect']=struct.unpack('<i',F['b1e2809f'])[0]; e['at']=string(F['c105acc9'])
                elif t in('2a274b60','fadc5085','f43a002c','8fd655dc','01c58488'): v=[struct.unpack('<i',q)[0] for q in F.values() if len(q)==4]; e['ids']=v[:2]; e.update({'at':string(F['c105acc9'])} if 'c105acc9' in F else {})
                elif t=='2c146841': e['broadcast']=string(F['a6f8707f'])
                elif '73c2051a' in F: e['words']=struct.unpack('<i',F['73c2051a'])[0]
                p+=x
            e.update({k:v for k,v in payload(p).items() if k not in e}); vo=re.search(rb'vo_[a-z0-9_]+?(?=j)',p)
            if vo: e['sound']=vo[0].decode()
            sh=next(x for x in shots if clip.startswith('a%04d'%x['shot'])); e['shot']=sh['shot']; e['time']=round(sh['start']+e['start'],4); e['cut_off']=e['start']>=sh['length']-1e-3; e['seconds_in_shot']=0 if e['cut_off'] else round(min(e['seconds'],sh['length']-e['start']),4); E.append(e)
    return sorted(E,key=lambda e:(e['time'],e['name']))
def subtitles(E):
    o=[]
    for e in E:
        if 'words' not in e or e['cut_off']: continue
        if o and o[-1][2]==e['words'] and e['time']-o[-1][0]-o[-1][1]<.1: o[-1][1]=round(e['time']+e['seconds_in_shot']-o[-1][0],4)
        else: o.append([e['time'],e['seconds_in_shot'],e['words']])
    return o
def camera(f):
    a=A.load(f); st=int(round(a['fps']/30)); p=ue(a['trans'][:,0]); M=K.qmat(a['quat'][:,0]/np.linalg.norm(a['quat'][:,0],axis=1)[:,None]); fw=-M[:,:,2][:,[0,2,1]]; up=M[:,:,1][:,[0,2,1]]; F=a['floats']; n=a['n']; ix=sorted(set(range(0,n,st))|{n-1})
    return dict(length=round((n-1)/a['fps'],4),source_fps=round(a['fps'],3),cam=[r([i/a['fps'],*p[i]],4)+r([*fw[i],*up[i]],6)+r(F[i,:1],4)+r(F[i,[3,4,5,6,7,8]],3) for i in ix],dof=bool(F[0,2]>0),timescale=r(F[:,1].max()))
SK={}
def skeleton(m):
    import char_export as X, enemy_export as EX
    if m not in SK:
        k=K.load(glob.glob(AN+MODEL[m][0]+'/_cmn/*.cskl')[0]); ib=np.zeros((k['n'],4,4)); ib[:,:3]=k['ibm']; ib[:,3,3]=1
        if m=='c0000': X.SK=k; X.N=k['name']; X.PAR=k['parent']; keep=X.keepset([X.parts(X.KNIGHT),X.parts(X.BODY)])
        elif m[0]=='c': J=json.load(open(R+'export_bol/enemy/%s/parts.json'%m))['bones']; keep=[k['name'].index(b) for b in J]
        else: keep=list(range(k['n']))
        SK[m]=(k,ib,keep)
    k,ib,keep=SK[m]; X.SK=k; X.N=k['name']; X.PAR=k['parent']; X.IB=ib; return EX,k,keep
def actor(f,film,sh):
    n=os.path.basename(f)[:-5]; shot,m,*q=n.split('_'); shot=int(shot[1:]); i=int(re.match(r'\d+',q[0])[0]) if q else 0; a=A.load(f)
    if m not in MODEL:
        return dict(name=m+'_'+q[0],model=m,shot=shot,source=f,point=True,pos=r(ue(a['trans'][0,0]),2),pos_end=r(ue(a['trans'][-1,0]),2))
    EX,k,keep=skeleton(m); assert a['quat'].shape[1]==k['n']; _,body,game,obj=MODEL[m]; W=K.world(K.mats(a['scale'],a['quat'],a['trans']),k['parent']); b=k['name'].index(body); P=W[:,b,:3,3]; far=np.linalg.norm(P-P[0],axis=1).max(); move=m in('c5130','c2000','c2010') or m=='o2010'
    at=P if move else np.repeat(P[:1],a['n'],0); t=a['trans'].copy(); qq=a['quat'].copy(); s=a['scale'].copy(); root=0; assert k['parent'][0]==-1 and all(k['parent'][q]>=0 for q in keep if q),n
    Rr=K.qmat(qq[:,root]); rt=t[:,root].copy()
    for c in range(k['n']):
        if k['parent'][c]==root: t[:,c]=np.einsum('fij,fj->fi',Rr,t[:,c]*s[:,root])+rt-at; qq[:,c]=A.qmul(qq[:,root],qq[:,c]); s[:,c]=s[:,c]*s[:,root]
    for c in range(1,k['n']):
        if k['parent'][c]<0: t[:,c]-=at
    t[:,root]=0; qq[:,root]=[0,0,0,1]; s[:,root]=1
    V=K.world(K.mats(s,qq,t),k['parent']); err=abs(V[:,1:,:3,3]+at[:,None]-W[:,1:,:3,3]).max(); assert err<2e-3 and (root==0),(n,err)
    key='film%d_%s_%04d_a%02d_%04d'%(film,m,i,90+film%10,shot//10*1000+i); d=OUT+'anim/'+m+'/'; os.makedirs(d,exist_ok=True); EX.build_anim(d+key+'.glb',keep,key,dict(a,trans=t,quat=qq,scale=s))
    o=dict(name='%s_%04d'%(m,i),model=m,shot=shot,asset='/Game/Ds/film/%s/%s'%(m,key),clip='film/anim/%s/%s.glb'%(m,key),clip_key=(90+film%10)*10000+shot//10*1000+i,source=f,skeleton_folder=game,start=sh['start'],length=sh['length'],clip_seconds=round((a['n']-1)/a['fps'],4),pos=r(ue(at[0]),2),rot=[0,0,0],scale=1)
    if obj: o['replaces_object']=obj
    if move: o['path']=[r([j/a['fps'],*ue(at[j])],3) for j in range(a['n'])]
    o['moves_cm']=round(float(far*100),1); return o
def lights(film):
    import bol_convert,obj_export as O
    b=open(D+'other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr','rb').read(); c,E,_=cgpr.entities(b); out=[]; nm='scn%06d'%film
    cur=None
    for i,(n,fl,ix,par) in enumerate(E):
        if par<0 and not n.startswith(('cut_a','lighting_')): cur=n
        s=[]; k=par
        while k>=0: s.append(E[k][0]); k=E[k][3]
        g=[x for x in s if x.startswith('cut_a')]
        if cur==nm and g and re.match(r'(?i)spot|point|plane|shadow',n):
            q=b''.join(b[c[j][1]:c[j][1]+c[j][2]] for j in ix); t=O.tr(q); V=lambda a:[a[0],a[2],a[1]]
            if not t: continue
            o=dict(shot=int(re.search(r'a(\d{4})',g[0])[1]),name=n,pos=r(ue(t[9:12]),2),axis_x=r(V(t[0:3]),5),axis_y=r(V(t[6:9]),5),axis_z=r(V(t[3:6]),5))
            for k,h in(('colour','f83cb4e5'),('intensity','4a3284f8'),('range_m','d311813a'),('radius_m','d6ab3c0b')):
                try:
                    v=bol_convert.val(q,h)
                    if v is not None: o[k]=v
                except Exception: pass
            m=[x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:cmdl|ctxr)',q) if b'debug' not in x]
            if m: o['files']=m
            out.append(o)
    return out
def attach(film):
    import obj_export as O
    b=open(D+'other/scripts/worlds/m02/_cmn/m02_everywhere.cgpr','rb').read(); c,E,_=cgpr.entities(b); o={}
    for n,fl,ix,par in E:
        if re.match('VFX_attach|FXNode_',n) and film==20001:
            q=b''.join(b[c[j][1]:c[j][1]+c[j][2]] for j in ix); t=O.tr(q); g=[x.decode() for x in re.findall(rb'o\d{4}(?:_\d{4})?(?=[^ -~]|\})',q)]
            o[n]=dict(actor=E[par][0] if par>=0 else None,bone=g[0] if g else None,offset=r(t[9:12],4) if t else None)
    return o
def sound(f,w):
    import talk_build as T
    if T.chunks(open(f,'rb').read())[b'fmt '][2]!=16: return T.at9(f,w)
    ck=T.chunks(open(f,'rb').read()); tot,_,dl=struct.unpack('<3I',ck[b'fact'][:12]); d=ck[b'data']; blk=struct.unpack_from('<H',ck[b'fmt '],12)[0]; L=T._L; u=ctypes.c_int(); cfg=struct.pack('>I',0xFE<<24|7<<20|1535<<5|2<<3); H=[ctypes.c_void_p(L.Atrac9GetHandle()) for _ in range(16)]; assert all(L.Atrac9InitDecoder(h,cfg)==0 for h in H)
    pcm=(ctypes.c_short*256)(); out=[[],[]]
    for s in range(0,len(d)-blk+1,blk):
        p=s; used=[0]*16
        for k in range(4):
            for c,h in enumerate(H):
                assert L.Atrac9Decode(h,d[p:s+blk]+b'\0'*16,pcm,ctypes.byref(u))==0,(f,s,k,c); used[c]+=u.value; p+=u.value
                if k==3: p+=blk//16-used[c]
                if c<2: out[c].append(np.frombuffer(pcm,np.int16).astype(float))
        assert p==s+blk
    for h in H: L.Atrac9ReleaseHandle(h)
    a,y=[np.concatenate(x)[dl:dl+tot] for x in out]; st=np.stack([a+y,a-y],1)*.5; assert len(st)==tot
    with wave.open(w,'wb') as q: q.setnchannels(2); q.setsampwidth(2); q.setframerate(48000); q.writeframes(np.clip(np.round(st),-32768,32767).astype('<i2').tobytes())
    return round(tot/48000,3)
def film(i):
    n=FILMS[i]; S=AN+'cinematics/%s/animation/_cmn/'%n; F=sorted(glob.glob(S+'*.cani')); shots=[]; t=0.
    for f in [f for f in F if f.endswith('_camera.cani')]: c=camera(f); shots.append(dict(shot=int(os.path.basename(f)[1:5]),start=round(t,4),source=f,**c)); t+=c['length']
    AC=[actor(f,i,next(s for s in shots if s['shot']==int(os.path.basename(f)[1:5]))) for f in F if not f.endswith('_camera.cani')]; E=events(n,shots); os.makedirs(OUT+'sound',exist_ok=True); SD=[]
    for x,vol in(('3oa',1),('lfe',1)):
        f=D+'sound/sound/streams/05_cutscene_sfx/%s_%s_sfx.at9'%(n,x); w='film/sound/scn%06d_%s.wav'%(i,x); SD.append(dict(name='scn%06d_sfx'%i,part=x,time=0,seconds=sound(f,R+'export_bol/'+w),wav=w,source=f))
    SD+=[dict(name=e['sound'],part='voice',time=e['time'],bank='sound/sound/banks/cutscene_vo/en/cutscene_vo.bnk') for e in E if 'sound' in e]
    fx=[e for e in E if 'effect' in e or 'legacy_effect' in e]; fd=[dict(kind='in' if 'In' in e['kind'] else 'out',time=e['time'],seconds=e['seconds'],shot=e['shot'],cut_off=e['cut_off'],colour=[0,0,0]) for e in E if e.get('kind','').startswith('RemoFade')]
    return dict(id=i,name=n,length=round(t,4),shots=shots,actors=AC,sounds=SD,legacy_sounds=[e for e in E if 'legacy_sound' in e],effects=fx,fades=fd,signals=[e for e in E if 'broadcast' in e],draw_settings=[e for e in E if 'ids' in e and 'c5000' not in e['name']],lights=lights(i),attach_points=attach(i),subtitles=subtitles(E))
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); J=dict(note=dict(units='Unreal cm, (x,z,y)*100 of the clip; times in seconds from the start of the film (start: from the start of the shot)',
      cam='[t in shot, x,y,z, forward x,y,z, up x,y,z, VERTICAL field of view in degrees, dof near amount, near start m, near range m, far amount, far start m, far range m]; Unreal wants the horizontal: 2*atan(tan(v/2)*width/height)',
      actors='spawn at pos with no rotation and play the clip from shot start; with path: [t,x,y,z] at 30 Hz, set the actor there every frame. point = only a place for effects. Actors exist only in their shots',
      effects='offset in metres (original axes) and turn in degrees, relative to bone of the actor playing clip; bone empty/none = film space. cut_off = written after the end of the shot, never reached',
      legacy_sounds='sounds of the PS3 version still listed; the remake marks them ignore="1" in cp11_sound_def.cxml, the stream carries everything'),films={})
    if os.path.exists(OUT+'film.json'): J['films']=json.load(open(OUT+'film.json'))['films']
    for i in map(int,sys.argv[1:] or FILMS):
        q=film(i); J['films'][str(i)]=q; print(i,q['length'],'s shots',[(s['shot'],s['start'],s['length'],len(s['cam'])) for s in q['shots']],'actors',len(q['actors']),'effects',len(q['effects']),'lights',len(q['lights']),'sounds',[(s['name'],s.get('seconds'),s['time']) for s in q['sounds']],'fades',[(x['kind'],x['time'],x['seconds'],x['cut_off']) for x in q['fades']],flush=True)
    json.dump(J,open(OUT+'film.json','w')); print(os.path.getsize(OUT+'film.json')>>10,'KB')
