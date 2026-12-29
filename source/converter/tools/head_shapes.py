import sys,os,re,json,glob,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cmsh
from cgpr import varint,entities
D='E:/DemonsSouls/data/'; HD=D+'models/parts/heads/_cmn/'; UE='E:/DemonsSouls/source/nexus_ue/'; O=UE+'export_bol/heads/'
CSKL=D+'animations/characters/c0000_main/_cmn/c0000_main.cskl'; NS=482; NOSHAPE=0x811c9dc5
def fnv(s,h=0x811c9dc5):
    for c in s.encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def U(s): return fnv(s.upper())
def SH(s): return fnv(s.upper(),0x2f3463f2)
def le(x): return int(x,16)
def shape_names():
    b=open(CSKL,'rb').read(); i=b.find(b'\0jaw_open\0')+1; N=[x.decode() for x in b[i:i+40000].split(b'\0')[:NS]]
    if b.find(struct.pack('<%dI'%NS,*[SH(x) for x in N]))<0: raise ValueError('shape names do not match the hash list of the skeleton')
    return N
def shapes(path):
    m=cmsh.read(path); b=open(path,'rb').read(); nv=len(m['pos']); pg=(nv+31)//32
    a=max(b.find(bytes.fromhex('e7adfe6e')+struct.pack('<3I',NS,f,NS*pg)) for f in(0,1))
    if a<0: raise ValueError('no blend shape block in '+path)
    T=np.frombuffer(b,'<u4',NS*pg*2,a+16).reshape(NS,pg,2); e=a+16+NS*pg*8; size=struct.unpack_from('<I',b,e)[0]
    W=np.frombuffer(b,'<u4',size//4,e+4); out=[]; run=0
    for s in range(NS):
        V=[];R=[];c3=False
        for p in range(pg):
            off,mask=int(T[s,p,0]),int(T[s,p,1])
            if not mask: continue
            st=3 if off>>31 else 2; c3|=st==3; off&=0x7fffffff; bits=[k for k in range(32) if mask>>k&1]
            if off!=run: raise ValueError('stream offset shape %d page %d'%(s,p))
            run+=st*len(bits); r=W[off:off+st*len(bits)].reshape(-1,st)
            V+=[p*32+k for k in bits]; R.append(r if st==3 else np.c_[r,np.full(len(r),0x7f7f7f7f,'<u4')])
        if not V: out.append((np.zeros(0,'<i4'),np.zeros((0,3),'<f4'),np.zeros((0,3),'<f4'),None)); continue
        R=np.concatenate(R); V=np.array(V,'<i4'); w0,w1,w2=R.T
        if V.max()>=nv: raise ValueError('vertex range')
        sc=np.exp2((w0>>27).astype(float)-15)
        dp=np.stack([(w0>>k&511)/255.*sc-sc for k in(0,9,18)],1); dn=np.stack([(w1>>k&1023)*(2/511.)-2 for k in(0,10,20)],1)
        out.append((V,dp.astype('<f4'),dn.astype('<f4'),((w2[:,None]>>np.array([0,8,16,24],'<u4')&255)/127.-1).astype('<f4') if c3 else None))
    if not 0<=size-run*4<=8: raise ValueError('stream size %d %d'%(run*4,size))
    return m,out
def save_shapes(m,S,N,path):
    n,t,s=cmsh.frame(m['qut']); k=[i for i,x in enumerate(S) if x[3] is not None]
    np.savez_compressed(path,names=np.array(N),hashes=np.array([SH(x) for x in N],'<u4'),start=np.cumsum([0]+[len(x[0]) for x in S]).astype('<i4'),vertex=np.concatenate([x[0] for x in S]),
        dpos=np.concatenate([x[1] for x in S]),dnormal=np.concatenate([x[2] for x in S]),colour_shapes=np.array(k,'<i4'),colour_start=np.cumsum([0]+[len(S[i][0]) for i in k]).astype('<i4'),
        colour=np.concatenate([S[i][3] for i in k]) if k else np.zeros((0,4),'<f4'),base_pos=m['pos'],base_normal=n.astype('<f4'),base_tangent=np.c_[t,-s].astype('<f4'),uv0=m['uv0'],index=m['idx'],
        sub_name=np.array([x[0] for x in m['subs']]),sub_start=np.array([x[1] for x in m['subs']]),sub_count=np.array([x[2] for x in m['subs']]))
PROP={x:fnv(x) for x in '''Name Availability Overlay Blendshape AlbedoMap NormalMap RoughnessMap RoughnessRange SubsurfaceMap SubsurfaceRange SpecularMap SpecularRange AlphaMask ChannelFlags
 AlbedoBlendAlpha AlbedoBlendMode NormalBlendAlpha NormalBlendMode RoughnessBlendAlpha SubsurfaceBlendAlpha SpecularBlendAlpha CorrectiveBlendshapes OriginalBlendshape CorrectiveBlendshape
 BlendshapeAdjustments AdjustmentType CorrectionFactor Rotate Translate Scale Asset EnableOverlay Tint BodyAlbedoMap ArmsAlbedoMap LegsAlbedoMap ParamMap Subsurface
 Forehead Eyes Ears Nose Mouth Jawline Skin Iris Blemishes Scars Tattoos Makeup Hair Sideburns Goatee Mustache Eyebrows Teeth FeatureSliders MalePresets FemalePresets'''.split()}
PROP.update({'OverlayTint':le('91c67f7c'),'AlphaMaskFloat':le('edcea77f'),'IrisUnknownColour':le('3e3c5ae0'),'Id':le('4e6ecf39'),'Age':le('b8f2552f')})
GEN={0xbaffaef2:'male',0xa1876287:'female',0x087c21d2:'both'}
FEAT=['Forehead','Eyes','Ears','Nose','Mouth','Jawline']; ATT=['Hair','Sideburns','Mustache','Goatee','Eyebrows','Teeth']; OVL=['Blemishes','Scars','Tattoos','Makeup']
OPT={U(p+'%02d'%i):p+'%02d'%i for p in 'HEAD_ SKIN_ SCAR_ BLEMISH_ TATTOO_ MAKEUP_ IRIS_ HAIR_ SIDEBURNS_ MUSTACHE_ GOATEE_ EYEBROWS_ TEETH_'.split() for i in range(40)}
SLN='''MOVEEYES_X MOVEEYES_Y MOVEEYES_Z MOVEEARS_X MOVEEARS_Y MOVEEARS_Z MOVEFACE_X MOVEFACE_Y MOVEFACE_Z MOVENOSE_X MOVENOSE_Y MOVENOSE_Z MOVEMOUTH_X MOVEMOUTH_Y MOVEMOUTH_Z NASALBONE CLEFTCHIN
 WEIGHT MOVECHEEKS_X MOVECHEEKS_Y MOVECHEEKS_Z MOVEBROW_X MOVEBROW_Y MOVEBROW_Z MOVEJAW_X MOVEJAW_Y MOVEJAW_Y_NEG MOVEJAW_Z MOVEJAW_Z_NEG'''.split()
OPT.update({U(x):x for x in SLN}); OPT[0x3d6def73]='AGE'
def hx(h): return '%08x'%h
def oname(h): return OPT.get(h,hx(h))
def props(b,p,q):
    n=struct.unpack_from('<H',b,p)[0]; p+=2; r={}
    for _ in range(n): h=struct.unpack_from('<I',b,p)[0]; z,x=varint(b,p+4); r[h]=(x,x+z); p=x+z
    if p!=q: raise ValueError('object')
    return r
def items(b,p,q):
    n=struct.unpack_from('<H',b,p)[0]; o=p+2; r=[]
    for _ in range(n):
        s=o; m=struct.unpack_from('<H',b,o)[0]; o+=2
        for _ in range(m): z,x=varint(b,o+4); o=x+z
        r.append(props(b,s,o))
    if o!=q: raise ValueError('array')
    return r
class G:
    def __init__(g):
        g.b=b=open(D+'other/scripts/cp11/_cmn/cp11global.cgpr','rb').read(); c,en,_=entities(b); g.r=None
        for k in [k for e in en if e[0]=='Global Options' for k in e[2]]:
            _,p,z=c[k]; s,x=varint(b,p+4)
            try: r=props(b,x,x+s)
            except (ValueError,struct.error,IndexError): continue
            if PROP['FeatureSliders'] in r: g.r=r
    def u(g,x): return struct.unpack_from('<I',g.b,x[0])[0]
    def f(g,x): v=[round(v,6) for v in struct.unpack_from('<%df'%((x[1]-x[0])//4),g.b,x[0])]; return v[0] if len(v)==1 else v
    def s(g,x): z,p=varint(g.b,x[0]); return g.b[p:p+z].decode()
    def opt(g,r,i,names):
        P=lambda k,d=r:d.get(PROP[k]); I=props(g.b,*P('Id')); h=g.u(I[PROP['Name']])
        o={'name':oname(h),'hash':hx(h),'index':i,'for':GEN[g.u(I[PROP['Availability']])]}
        def maps(d,o):
            for k in 'AlbedoMap NormalMap RoughnessMap SubsurfaceMap SpecularMap AlphaMask BodyAlbedoMap ArmsAlbedoMap LegsAlbedoMap ParamMap Asset'.split():
                if P(k,d) and g.s(P(k,d)): o[k]=res(g.s(P(k,d)))
        maps(r,o)
        for k in 'Tint Scale Rotate Translate Subsurface IrisUnknownColour'.split():
            if P(k): o[k]=g.f(P(k))
        if P('EnableOverlay'): o['EnableOverlay']=bool(g.b[P('EnableOverlay')[0]])
        if P('Overlay'):
            d=props(g.b,*P('Overlay')); q={}; h=g.u(P('Blendshape',d)); maps(d,q)
            if h!=NOSHAPE: o['blendshape']=names.get(h); o['blendshape_hash']=hx(h)
            for k in 'OverlayTint AlphaMaskFloat AlbedoBlendAlpha NormalBlendAlpha RoughnessRange RoughnessBlendAlpha SubsurfaceRange SubsurfaceBlendAlpha SpecularRange SpecularBlendAlpha'.split(): q[k]=g.f(P(k,d))
            for k in 'AlbedoBlendMode NormalBlendMode'.split(): q[k+'_hash']=hx(g.u(P(k,d)))
            q['ChannelFlags']=g.u(P('ChannelFlags',d))
            if any(k.endswith('Map') or k=='AlphaMask' for k in q) or o.get('EnableOverlay'): o['overlay']=q
            c=[{'instead_of':names.get(g.u(x[PROP['OriginalBlendshape']])),'use':names.get(g.u(x[PROP['CorrectiveBlendshape']]))} for x in items(g.b,*P('CorrectiveBlendshapes',d))]
            if c: o['corrective_blendshapes']=c
            a=[{'shape':names.get(g.u(x[PROP['Blendshape']])),'type':{0x0b3c5683:'add',0xb7802170:'multiply'}[g.u(x[PROP['AdjustmentType']])],'factor':g.f(x[PROP['CorrectionFactor']])} for x in items(g.b,*P('BlendshapeAdjustments',d))]
            if a: o['adjustments']=a
        return o
    def section(g,k,names): return [g.opt(r,i,names) for i,r in enumerate(items(g.b,*g.r[PROP[k]]))]
MISSING=set()
def res(p):
    r={'path':p}; t=p.split('$/',1)[1]; fs=[]
    if p.endswith('.ctxr'): fs=[a+t.replace('****','_ps5')[:-5]+e for a,e in(('textures/','.ctxr'),('textures_dds/','.dds'))]
    else: fs=[('other/' if t.startswith('scripts') else '')+t.replace('****','_cmn')]
    r['files']=[f for f in fs if os.path.exists(D+f)]
    if not r['files']: MISSING.add(p)
    elif p.endswith('.cgpr'):
        m=sorted({x.decode() for x in re.findall(rb'\$/[\w/\*\.]+?\.cmdl',open(D+r['files'][0],'rb').read())}); r['models']=['models/'+x[2:].replace('****','_cmn') for x in m]
        MISSING.update(f for f in r['models'] if not os.path.exists(D+f))
    return r
def ckms(f):
    b=open(f,'rb').read(); o=0; e=b.rfind(b'_SMK'); r={}
    while o<e:
        k,t=struct.unpack_from('<IB',b,o); o+=5; fm={4:'I',8:'i',10:'f',15:'4f'}[t]; v=struct.unpack_from('<'+fm,b,o); o+=struct.calcsize('<'+fm); r[k]=v[0] if len(v)==1 else [round(x,6) for x in v]
    if o!=e: raise ValueError(f)
    return r
ICON={}
def icon(t,i):
    if not ICON:
        for x in json.load(open(UE+'export_bol/ui/atlas_cc.json')):
            for n,_ in x['names']: ICON[int(n,16)]='ui/atlas_cc/'+x['file']
    f=ICON.get(U(t%i)); return {'name':t%i,'file':f} if f else None
IFMT={'Forehead':'Tex_Forehead_Icon_%d','Eyes':'Tex_Eye_Icon_%d','Ears':'Tex_Ears_Icon_%d','Nose':'Tex_Nose_Icon_%d','Mouth':'Tex_Mouth_Icon_%d','Jawline':'Tex_Jawline_Icon_%d','Hair':'Tex_Hair_Icon_%d',
 'Goatee':'Tex_FacialHair_Beard_Icon_%d','Mustache':'Tex_FacialHair_Mustache_Icon_%d','Sideburns':'Tex_FacialHair_Sideburns_Icon_%d','Eyebrows':'Tex_Eyebrow_Icon_%d','Teeth':'Tex_Teeth_Icon_%d',
 'Scars':'Tex_Decal_Scar_%d','Tattoos':'Tex_Decal_Tattoo_%d','Makeup':'Tex_Decal_FacePaint_%d','Iris':'Tex_Eye_Style_Icon_%d'}
def choose(T,sec,x,key,g):
    L=[o for o in T[sec] if o[key]==x]; M=[o for o in L if o['for'] in(g,'both')] or L
    if len(M)!=1: raise ValueError('%s %s %s: %d options'%(sec,x,g,len(M)))
    return M[0]
def presets(T):
    out=[]
    def pick(sec,h,g): return choose(T,sec,hx(h),'hash',g)
    for gi,g in enumerate(('male','female')):
        for n in range(24):
            r=ckms(D+'other/misc/loadouts/heads/_cmn/%s_preset%d.ckms'%(g,n)); seen=set()
            def k(s,d=None): h=U(s); seen.add(h); return r.get(h,d)
            p={'id':'%s_preset%d'%(g,n),'gender':g,'index':n,'icon':icon('Tex_Preset_Icon_%d',gi*24+n),'gender_value':k('Creator_Gender')}
            if p['gender_value']!=(g=='male'): raise ValueError('gender')
            p['voice']=k('Creator_AudioVoice'); p['anim_type']=k('Creator_AnimType'); p['features']={}
            for f in FEAT: o=pick(f,k('Feature_'+f),g); p['features'][f]={'option':o['name'],'index':o['index'],'shape':o.get('blendshape')}
            sl={}
            for i in range(k('FeatureSlider_Count')): h=k('FeatureSlider_%d'%i); sl[oname(h)]=round(k('FeatureSlider_%d_Value'%i),6)
            p['sliders']={x:sl[x] for x in SLN}
            if len(sl)!=29: raise ValueError('sliders')
            p['age']=round(k('Creator_Age'),6)
            s=pick('Skin',k('Creator_Skin'),g); p['skin']={'option':s['name'],'index':s['index'],'tint':k('Creator_Skin_Tint'),'option_tint':s['Tint'],**{a:b for a,b in s.items() if a.endswith('Map')}}
            s=pick('Iris',k('Creator_Iris'),g); p['iris']={'option':s['name'],'index':s['index'],'color1':k('Creator_Iris_Color1'),'color2':k('Creator_Iris_Color2'),**{a:s[a] for a in('ParamMap','NormalMap','Scale','icon')}}
            p['attachments']={}
            for a in ATT:
                h=k('Attachment_'+a); t=k('Attachment_%s_Tint'%a)
                if h is None: continue
                o=pick(a,h,g); p['attachments'][a]={'option':o['name'],'index':o['index'],'tint':t,**{x:o[x] for x in('Asset','EnableOverlay','Translate','Scale','overlay','icon') if x in o}}
            p['decals']=[]
            for a in OVL:
                for i in range(k('SkinOverlay_Group_%s_Count'%a,0)):
                    o=pick(a,k('SkinOverlay_Group_%s_%d'%(a,i)),g); p['decals'].append({'group':a,'option':o['name'],'index':o['index'],'position':o['Translate'],'scale':o['Scale'],'rotation':o['Rotate'],'icon':o['icon'],'overlay':o['overlay']})
            left={hx(h):r[h] for h in r if h not in seen}
            if left: p['unnamed_keys']=left
            p['weights']=weights(p,T); out.append(p)
    return out
def weights(p,T):
    W={}; A=[]; M=[]
    def use(sec,n,v):
        o=choose(T,sec,n,'name',p['gender']); s=o.get('blendshape')
        if v==0: return
        if s: W[s]=W.get(s,0)+v
        for a in o.get('adjustments',[]):
            if a['type']=='add': A.append((a['shape'],a['factor']*v))
            else: M.append((a['shape'],1+v*(a['factor']-1)))
    for f in FEAT: use(f,p['features'][f]['option'],1.0)
    for s,v in p['sliders'].items(): use('FeatureSliders',s,v)
    use('Age','AGE',p['age'])
    for s,v in A: W[s]=W.get(s,0)+v
    for s,v in M:
        if s in W: W[s]*=v
    return {k:round(v,6) for k,v in W.items() if abs(v)>1e-7}
def bake(m,S,ix,W):
    p=m['pos'].astype(float).copy(); n,t,s=cmsh.frame(m['qut']); n=n.copy()
    for k,w in W.items(): v,dp,dn,_=S[ix[k]]; w=min(max(w,-2),2-1/16384); p[v]+=w*dp; n[v]+=w*dn
    n/=np.linalg.norm(n,axis=1)[:,None]; t=t-n*(n*t).sum(1)[:,None]; t/=np.linalg.norm(t,axis=1)[:,None]
    return p.astype('<f4'),n.astype('<f4'),np.c_[t,-s].astype('<f4')
def rig(stem):
    import char_export as X
    P=X.parts(['parts/heads/_cmn/%s.cmsh'%stem]); return X,P,X.keepset([P])
def glb(path,RG,geo,uv,morph=()):
    X,P,keep=RG; g=X.GLB(); nodes,jx=X.skel_nodes(keep); _,m,sl,bad=P[0]; pos,nrm,tan=geo
    j=np.vectorize(lambda b:jx.get(b,0))(np.where(m['bw']>0,m['bi'],0)).astype('<u2'); j[m['bw']==0]=0
    at={'POSITION':g.add(pos,5126,'VEC3',34962,True),'NORMAL':g.add(nrm,5126,'VEC3',34962),'TANGENT':g.add(tan,5126,'VEC4',34962),'TEXCOORD_0':g.add(uv.astype('<f4'),5126,'VEC2',34962),
        'JOINTS_0':g.add(j,5123,'VEC4',34962),'WEIGHTS_0':g.add((m['bw']/255.).astype('<f4'),5126,'VEC4',34962)}
    tg=[{'POSITION':g.add(a,5126,'VEC3',34962,True),'NORMAL':g.add(b,5126,'VEC3',34962)} for _,a,b in morph]; pr=[];mt=[]
    for nm,a,c,_ in m['subs']:
        tri=m['idx'][a:a+c].reshape(-1,3); tri=tri[~bad[tri].any(1)]
        if len(tri): mt.append(X.mname(sl[nm])); pr.append({'attributes':at,'indices':g.add(tri.reshape(-1).astype('<u4'),5125,'SCALAR',34963),'material':len(mt)-1,**({'targets':tg} if tg else {})})
    nm=os.path.basename(path)[:-4]; me={'name':nm,'primitives':pr}
    if tg: me['weights']=[0.]*len(tg); me['extras']={'targetNames':[x[0] for x in morph]}
    nodes.append({'name':nm,'mesh':0,'skin':0}); g.save({'scenes':[{'nodes':[0,len(nodes)-1]}],'nodes':nodes,'meshes':[me],'materials':[{'name':x} for x in mt],'skins':[X.skin(g,keep)]},path)
def nz(a): return a/np.linalg.norm(a,axis=-1,keepdims=True)
def follicles(path,m):
    b=open(path,'rb').read(); nv=len(m['pos']); a=b.find(bytes.fromhex('e7adfe6e')+struct.pack('<3I',NS,1,NS*((nv+31)//32))); e=a+16+NS*((nv+31)//32)*8
    e+=struct.unpack_from('<I',b,e)[0]+4; n,z=struct.unpack_from('<2I',b,e)
    if z!=n*232: raise ValueError('follicle block')
    R=np.frombuffer(b,'<f4',n*58,e+8).reshape(n,58).astype(float); I=np.frombuffer(b,'<u4',n*58,e+8).reshape(n,58)
    q=dict(joint=I[:,55].astype(int),tri=m['idx'][I[:,56].astype(int)[:,None]+np.arange(3)].astype(int),u=R[:,52],v=R[:,53],local=R[:,:12].reshape(-1,3,4),bind=R[:,12:24].reshape(-1,3,4))
    f=surface(q,m['pos'],cmsh.frame(m['qut'])[0],cmsh.frame(m['qut'])[1]); x=np.abs((f@h4(q['local']))[:,:3,3]-q['bind'][:,:,3]).max()
    if x>1e-3: raise ValueError('follicle check %g'%x)
    q['rest']=f; return q
def h4(a): o=np.tile(np.eye(4),(len(a),1,1)); o[:,:3]=a; return o
def surface(q,pos,nrm,tan):
    w=np.c_[1-q['u']-q['v'],q['u'],q['v']][:,:,None]; g=lambda a:(np.asarray(a,float)[q['tri']]*w).sum(1); n,t=nz(g(nrm)),g(tan); t=nz(t-n*(n*t).sum(1)[:,None]); o=np.tile(np.eye(4),(len(n),1,1))
    o[:,:3,0]=np.cross(n,t); o[:,:3,1]=n; o[:,:3,2]=t; o[:,:3,3]=g(pos); return o
def ride(q,geo):
    d=surface(q,geo[0],geo[1],geo[2][:,:3])@np.linalg.inv(q['rest']); return d,d@h4(q['bind'])
def carry(q,m,geo,d):
    p,n,t=[a.astype(float).copy() for a in geo]; J={j:k for k,j in enumerate(q['joint'])}; w=m['bw']/m['bw'].sum(1)[:,None]
    for v in np.nonzero(np.isin(m['bi'],q['joint'])&(m['bw']>0))[0]:
        X=sum(w[v,k]*(d[J[m['bi'][v,k]]] if m['bi'][v,k] in J else np.eye(4)) for k in range(4)); p[v]=X[:3,:3]@p[v]+X[:3,3]; n[v]=nz(X[:3,:3]@n[v]); t[v,:3]=nz(X[:3,:3]@t[v,:3])
    return p.astype('<f4'),n.astype('<f4'),t.astype('<f4')
def quat(R):
    K=np.array([[R[0,0]-R[1,1]-R[2,2],0,0,0],[R[0,1]+R[1,0],R[1,1]-R[0,0]-R[2,2],0,0],[R[0,2]+R[2,0],R[1,2]+R[2,1],R[2,2]-R[0,0]-R[1,1],0],[R[2,1]-R[1,2],R[0,2]-R[2,0],R[1,0]-R[0,1],R[0,0]+R[1,1]+R[2,2]]])/3
    q=np.linalg.eigh(K)[1][:,3]; return q*(1 if q[3]>=0 else -1)
def render(pos,nrm,idx,yaw,w,h,cols):
    a=np.radians(yaw); c,s=np.cos(a),np.sin(a); M=np.array([[c,0,s],[0,1,0],[-s,0,c]]); cen=np.array([0,1.585,-.03]); p=(pos-cen)@M.T; n=nrm@M.T
    sc=h/.34; X=w/2-p[:,0]*sc; Y=h/2-p[:,1]*sc; Z=p[:,2]; im=np.full((h,w,3),38,float); zb=np.full((h,w),1e9); L=np.array([.35,.45,-.82]); L/=np.linalg.norm(L)
    for q,t in enumerate(idx.reshape(-1,3)):
        x,y,z=X[t],Y[t],Z[t]; x0,x1,y0,y1=max(int(x.min()),0),min(int(x.max())+1,w-1),max(int(y.min()),0),min(int(y.max())+1,h-1)
        if x0>x1 or y0>y1: continue
        d=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0])
        if abs(d)<1e-9: continue
        gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1)); u=((gx-x[0])*(y[2]-y[0])-(x[2]-x[0])*(gy-y[0]))/d; v=((x[1]-x[0])*(gy-y[0])-(gx-x[0])*(y[1]-y[0]))/d
        zz=z[0]+u*(z[1]-z[0])+v*(z[2]-z[0]); ok=(u>=0)&(v>=0)&(u+v<=1)&(zz<zb[y0:y1+1,x0:x1+1])
        if not ok.any(): continue
        N=n[t[0]]+u[ok][:,None]*(n[t[1]]-n[t[0]])+v[ok][:,None]*(n[t[2]]-n[t[0]]); N/=np.linalg.norm(N,axis=1)[:,None]+1e-9
        lit=np.clip(N@L,0,1)*.85+.13*(N[:,1]*.5+.5)+.05; zb[y0:y1+1,x0:x1+1][ok]=zz[ok]; im[y0:y1+1,x0:x1+1][ok]=np.clip(lit[:,None]*cols[q],0,255)
    return im.astype('u1')
def job(a): return render(*a)
def sheet(path,rows):
    from PIL import Image,ImageDraw
    h,w=rows[0][0][1].shape[:2]; im=Image.new('RGB',(max(len(r) for r in rows)*w,len(rows)*(h+14))); d=ImageDraw.Draw(im)
    for y,r in enumerate(rows):
        for x,(t,a) in enumerate(r): im.paste(Image.fromarray(a),(x*w,y*(h+14)+14)); d.text((x*w+4,y*(h+14)+1),t,(255,230,120))
    im.save(path)
def tricol(m):
    r=np.zeros((len(m['idx'])//3,3))
    for n,a,c,_ in m['subs']: r[a//3:(a+c)//3]=(235,235,235) if 'eyes' in n.lower() else (60,45,40) if 'lash' in n.lower() else (205,170,150)
    return r
def thumb(p,w,h):
    from PIL import Image
    a=Image.new('RGB',(w,h),(38,38,38)); a.paste(Image.open(UE+'export_bol/'+p['icon']['file']).convert('RGB').resize((w,w)),(0,(h-w)//2)); return np.array(a)
def main(what='all'):
    from multiprocessing import Pool
    os.makedirs(O,exist_ok=True); N=shape_names(); ix={n:i for i,n in enumerate(N)}; H={SH(n):n for n in N}; J=lambda f,x:json.dump(x,open(O+f,'w'),indent=1)
    g=G(); T={k:g.section(k,H) for k in FEAT+['Skin','Iris','FeatureSliders','Age']+OVL+ATT}
    for k,f in IFMT.items():
        for o in T[k]: o['icon']=icon(f,o['index'])
    import head_sliders as HL; COL=HL.COL; P=presets(T); SL=HL.sliders(T,P);
    MS={x:shapes(HD+'fc_%s_0000_head.cmsh'%x) for x in 'mf'}; K=FEAT+['FeatureSliders','Age']
    if what=='all':
        J('options.json',T); J('presets.json',P)
        J('sliders.json',{'sliders':SL,'colours':[{'source':'CharacterCreator_%s_{H,S,V}'%k,'H_min':0,'H_max':359,**dict(zip(('S_min','S_max','V_min','V_max'),map(float,c.split()))),'H_default':0,'S_default':1,'V_default':1} for k,c in COL.items()],
            'glow':{'source':'CharacterCreator_Eyes_Emissive','label':'Glow','min':0,'max':1,'default':1},'iris_size':{'source':'CharacterCreator_Iris_Scale','label':'Iris Size','min':1,'max':2,'on_menu':False},
            'features':{f:[{k:o.get(k) for k in('name','index','for','blendshape','adjustments','icon')} for o in T[f]] for f in FEAT}})
        for x in 'mf': save_shapes(*MS[x],N,O+'shapes_%s.npz'%x)
        for t in sorted(glob.glob(HD+'*teeth.cmsh')):
            try: save_shapes(*shapes(t),N,O+'shapes_%s.npz'%os.path.basename(t)[:-5])
            except ValueError as e: print('  ',e)
    import char_mesh as C, char_skel as Q
    B={}; BN=Q.load()['name']; JO={}; FO={}
    for x,gn in(('m','male'),('f','female')):
        m,S=MS[x]; q=[p for p in P if p['gender']==gn]; b0=bake(m,S,ix,{}); B[x]=[]
        path=HD+'fc_%s_0000_head.cmsh'%x; sk=C.read(path); fo=follicles(path,m); jn=[BN[j] for j in fo['joint']]
        FO[gn]=[{'joint':n,'vertices':fo['tri'][i].tolist(),'u':float(fo['u'][i]),'v':float(fo['v'][i]),'local_3x4':fo['local'][i].tolist(),'bind_3x4':fo['bind'][i].tolist()} for i,n in enumerate(jn)]
        for p in q:
            a=bake(m,S,ix,p['weights']); d,new=ride(fo,a); B[x].append(carry(fo,sk,a,d))
            JO[p['id']]={n:{'move':(new[i,:3,3]-fo['bind'][i,:,3]).round(6).tolist(),'position':new[i,:3,3].round(6).tolist(),'turn_xyzw':quat(d[i,:3,:3]).round(6).tolist()} for i,n in enumerate(jn)}
        if what=='all':
            np.savez_compressed(O+'baked_%s.npz'%x,ids=np.array([p['id'] for p in q]),pos=np.stack([b[0] for b in B[x]]),normal=np.stack([b[1] for b in B[x]]),tangent=np.stack([b[2] for b in B[x]]),uv0=m['uv0'],index=m['idx'])
            RG=rig('fc_%s_0000_head'%x)
            for p,b in zip(q,B[x]): glb(O+'fc_%s_preset%d.glb'%(x,p['index']),RG,b,m['uv0'])
            use=sorted(({o.get('blendshape') for k in K for o in T[k]}|{a['shape'] for k in K for o in T[k] for a in o.get('adjustments',[])})&set(ix),key=ix.get); mo=[]
            for s in use: v,dp,dn,_=S[ix[s]]; a=np.zeros_like(b0[0]); c=a.copy(); a[v]=dp; c[v]=dn; mo.append((s,a,c))
            glb(O+'fc_%s_morphs.glb'%x,RG,b0,m['uv0'],mo); print(x,len(use),'morph targets')
        B[x].append(b0)
    if what=='all': J('follicles.json',FO); J('preset_joints.json',JO)
    with Pool(4) as pool:
        for x,gn in(('m','male'),('f','female')):
            m=MS[x][0]; tc=tricol(m); q=[p for p in P if p['gender']==gn]; w,h=160,200
            I=pool.map(job,[(B[x][k][0],B[x][k][1],m['idx'],y,w,h,tc) for k in [24]+list(range(24)) for y in(0,50)],4)
            cells=[[('base',I[0]),('base',I[1]),('',np.zeros_like(I[0]))]]+[[('%s_preset%d'%(gn,k),I[2+2*k]),('',I[3+2*k]),('game thumbnail',thumb(q[k],w,h))] for k in range(24)]
            sheet(O+'sheet_%s.png'%gn,[sum(cells[r:r+3],[]) for r in range(0,25,3)])
    print('missing files:',sorted(MISSING)); print('sliders outside range:',[(s['names'],s['seen_in_presets']) for s in SL if not s['presets_inside_range']]); print('unnamed preset keys:',sorted({k for p in P for k in p.get('unnamed_keys',{})}))
if __name__=='__main__': main(*sys.argv[1:])
