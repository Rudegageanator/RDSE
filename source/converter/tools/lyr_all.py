import sys,os,re,json,glob,shutil,collections,time
R='E:/DemonsSouls/source/nexus_ue/'; TL=R+'tools/'; sys.path.insert(0,TL); sys.setrecursionlimit(200000)
import numpy as np
import lyr_gen as G, lyr_eval as EV, sh_trace as S, lv_mats6 as M6
LJ=R+'export_lyr/layers.json'; MJ=R+'export_lyr/meshes.json'; LEAVES=R+'out/lyr_all_leaves.json'; DRY=os.environ.get('DRY')=='1'
def J(p): return json.load(open(p,encoding='utf8'))
_prog={}
def program(cmat_path):
    cm=M6.cmat(cmat_path)
    if cm['csdr'] not in _prog: _prog[cm['csdr']]=M6.programs(cm['csdr'])
    return cm,_prog[cm['csdr']]
NS=96
def env_for(consts,seed):
    r=np.random.RandomState(seed); n=NS
    def frame():
        a=r.normal(size=(n,3)); a/=np.linalg.norm(a,axis=1,keepdims=True)
        b=r.normal(size=(n,3)); b-=a*np.sum(a*b,1,keepdims=True); b/=np.linalg.norm(b,axis=1,keepdims=True)
        c=np.cross(a,b); return a,b,c
    Tn,Bn,Nn=frame()
    e=dict(UV0=EV.V(r.uniform(-2,3,n),r.uniform(-2,3,n)),UV1=EV.V(r.uniform(0,1,n),r.uniform(0,1,n)),COL1=EV.V(*r.uniform(0,1,(4,n))),COL0=EV.V(*r.uniform(0,1,(4,n))),
           WP=EV.V(*r.uniform(-20,20,(3,n))),CAMin=EV.V(*r.uniform(-2000,2000,(3,n))),OSXin=EV.V(1.0,0,0),TIMEin=37.5,OSYin=EV.V(0,1.0,0),OSZin=EV.V(0,0,1.0),TW=EV.V(*Tn.T),BW=EV.V(*Bn.T),NW=EV.V(*Nn.T),UP=EV.V(Tn[:,1],Bn[:,1],Nn[:,1]),SMP=EV.textures(seed),
           M_=lambda k: float(consts.get(str(k),0.0) or 0.0))
    for k in(112,116,120,124): e['INST%d'%k]=0.0
    e['TSS']=1.0; e['SVP']=EV.V(r.uniform(0,3840,n),r.uniform(0,2160,n),r.uniform(0,1,n),r.uniform(50,5000,n))
    return e
def outputs(g):
    b=g['BaseColor']; n=g['Normal']
    return np.stack([np.broadcast_to(np.asarray(x,dtype=float),(NS,)) for x in(b.x,b.y,b.z,g['Roughness'],g['AO'],g['Metallic'],n.x,n.y,n.z)])
def compare(ref,mine,consts,names):
    errs=[]
    for seed in(1,2):
        e=env_for(consts,seed); e1=dict(e); e2=dict(e)
        for lf,nm in names.items():
            base,ch=nm.split('.'); e2[lf]=getattr(e[base],ch)
        a=outputs(EV.run(ref,e1)); b=outputs(EV.run(mine,e2))
        ok=np.isfinite(a).all(0)&np.isfinite(b).all(0)
        if ok.sum()<NS//2: return 9.0,None
        d=np.abs(a[:,ok]-b[:,ok]); errs.append(d.max(1))
    e=np.max(errs,0); return float(e.max()),e
CHOICES=['UV0','UV1']; COLS=['COL1.r','COL1.g','COL1.b','COL1.a','COL0.r','COL0.g','COL0.b','COL0.a']
def learn(ref,mine,leaves,consts):
    pairs=sorted({(k[1],k[2]) for k in leaves if k[0]=='uv' and k[3] in('lo16','hi16')}); cols=sorted(k for k in leaves if k[0]=='col')
    other=[k for k in leaves if not(k[0]=='col' or (k[0]=='uv' and k[3] in('lo16','hi16')))]
    if other: return None,9.0,'vertex values with no candidate %s'%other
    lf=lambda k:'LF_%s_%s_%s'%(k[1],k[2],k[3])
    def names(asg):
        d={}
        for i,p in enumerate(pairs):
            u=asg[('p',p)]; d[lf(('uv',p[0],p[1],'lo16'))]=u+'.x'; d[lf(('uv',p[0],p[1],'hi16'))]=u+'.y'
        for c in cols: d[lf(c)]=asg[('c',c)]
        return d
    asg={('p',p):CHOICES[min(i,1)] for i,p in enumerate(pairs)}; asg.update({('c',c):COLS[i%4] for i,c in enumerate(cols)})
    best,_=compare(ref,mine,consts,names(asg))
    for it in range(3):
        moved=False
        for key in list(asg):
            for ch in (CHOICES if key[0]=='p' else COLS):
                if ch==asg[key]: continue
                t=dict(asg); t[key]=ch; e,_=compare(ref,mine,consts,names(t))
                if e<best-1e-9: best=e; asg=t; moved=True
        if not moved: break
    return asg,best,None
def check():
    L=J(LJ); by={}
    for q,d in sorted(L.items()):
        if d.get('code') and d.get('from') is None and not d.get('lyr_all') and os.path.exists(R+'export_lyr/'+d['code']): by.setdefault(d['code'],q)
    table=collections.defaultdict(collections.Counter); res={}; t0=time.time()
    for code,q in sorted(by.items()):
        d=L[q]; r=res[code]=dict(slot=q)
        try:
            cm,pg=program(d['cmat']); h=pg.get(7); r['program']=h
            if not h: raise G.Unsupported('program 7 not in cache/hlsl')
            g=G.generate(h,cm['block'],vs=pg.get(6))
            ref=EV.compile_body(open(R+'export_lyr/'+code).read()); mine=EV.compile_body(g['body'])
            err,per=compare(ref,mine,d['constants'],{})
            r.update(err=err,per_output=None if per is None else [round(float(x),5) for x in per],frame=g['frame'],leaves=['%s %s %s %s'%k for k in g['leaves']],
                     reads_col1=g['reads_col1'],ref_col1=d.get('reads_col1'))
            if err>=2e-3:
                g2=G.generate(h,cm['block'],vs=pg.get(6),nothr=True); e2,_=compare(ref,EV.compile_body(g2['body']),d['constants'],{}); r['err_without_snap']=e2
        except G.Unsupported as e: r['gap']=str(e)
        except Exception as e: r['error']=repr(e)[:200]
        print('%-22s %-17s %s'%(code[5:],r.get('program'),('err %.2g'%r['err']) if 'err' in r else r.get('gap') or r.get('error')),flush=True)
    ok=[c for c,r in res.items() if r.get('err',9)<2e-3]; ok2=[c for c,r in res.items() if r.get('err_without_snap',9)<2e-3]
    print('differ only by the program\'s 0.05 / 0.95 weight snap',len(ok2))
    print('checked',len(res),'match',len(ok),'time %.0fs'%(time.time()-t0))
    json.dump(dict(results=res,table={k:dict(v) for k,v in table.items()}),open(LEAVES,'w'),indent=1)
if __name__=='__main__' and sys.argv[1:2]==['check']: check(); sys.exit()
NM=J(TL+'lv_names.json')
PLACES=[('export_tut','export_tut/','/Game/Tutorial','tut'),('export_bol','export_bol/','/Game/Boletaria','bol'),('export_nex','export/','/Game/Nexus','nex'),
        ('export_b12','export_b12/','/Game/Boletaria12','b12')]+[('export_'+k,'export_%s/'%k,'/Game/'+v,k) for k,v in NM.items()]
UE_HOME={p[0]:p[2] for p in PLACES}
def glb_head(f):
    import struct
    b=open(f,'rb').read(20); n=struct.unpack_from('<I',b,12)[0]
    with open(f,'rb') as fh: fh.seek(20); return json.loads(fh.read(n))
def slots_of(E):
    if os.path.exists(R+E+'slots.json'): return J(R+E+'slots.json')
    out={}
    for f in glob.glob(R+E+'mesh/*.glb'):
        try: out[os.path.basename(f)[:-4]]=[m.get('name') for m in glb_head(f).get('materials',[])]
        except Exception: pass
    return out
_gen={}
def formula(h,cb,vs):
    if (h,cb) not in _gen:
        try: _gen[h,cb]=G.generate(h,cb,vs=vs)
        except G.Unsupported as e: _gen[h,cb]=str(e)
        except Exception as e: _gen[h,cb]='generator error '+repr(e)[:120]
    return _gen[h,cb]
REPLACE={'4821dcfce2':'sheen uses the real view direction (hand: view = normal) and the parallax UV shift',
         '549e74de22':'sheen uses the real view direction (hand: view = normal)','afa4f2cc3b':'sheen uses the real view direction (hand: view = normal)',
         'b039664949':'parallax UV shift; the program renormalises the normal after each layer','aee7f3d640':'parallax UV shift; normal per layer',
         '843b619378':'slope test on the normalised world normal (hand: unnormalised)',
         '09fb44ffa0':'per-layer normal z rebuilt, then blended (hand: blend x, y, rebuild z once); parallax',
         '1f8226a14c':'per-layer normal z rebuilt, then blended; parallax','d62b5e5450':'per-layer normal z rebuilt, then blended',
         'daf3539fd0':'per-layer normal z rebuilt, then blended; parallax','fcee930596':'per-layer normal (hand blends picture T2 with itself)'}
def prog7(cmat_path):
    try: return program(cmat_path)[1].get(7)
    except Exception: return None
def replace_hand(L,plan,newcode):
    for q,d in sorted(L.items()):
        old=(d.get('code') or '')[5:-5]
        if old not in REPLACE or d.get('puddle') or d.get('from') is not None or q.startswith('vine_'): continue
        try: cm,pg=program(d['cmat'])
        except Exception as e: plan['gaps']['replace: .cmat not read'].append((d['exports'][0],q,0)); continue
        h=pg.get(7); g=formula(h,cm['block'],pg.get(6)) if h else 'program not in cache/hlsl'
        if isinstance(g,str): plan['gaps']['replace: '+g].append((d['exports'][0],q,0)); continue
        code='code/g%s.hlsl'%h[:10]; body=g['body']; need=sorted({int(k[1:]) for k in re.findall(r'SMP\((T\d+)',body)})
        ms=sorted({int(k) for k in re.findall(r'\bM\((\d+)\)',body)}); c=cm['const']
        if (need and 'T%d'%need[-1] not in d.get('textures',{})) or (ms and ms[-1]//4>=len(c)): plan['gaps']['replace: pictures / constants missing'].append((d['exports'][0],q,0)); continue
        newcode[code]=(h,g)
        d.update(code=code,replaced=d['code'],used_textures=['T%d'%i for i in need],constants={str(k):c[k//4] for k in ms},reads_col1=g['reads_col1'],reads_uv1=g['reads_uv1'],
                 instance_params=['INST%d'%k for k in g['inst']],lyr_all='replaced hand formula %s: %s; new formula from program %s'%(old,REPLACE[old],h),
                 lyr_all_exports=sorted(set(d.get('lyr_all_exports',[]))|set(d['exports'])))
        pr=plan['programs'].setdefault(h,dict(state='new',code=code,csdr=cm['csdr'],vs=pg.get(6),frame=g['frame'],wp=g['wp'],cam=g['cam'],col1=g['reads_col1'],uv1=g['reads_uv1'],pieces=0,materials=0))
        pr['replaces']=old; print('replaced hand formula',old,'of',q,'by',code,flush=True)
def main():
    L=J(LJ); MJS=J(MJ)
    plan=dict(places={},programs={},gaps=collections.defaultdict(list)); newcode={}; switched=collections.defaultdict(list); T0=time.time()
    replace_hand(L,plan,newcode)
    EXM={}
    for q,d in L.items():
        if d.get('code') and d.get('from') is None and (os.path.exists(R+'export_lyr/'+d['code']) or d['code'] in newcode): EXM.setdefault(d['shader'],[]).append(q)
    for ex,E,home,tag in PLACES:
        if not os.path.exists(R+E+'scene.json'): continue
        sc=J(R+E+'scene.json'); MP=J(R+E+'matparams.json') if os.path.exists(R+E+'matparams.json') else None
        rm=set(J(R+E+'reused.json')['materials']) if os.path.exists(R+E+'reused.json') else set()
        SL=slots_of(E); used=collections.Counter(i['m'] for i in sc['inst'] if 'x' not in i and not i.get('bol'))
        pieces=collections.Counter()
        for k,s in SL.items():
            for q in set(s): pieces[q]+=used.get(k,0)
        st=collections.Counter(); P=plan['places'][ex]=dict(home=home,switch=[],already=0,pieces_switched=0,reused_pieces=0)
        for q,m in sorted(sc['mats'].items()):
            if not pieces.get(q): continue
            if q in rm:
                if q in L and L[q].get('code'): P['reused_pieces']+=pieces[q]
                continue
            if q.startswith('vine_') or q.startswith('dcl_'): continue
            if MP is not None and MP.get(q,{}).get('mode') not in('plain','trim') and q not in('lyr_tol_carpet_a','smm_tol_carpet_a'): continue
            if q in L and L[q].get('code') and ex in L[q].get('exports',[]):
                if ex in L[q].get('lyr_all_exports',[]): P['switch'].append(q); P['pieces_switched']+=pieces[q]; switched[ex].append(q)
                else: P['already']+=1
                continue
            try: cm,pg=program(m['cmat'])
            except Exception as e: plan['gaps']['.cmat / program not read'].append((ex,q,pieces[q])); continue
            h=pg.get(7); vs=pg.get(6)
            xq=next((y for y in EXM.get(m['shader'],[]) if h and prog7(L[y]['cmat'])==h),None)
            if xq:
                x=L[xq]; code=x['code']; src='existing formula (slot %s)'%xq
                body=open(R+'export_lyr/'+code).read(); info=dict(reads_col1=x.get('reads_col1'),reads_uv1=x.get('reads_uv1'),puddle=x.get('puddle'),instance_params=x.get('instance_params',[]))
            else:
                if not h: plan['gaps']['program not in cache/hlsl'].append((ex,q,pieces[q])); continue
                g=formula(h,cm['block'],vs)
                if isinstance(g,str): plan['gaps']['generator: '+g].append((ex,q,pieces[q])); plan['programs'].setdefault(h,dict(state='gap',why=g,pieces=0))['pieces']+=pieces[q]; continue
                plain=not(g['reads_col1'] or len(g['albedo_slots'])>=2)
                code='code/%s.hlsl'%('p'+__import__('hashlib').md5(g['body'].encode()).hexdigest()[:10] if plain else 'g'+h[:10]); body=g['body']; src='new formula from program %s'%h
                newcode[code]=(h,g); info=dict(reads_col1=g['reads_col1'],reads_uv1=g['reads_uv1'],puddle=None,instance_params=['INST%d'%k for k in g['inst']])
                pr=plan['programs'].setdefault(h,dict(state='new',code=code,csdr=cm['csdr'],vs=vs,frame=g['frame'],wp=g['wp'],cam=g['cam'],col1=g['reads_col1'],uv1=g['reads_uv1'],pieces=0,materials=0))
                pr['pieces']+=pieces[q]; pr['materials']+=1
            need=sorted({int(k[1:]) for k in re.findall(r'SMP\((T\d+)',body)})
            if need and need[-1]>=len(m['tex']): plan['gaps']['fewer pictures than the program reads'].append((ex,q,pieces[q])); continue
            ms=sorted({int(k) for k in re.findall(r'\bM\((\d+)\)',body)}); c=cm['const']
            if ms and ms[-1]//4>=len(c): plan['gaps']['fewer constants than the program reads'].append((ex,q,pieces[q])); continue
            e=L.get(q)
            if e and e.get('cmat')!=m['cmat']: plan['gaps']['same name, other .cmat'].append((ex,q,pieces[q])); continue
            d=dict(cmat=m['cmat'],shader=m['shader'],exports=sorted(set((e or {}).get('exports',[]))|{ex}),
                   textures={'T%d'%i:dict(tex=t,path=sc['tex'].get(t)) for i,t in enumerate(m['tex'])},used_textures=['T%d'%i for i in need],
                   constants={str(k):c[k//4] for k in ms},code=code,from_=None,lyr_all=src,notes='lyr_all: %s; constants + textures read from this .cmat'%src,**info)
            d['from']=d.pop('from_') if not xq else xq
            if e and e.get('code') and e['code']!=code: plan['gaps']['same name, other formula'].append((ex,q,pieces[q])); continue
            if e: d=dict(e,exports=d['exports']) if e.get('code') else d
            d['lyr_all_exports']=sorted(set((e or {}).get('lyr_all_exports',[]))|{ex})
            L[q]=d; P['switch'].append(q); P['pieces_switched']+=pieces[q]; switched[ex].append(q)
        print('%-14s switch %4d surfaces (%6d pieces); already layered %4d; 1-1 instances used %d pieces  (%.0fs)'%(ex,len(P['switch']),P['pieces_switched'],P['already'],P['reused_pieces'],time.time()-T0),flush=True)
    plan['dxc']={}
    for code,(h,g) in sorted(newcode.items()):
        txt=g['header']+'\n'+g['body']+'\n'
        if not DRY: open(R+'export_lyr/'+code,'w',newline='\n').write(txt)
        plan['dxc'][code]=dxc_check(txt,code)
    print('new formula files',len(newcode),'dxc ok',sum(1 for v in plan['dxc'].values() if v=='ok'),{k:v for k,v in plan['dxc'].items() if v!='ok'})
    paint(L,MJS,switched,plan)
    if not DRY:
        os.makedirs(R+'out/bak_fight',exist_ok=True)
        for f,b in((LJ,'layers_pre_lyr2.json'),(MJ,'meshes_pre_lyr2.json')):
            if not os.path.exists(R+'out/bak_fight/'+b): shutil.copy2(f,R+'out/bak_fight/'+b)
        json.dump(L,open(LJ,'w',encoding='utf8'),indent=1); json.dump(MJS,open(MJ,'w',encoding='utf8'),indent=1)
    plan['gaps']={k:dict(surfaces=len(v),pieces=sum(p for _,_,p in v),first=v[:6]) for k,v in sorted(plan['gaps'].items(),key=lambda kv:-sum(p for _,_,p in kv[1]))}
    if os.path.exists(R+'out/lyr_all.json'):
        old=J(R+'out/lyr_all.json')
        for h,v in old.get('programs',{}).items():
            if v.get('state')=='new' and plan['programs'].get(h,{}).get('state')!='new': plan['programs'][h]=v
        for k,v in old.get('dxc',{}).items(): plan['dxc'].setdefault(k,v)
    json.dump(plan,open(R+'out/lyr_all%s.json'%('_dry' if DRY else ''),'w'),indent=1)
    print('programs: new',sum(1 for p in plan['programs'].values() if p['state']=='new'),'plain',sum(1 for p in plan['programs'].values() if p['state']=='plain'),
          'gap',sum(1 for p in plan['programs'].values() if p['state']=='gap'))
    for k,v in plan['gaps'].items(): print('  gap %-60s surfaces %4d pieces %6d'%(k[:60],v['surfaces'],v['pieces']))
DXC='C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe'
def ue_body(code):
    b=re.sub(r'\bM\((\d+)\)',lambda q: 'K%d.%s'%(int(q[1])//16,'xyzw'[int(q[1])%16//4]),code); b=re.sub(r'\bINST(\d+)\b',lambda q: 'InstV.'+{112:'x',116:'y',120:'z',124:'w'}[int(q[1])] if int(q[1]) in(112,116,120,124) else '0.0',b); b=re.sub(r'\bCOL0\b','float4(1,1,1,1)',b)
    bc=re.sub(r'(?m)^\s*//.*$','',b)
    if 'InstV' in bc: b='float4 InstV=GetPrimitiveData(Parameters).CustomPrimitiveData[0]; InstV=InstV.x>0.5?InstV-1:InstDef;\n'+b
    if 'GRD(' in bc: b='#define GRD(T,x) Texture2DSampleLevel(T,T##Sampler,float2(clamp(x,0.5/256.0,255.5/256.0),0.5),0)\n'+b
    if re.search(r'\bCUBE\(',bc): b='#define CUBE(T,d,l) TextureCubeSampleLevel(T,T##Sampler,d,l)\n'+b
    if re.search(r'\bEms\b',bc): b+='\n#if LUMEN_CARD_CAPTURE\nEms=0;\n#endif\n'
    return '#define SMP(T,uv) Texture2DSample(T,GetMaterialSharedSampler(T##Sampler,View.MaterialTextureBilinearWrapedSampler),uv)\nfloat4 COL1=VCin; COL1.rgb=lerp(COL1.rgb/12.92,pow((COL1.rgb+0.055)/1.055,2.4),step(0.04045,COL1.rgb)); float3 WP=WPin.xzy/100;\nfloat3 BaseColor=0;\n'+b+'\nreturn BaseColor;'
def dxc_check(code,name):
    import subprocess,tempfile
    body=ue_body(code); ks=sorted({int(x) for x in re.findall(r'\bK(\d+)\.',body)}); ts=sorted(set(re.findall(r'\bT\d+\b',body)))
    st=['struct FViewStub { SamplerState MaterialTextureBilinearWrapedSampler; uint StateFrameIndexMod8; };','static FViewStub View;','float InterleavedGradientNoise(float2 a,float b) { return frac(a.x*.06+a.y*.005+b); }','#define GetMaterialSharedSampler(a,b) a',
        '#define Texture2DSample(t,s,uv) t.Sample(s,uv)','struct FMaterialPixelParameters { float3x3 TangentToWorld; float TwoSidedSign; float4 SvPosition; };']
    cu=set(re.findall(r'\bCUBE\((T\d+)',code)); st+=['%s %s; SamplerState %sSampler;'%('TextureCube' if t in cu else 'Texture2D',t,t) for t in ts]
    st+=['#define TextureCubeSampleLevel(t,s,d,l) t.SampleLevel(s,d,l)','#define Texture2DSampleLevel(t,s,d,l) t.SampleLevel(s,d,l)','struct FPrimStub { float4 CustomPrimitiveData[9]; }; FPrimStub GetPrimitiveData(FMaterialPixelParameters P) { FPrimStub r=(FPrimStub)0; r.CustomPrimitiveData[0]=P.SvPosition; return r; }']
    args=['FMaterialPixelParameters Parameters','float4 VCin','float3 WPin','float2 UV0','float2 UV1','float3 CAMin','float3 OSXin','float3 OSYin','float3 OSZin','float TIMEin','float3 UP','float3 PIVin','float3 LPin','float Eye','float Glow','float Nit','float4 InstDef']+['float4 K%d'%k for k in ks]
    st.append('float3 F(%s, out float Roughness, out float AO, out float Metallic, out float3 Normal, out float3 Ems, out float Mask) {\nRoughness=0; AO=1; Metallic=0; Normal=float3(0,0,1); Ems=0; Mask=1;\n%s\n}'%(', '.join(args),body))
    st.append('float4 main(float4 p : SV_Position) : SV_Target { FMaterialPixelParameters P; P.TangentToWorld=float3x3(1,0,0,0,1,0,0,0,1); P.TwoSidedSign=p.z>0.5?1:-1; P.SvPosition=p; float r,a,m,k; float3 n,g;\n'
              'float3 c=F(P,p,p.xyz,p.xy,p.yx,p.zxy,p.xyz,p.yzx,p.zxy,p.w,float3(0,1,0),p.yxz,p.zyx,p.x,p.y,p.z,p%s,r,a,m,n,g,k); clip(k-0.5); return float4(c*r*a*m,1)+float4(n+g,0); }'%(''.join(',p' for k in ks)))
    d=tempfile.mkdtemp(prefix='lyr_dxc_'); f=os.path.join(d,'s.hlsl'); open(f,'w').write('\n'.join(st))
    r=subprocess.run([DXC,'-T','ps_6_0','-E','main','-nologo',f,'-Fo',os.path.join(d,'s.bin')],capture_output=True,text=True)
    shutil.rmtree(d,ignore_errors=True)
    return 'ok' if r.returncode==0 else (r.stderr or r.stdout).strip().split('\n')[0][:200]
_idx=None
def cmsh_index():
    global _idx
    if _idx is None:
        _idx={}
        for f in glob.glob('E:/DemonsSouls/data/models/**/*.cmsh',recursive=True): _idx.setdefault(re.sub(r'_[0-9a-f]{8}$','',os.path.basename(f)[:-5].lower()),[]).append(f)
    return _idx
_mdl=None
def by_model(k,P):
    global _mdl
    import b12_scene as B
    if _mdl is None:
        _mdl={}
        for f in glob.glob('E:/DemonsSouls/data/models/**/*.cmdl',recursive=True): _mdl.setdefault(os.path.basename(f)[:-5].lower(),[]).append(f)
    for n in dict.fromkeys((k.lower(),re.sub(r'_[0-9a-f]{8}$','',k.lower()))):
        for f in _mdl.get(n,[]):
            try:
                g,_,al=B.model(f)
                for h in dict.fromkeys([g]+al):
                    if not h: continue
                    m,q=B.mesh(B.S.res(h,'models'))
                    if m['pos'].shape==P.shape and np.array_equal(m['pos'].astype('<f4'),P): return q,m
            except Exception: continue
    return None,None
def paint(L,MJS,switched,plan):
    import cmsh, struct
    new=set(q for v in switched.values() for q in v); out={}
    for ex,E,home,tag in PLACES:
        if not os.path.exists(R+E+'scene.json'): continue
        C=R+'NexusUE/Content/'+home[len('/Game/'):]+'/SM/'; st=collections.Counter(); keys=[]
        for f in sorted(glob.glob(R+E+'mesh/*.glb')):
            k=os.path.basename(f)[:-4]
            try: j0=glb_head(f)
            except Exception: continue
            slots=[m.get('name') for m in j0.get('materials',[])]
            want=[q for q in slots if q in new and L.get(q,{}).get('code') and (L[q].get('reads_col1') or L[q].get('reads_uv1'))]
            if not want: continue
            old=[x for x in(k,k+'__'+tag) if MJS.get(x,{}).get('export')==ex]
            if old:
                if MJS[old[0]].get('lyr_all'): keys.append(old[0]); st['painted (earlier lyr_all run)']+=1
                else: st['painted before']+=1
                continue
            if not(os.path.isdir(C+k) and glob.glob(C+glob.escape(k)+'/**/*.uasset',recursive=True)): st['not this place\'s own Unreal model']+=1; continue
            key=k if k not in MJS else k+'__'+tag
            b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]); m_=struct.unpack_from('<I',b,20+n)[0]; bn=bytearray(b[28+n:28+n+m_])
            pr=j['meshes'][0]['primitives']; a=j['accessors'][pr[0]['attributes']['POSITION']]; v=j['bufferViews'][a['bufferView']]
            P=np.frombuffer(bytes(bn[v['byteOffset']+a.get('byteOffset',0):v['byteOffset']+v['byteLength']]),'<f4')[:a['count']*3].reshape(-1,3)
            base=re.sub(r'_[0-9a-f]{8}$','',k).lower(); hit=None; mm=None
            for nme,F in cmsh_index().items():
                if nme==base or nme.startswith(base+'_instalod') or nme.startswith(base+'_lod'):
                    for c in F:
                        try: mm=cmsh.read(c)
                        except Exception: continue
                        if mm['pos'].shape==P.shape and np.array_equal(mm['pos'].astype('<f4'),P): hit=c; break
                if hit: break
            if not hit:
                hit,mm=by_model(k,P)
            if not hit: st['no .cmsh with the same vertices']+=1; continue
            sb=open(hit,'rb').read(); i=sb.find(b'0SOP'); bs=i-8; ns=struct.unpack_from('<H',sb,bs)[0]; strm={}
            for q in range(ns):
                o=i+24*q; tg=sb[o:o+4][::-1].decode(); fm,_=struct.unpack_from('<HH',sb,o+4); off,size=struct.unpack_from('<QQ',sb,o+8); strm[tg]=(fm,bs+off,size)
            ent=dict(export=ex,slots=slots,vertices=len(P),cmsh=hit,lyr_all=True)
            def add(data,ctype,typ,norm=False):
                d=data.tobytes(); d+=b'\0'*(-len(d)%4); o=len(bn); bn.extend(d)
                j['bufferViews'].append({'buffer':0,'byteOffset':o,'byteLength':len(d),'target':34962})
                acc={'bufferView':len(j['bufferViews'])-1,'componentType':ctype,'count':len(data),'type':typ}
                if norm: acc['normalized']=True
                if typ=='VEC2': acc['min']=data.min(0).tolist(); acc['max']=data.max(0).tolist()
                j['accessors'].append(acc); return len(j['accessors'])-1
            if any(L[q].get('reads_uv1') for q in want) and 'TEXCOORD_1' not in pr[0]['attributes']:
                a=j['accessors'][pr[0]['attributes']['TEXCOORD_0']]; v=j['bufferViews'][a['bufferView']]
                U=np.frombuffer(bytes(bn[v['byteOffset']+a.get('byteOffset',0):v['byteOffset']+v['byteLength']]),'<f4')[:a['count']*2].reshape(-1,2)
                if 'uv1' not in mm: ent['uv1']='missing'
                elif U.shape==mm['uv0'].shape and np.array_equal(U,mm['uv0']): ix=add(mm['uv1'].astype('<f4'),5126,'VEC2'); [p_['attributes'].__setitem__('TEXCOORD_1',ix) for p_ in pr]; ent['uv1']='added'
                elif U.shape==mm['uv0'].shape and np.allclose(U,np.stack([mm['uv0'][:,0],1-mm['uv0'][:,1]],1),atol=1e-6):
                    u=np.stack([mm['uv1'][:,0],1-mm['uv1'][:,1]],1).astype('<f4'); ix=add(u,5126,'VEC2'); [p_['attributes'].__setitem__('TEXCOORD_1',ix) for p_ in pr]; ent['uv1']='added'
                else: ent['uv1']='frame unknown'
            if 'COLOR_0' in pr[0]['attributes']: ent['colour']='COLOR_0 already in the model'
            elif 'COL1' not in strm: ent['col1_missing']=True; st['no COL1 in the original']+=1
            else:
                fm,off,size=strm['COL1']
                if size!=len(P)*4: st['odd COL1']+=1; continue
                arr=np.frombuffer(sb,np.uint8,size,off).reshape(-1,4); ix=add(np.ascontiguousarray(arr),5121,'VEC4',True); [p_['attributes'].__setitem__('COLOR_0',ix) for p_ in pr]
                ent.update(col1_mean=[round(float(x),1) for x in arr.mean(0)],col1_min=arr.min(0).tolist(),col1_max=arr.max(0).tolist())
            j['buffers'][0]['byteLength']=len(bn); js=json.dumps(j).encode(); js+=b' '*(-len(js)%4)
            if not DRY: open(R+'export_lyr/mesh/'+key+'.glb','wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bytes(bn))
            MJS[key]=ent; keys.append(key); st['painted']+=1
        out[ex]=dict(st,models=keys); print('%-14s models %s'%(ex,dict(st)),flush=True)
    plan['paint']=out
if __name__=='__main__': main()
